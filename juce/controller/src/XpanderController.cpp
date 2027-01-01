// XpanderController core: lifecycle, patch operations, randomize/morph,
// clipboard, synth utilities, display messages, transmit worker.
// Port of XpanderController.cs / .WorkerThread.cs / .Clipboard.cs /
// .ModulationMatrix.cs / Events.
//
// TWO RECURRING SHAPES IN THIS FILE, worth knowing before reading any single
// method, because almost every non-trivial operation uses one or both:
//
//  1. stop() / ... / start() brackets a bulk mutation of the tone.
//     stop() halts the transmit worker, so the scan loop cannot pick up the
//     dozens of parameters the mutation is about to touch and dribble them out
//     one frame at a time. The full tone is sent in one piece instead, and the
//     trailing start() resumes normal per-parameter transmission. Removing a
//     bracket does not break compilation -- it floods the synth.
//
//  2. setSetParameterEnabled(false) / ... / setSetParameterEnabled(true)
//     suppresses the UI-edit path while the tone is being written from an
//     external source (a file, the synth, the randomizer). Without it, every
//     value written would look like a user edit and be echoed straight back to
//     the instrument that just sent it.
//
// Ordering inside those brackets is load-bearing and reference-derived: the
// full-tone send happens BEFORE clearAllChangedFlags(), never after. Clearing
// first would mark the tone unchanged while the frames were still queued.
//
// THREAD AFFINITY: nothing here is thread-safe by itself. Menu-driven
// operations run on the JUCE message thread; restoreAllDataDumpToSynth runs on
// the command thread of the session; workerThreadProc runs on the transmit
// thread. The sleeps below are therefore reachable from the message thread and
// will freeze the UI for their duration -- see the note on
// storeSinglePatchToSynth.
#include "xplorer/controller/XpanderController.hpp"

#include "midiapp/service/FileUtils.hpp"
#include "midiapp/service/Logger.hpp"
#include "common/midi/SysexStreamIterator.hpp"
#include "xpl/util/EnumUtils.hpp"
#include "xplorer/model/XpanderSinglePatch.hpp"

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <thread>
#include <utility>

namespace xplorer::controller
{
    using midiapp::model::AbstractTone;
    using midiapp::model::ToneException;
    using model::EnumPages;
    using model::XpanderParameter;
    using model::XpanderTone;
    using common::midi::ChannelCommand;
    using common::midi::MidiMessage;

    namespace
    {
        // Blocks the CALLING thread, which is the message thread for anything
        // reached from a menu. These delays are the synth's own pacing
        // requirement, not a convenience: the Xpander drops SysEx it receives
        // faster than it can parse. See the file header on thread affinity.
        void sleepMs(int milliseconds)
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(milliseconds));
        }

        std::vector<std::uint8_t> readAllBytes(const std::string& filename)
        {
            std::ifstream stream(filename, std::ios::binary);
            if (!stream.good())
            {
                throw ToneException("File does not exist: " + filename);
            }
            return std::vector<std::uint8_t>(std::istreambuf_iterator<char>(stream), {});
        }

        // Whether the synth is showing a different page than the one `parameter`
        // lives on, i.e. whether a page select must precede its frame. See the
        // note on workerThreadProc. [RQ-CTL-020, RQ-QLT-017, TASK-QLT-013]
        bool needsPageSelect(const PageSubPageHelper& pageSubPageHelper, const XpanderParameter& parameter)
        {
            int lastPage = 0;
            int lastSubPage = 0;
            pageSubPageHelper.getPageSubPage(lastPage, lastSubPage);
            return lastPage != parameter.page() || lastSubPage != parameter.subPage();
        }
    }

    XpanderController::XpanderController(common::midi::MidiBackend& backend,
                                         settings::ISettingsService& settingsService,
                                         std::shared_ptr<midiapp::controller::EventDispatcher> dispatcher,
                                         std::string productNameAndVersion)
        : AbstractController(backend, std::make_unique<XpanderTone>(), std::move(dispatcher)),
          _settingsService(settingsService),
          _productNameAndVersion(std::move(productNameAndVersion)),
          _multi({[this](std::unique_ptr<midiapp::model::AbstractParameter> entry)
                  {
                      ++_waitingMultiEntries;
                      enqueueParameter(std::move(entry));
                  },
                  [this] { return tone().midiChannel(); },
                  [this]() -> const settings::AllUsersSettings::MidiConfiguration& { return this->settings().midiConfig; },
                  [this]
                  {
                      if (_multiModeChangeHandler)
                      {
                          postEvent(_multiModeChangeHandler);
                      }
                  },
                  [this]
                  {
                      _names.tryAgain(); // the synth is there
                      if (_multiPatchChangeHandler)
                      {
                          postEvent(_multiPatchChangeHandler);
                      }
                  }})
    {
        clearClipboard();
    }

    XpanderTone& XpanderController::xpanderTone()
    {
        return static_cast<XpanderTone&>(tone());
    }

    const XpanderTone& XpanderController::xpanderTone() const
    {
        return static_cast<const XpanderTone&>(tone());
    }

    const settings::AllUsersSettings& XpanderController::settings() const
    {
        return _settingsService.allUsersSettings();
    }

    std::uint8_t XpanderController::displayControlCommand() const
    {
        // Unlike the reference (frozen at static init), evaluated per call so
        // a synth-type change applies without restart. [RQ-CTL-061..062]
        return settings().midiConfig.synthTypeIsMatrix12
                   ? static_cast<std::uint8_t>(model::constants::DISPLAY_CONTROL_COMMAND_MATRIX12)
                   : static_cast<std::uint8_t>(model::constants::DISPLAY_CONTROL_COMMAND_XPANDER);
    }

    // --- program / tone identity -------------------------------------------

    int XpanderController::currentProgramNumber() const
    {
        return xpanderTone().currentProgramNumber();
    }

    void XpanderController::setEditingProgramNumber(int programNumber)
    {
        xpanderTone().setEditingProgramNumber(programNumber);
    }

    void XpanderController::setToneName(const std::string& name)
    {
        AbstractController::setToneName(name);
        // Reference: round-trip through the byte form, retransmit and resync.
        XpanderTone clone;
        clone.fromByteArray(xpanderTone().toByteArray());
        sendDataToSynthOutputDevice(MidiMessage::sysEx(clone.toByteArray()));
        sendProgramChangeAndGetSinglePatchFromSynth(clone.currentProgramNumber());
    }

    // --- lifecycle -----------------------------------------------------------

    void XpanderController::start()
    {
        _waitingMultiEntries = 0; // the queue starts empty
        if (_firstStart)
        {
            _firstStart = false;
            xpanderTone().setCurrentProgramNumber(xpanderTone().editingProgramNumber());
            sendProgramChangeAndGetSinglePatchFromSynth(xpanderTone().currentProgramNumber());
        }
        AbstractController::start();
    }

    // [RQ-VST-012]
    void XpanderController::startWithoutSynchronizing()
    {
        _firstStart = false;
        start();
    }

    void XpanderController::stop()
    {
        finishMultiEntries(); // the queue is emptied below
        if (settings().midiConfig.smartAllNotesOff)
        {
            sendAllNotesOffToSynthOutput(); // [RQ-CTL-060]
        }
        AbstractController::stop();
    }

    // --- patch operations ----------------------------------------------------

    model::SysexFileType XpanderController::determineSysexFileType(const std::string& fileName) const
    {
        return model::determineSysexFileType(fileName);
    }

    void XpanderController::loadXplorerTone(const std::string& filename)
    {
        model::XpanderToneReader reader;
        loadTone(filename, reader);
        clearClipboard();
    }

    // Reads a tone from disk into the live editing buffer and pushes it to the
    // synth. Both bracket shapes from the file header apply here, and the
    // sequence is the reference's: all-notes-off (if enabled) so nothing hangs
    // from the outgoing patch, worker stopped, UI-edit path suppressed, tone
    // replaced, full tone transmitted, THEN the changed flags cleared, then
    // both brackets released. A file that cannot be read leaves the tone as it
    // was: both brackets are then released at once. [RQ-CTL-001, RQ-VST-037]
    void XpanderController::loadTone(const std::string& filename, midiapp::model::IToneReader& reader)
    {
        if (settings().midiConfig.smartAllNotesOff)
        {
            sendAllNotesOffToSynthOutput();
        }
        stop();
        setSetParameterEnabled(false);
        try
        {
            reader.readTone(filename, tone());
        }
        catch (...)
        {
            setSetParameterEnabled(true);
            start();
            throw;
        }
        xpanderTone().setCurrentProgramNumber(xpanderTone().editingProgramNumber());
        updateUIAndSendFullToneToSynth(xpanderTone().editingProgramNumber()); // [RQ-CTL-001]
        clearAllChangedFlags();
        setSetParameterEnabled(true);
        start();
    }

    void XpanderController::saveXplorerTone(const std::string& filename)
    {
        model::XpanderToneWriter writer;
        AbstractController::saveTone(filename, writer); // [RQ-CTL-002]
        clearClipboard();
    }

    std::vector<std::pair<std::string, std::unique_ptr<AbstractTone>>>
    XpanderController::extractSinglePatchesFromAllDataDumpFileToDirectory(const std::string& bankFilename,
                                                                          const std::string& directoryName)
    {
        if (!std::filesystem::exists(bankFilename) || !std::filesystem::is_directory(directoryName))
        {
            throw ToneException("File or directory does not exist."); // [RQ-BUG-006]
        }
        model::XpanderToneReader reader;
        auto tones = reader.readTones(bankFilename);
        model::XpanderToneWriter writer;
        for (const auto& [name, extractedTone] : tones)
        {
            // Trailing spaces trimmed first: readTones() returns the tone's
            // fixed-width, space-padded storage name, same padding the
            // synth-reception path (handleAllDataDumpRequest) already trims
            // via the same shared helper. [RQ-GUI-077]
            const auto filename = midiapp::service::makeUniqueFilenameFromString(
                midiapp::service::trimTrailingSpaces(name), midiapp::service::SYSEX_FILE_EXTENSION_WITH_DOT,
                directoryName);
            writer.writeTone((std::filesystem::path(directoryName) / filename).string(), *extractedTone);
        }
        return tones; // [RQ-CTL-003]
    }

    // Asks the synth for its entire memory and writes it to one file. The reply
    // does not arrive here: it lands asynchronously in the SysEx handler, which
    // accumulates frames into _allDataDumpRequestState until the dump is
    // complete. That is why this method returns immediately after sending the
    // request, and why a second call while one is in flight is refused rather
    // than queued -- the state machine holds exactly one dump.
    //
    // The bare stop()/start() pair below is not a no-op: it restarts the
    // transmit worker, which clears its pending queue, so no leftover parameter
    // frame interleaves with the dump exchange. [RQ-CTL-005]
    void XpanderController::backupAllDataDumpToFile(const std::string& fileName)
    {
        requireSynthPorts();
        if (_allDataDumpRequestState.isWaitingForAllDataDumpRequest())
        {
            throw ToneException("An \"all data dump request\" is already in progress.");
        }
        stop();
        start();
        _allDataDumpRequestState.initialize(fileName, AllDataDumpRequestState::Mode::All);
        try
        {
            sendAllDataDumpRequestToSynth(); // [RQ-CTL-005]
        }
        catch (const std::exception& e)
        {
            _allDataDumpRequestState.setWaitingForAllDataDumpRequest(false);
            throw ToneException(e.what());
        }
    }

    // Without them no answer can come, and the wait would never end. [RQ-GUI-084]
    void XpanderController::requireSynthPorts() const
    {
        const auto& midi = settings().midiConfig;
        if (!verifySynthOutputDevice())
        {
            throw ToneException("The MIDI output of the synthesizer is not open: \"" + midi.synthOutputDeviceName
                                + "\". Check the MIDI interface and the settings.");
        }
        if (!verifySynthInputDevice())
        {
            throw ToneException("The MIDI input of the synthesizer is not open: \"" + midi.synthInputDeviceName
                                + "\". Check the MIDI interface and the settings.");
        }
    }

    // [RQ-GUI-084]
    bool XpanderController::isReceivingAllDataDump() const
    {
        return _allDataDumpRequestState.isWaitingForAllDataDumpRequest();
    }

    // [RQ-GUI-084]
    void XpanderController::cancelAllDataDump()
    {
        _allDataDumpRequestState.setWaitingForAllDataDumpRequest(false);
    }

    // Same all-data-dump request as backupAllDataDumpToFile, but the state
    // machine is told to split the reply into one .syx file per patch instead
    // of writing a single bank file. The only difference is the Mode passed to
    // initialize(). [RQ-CTL-004]
    void XpanderController::getSingleTonesFromSynth(const std::string& destinationFolder)
    {
        requireSynthPorts();
        if (!std::filesystem::is_directory(destinationFolder))
        {
            throw ToneException("Destination folder " + destinationFolder + " does not exist."); // [RQ-BUG-006]
        }
        if (_allDataDumpRequestState.isWaitingForAllDataDumpRequest())
        {
            throw ToneException("An \"all data dump request\" is already in progress.");
        }
        stop();
        start();
        _allDataDumpRequestState.initialize(destinationFolder, AllDataDumpRequestState::Mode::SinglePatch);
        try
        {
            sendAllDataDumpRequestToSynth(); // [RQ-CTL-004]
        }
        catch (const std::exception& e)
        {
            _allDataDumpRequestState.setWaitingForAllDataDumpRequest(false);
            throw ToneException(e.what());
        }
    }

    // Streams a previously backed-up bank file to the synth, frame by frame,
    // pacing each with DELAY_BETWEEN_ALL_DATA_DUMP_SEND_SINGLE_PATCH.
    //
    // This BLOCKS for the whole transfer -- hundreds of frames, so tens of
    // seconds -- and must therefore never be called on the message thread. The
    // UI runs it on the command thread of the session and receives `progressionAction`
    // callbacks to show the progress. [RQ-CTL-005, RQ-GUI-026, RQ-GUI-084]
    //
    // The trailing resync matters: the synth has just had its memory rewritten
    // underneath the editor, so the editing buffer is stale until the current
    // patch is re-read.
    void XpanderController::restoreAllDataDumpToSynth(const std::string& fileName,
                                                      const std::function<void(int, int)>& progressionAction)
    {
        const auto data = readAllBytes(fileName);
        const auto allSysexes = common::midi::SysexStreamIterator::allMessages(data);
        const auto count = static_cast<int>(allSysexes.size());
        int index = 0;
        for (const auto& sysex : allSysexes)
        {
            sendDataToSynthOutputDevice(MidiMessage::sysEx(sysex));
            progressionAction(index, count); // [RQ-CTL-005]
            sleepMs(DELAY_BETWEEN_ALL_DATA_DUMP_SEND_SINGLE_PATCH);
            ++index;
        }
        synchronizeCurrentPatch();
    }

    // Writes the edited patch into one of the synth's 100 memory slots -- the
    // only operation here that changes the instrument permanently.
    //
    // The clone is not defensive copying for its own sake: toByteArray() stamps
    // the tone's EDITING program number into the dump, so the destination slot
    // has to be set on a copy. Setting it on the live tone would move the
    // user's editing target as a side effect of saving.
    //
    // Blocks on the message thread for DELAY_BETWEEN_MESSAGES plus the resync
    // that follows (see the file header). [RQ-CTL-006]
    void XpanderController::storeSinglePatchToSynth(int programNumber)
    {
        if (!verifySynthOutputDevice())
        {
            return;
        }
        XpanderTone clone;
        clone.fromByteArray(xpanderTone().toByteArray());
        clone.setEditingProgramNumber(programNumber);
        sendDataToSynthOutputDevice(MidiMessage::sysEx(clone.toByteArray()));
        sleepMs(DELAY_BETWEEN_MESSAGES);
        const std::vector<std::uint8_t> storePatchMessage{
            0xF0, 0x10, 0x02, 0x07, static_cast<std::uint8_t>(programNumber), common::midi::SYSEX_END};
        sendDataToSynthOutputDevice(MidiMessage::sysEx(storePatchMessage)); // [RQ-CTL-006]
        sendProgramChangeAndGetSinglePatchFromSynth(programNumber);
    }

    // THE synchronization primitive: select a patch on the synth, then ask it
    // to send that patch back. Every caller that needs the editor and the
    // instrument to agree goes through here -- Patch > Synchronize, Goto,
    // Store, previous/next, the first start() of the session, and the resync
    // after accepted MIDI settings.
    //
    // The reply is asynchronous: it arrives later in the SysEx handler, which
    // reloads the tone wholesale. This method only ASKS. The
    // setCurrentProgramNumber below therefore records intent, not a confirmed
    // state -- the tone is not yet the synth's until that reply lands.
    //
    // clearClipboard() is reference behaviour: a copied modulation entry
    // belongs to the patch it was taken from, so changing patch invalidates it.
    // [RQ-CTL-006]
    void XpanderController::sendProgramChangeAndGetSinglePatchFromSynth(int programNumber)
    {
        if (settings().midiConfig.smartAllNotesOff)
        {
            sendAllNotesOffToSynthOutput();
        }
        clearClipboard();
        sendProgramChangeToSynthOutput(programNumber);
        sendProgramDumpRequestToSynth(programNumber);
        sleepMs(DELAY_BETWEEN_MESSAGES);
        xpanderTone().setCurrentProgramNumber(programNumber); // [RQ-CTL-006]
    }

    // In multi mode, the program change of the single patch would select a multi
    // patch. [RQ-CTL-006, RQ-MLT-013, RQ-MLT-017]
    void XpanderController::synchronizeCurrentPatch()
    {
        if (!_multi.isActive())
        {
            sendProgramChangeAndGetSinglePatchFromSynth(currentProgramNumber());
        }
        else if (!_multi.isEdited())
        {
            _multi.selectPatch(_multi.currentNumber());
        }
    }

    void XpanderController::increaseCurrentProgramNumber()
    {
        xpanderTone().setCurrentProgramNumber(xpanderTone().currentProgramNumber() + 1); // wraps [RQ-CTL-007]
        sendProgramChangeAndGetSinglePatchFromSynth(xpanderTone().currentProgramNumber());
    }

    void XpanderController::decreaseCurrentProgramNumber()
    {
        xpanderTone().setCurrentProgramNumber(xpanderTone().currentProgramNumber() - 1);
        sendProgramChangeAndGetSinglePatchFromSynth(xpanderTone().currentProgramNumber());
    }

    void XpanderController::sendProgrammerModeSinglePatch()
    {
        if (verifySynthOutputDevice())
        {
            // Byte-for-byte the reference frame, including its duplicated
            // leading 0xF0 (latent quirk preserved for wire fidelity). [RQ-CTL-008]
            const std::vector<std::uint8_t> programmerModeSinglePatch{
                common::midi::SYSEX_START, 0x10, 0x02, 0x0D, 0x01, 0x00, common::midi::SYSEX_END};
            sendDataToSynthOutputDevice(MidiMessage::fromRawBytes(programmerModeSinglePatch));
        }
    }

    // --- randomize / morph -----------------------------------------------------

    void XpanderController::randomizeTone(const midiapp::controller::RandomizeToneArguments& arguments)
    {
        if (settings().midiConfig.smartAllNotesOff)
        {
            sendAllNotesOffToSynthOutput();
        }
        stop();
        clearClipboard();
        setSetParameterEnabled(false);

        auto excluded = arguments.excludedParameters;
        const auto& randomizerConfig = settings().randomizerConfig;
        const auto vco2Flags = xpl::util::toUnderlying(randomizerConfig.vco2FmNoiseSync);
        if ((vco2Flags & xpl::util::toUnderlying(model::EnumRandomVCO2::EnableFM)) == 0)
        {
            excluded.emplace("FM_AMP");
            excluded.emplace("FM_DESTINATION");
        }
        if ((vco2Flags & xpl::util::toUnderlying(model::EnumRandomVCO2::EnableNoise)) == 0)
        {
            excluded.emplace("VCO2_WAVESHAPE_NOISE");
        }
        if ((vco2Flags & xpl::util::toUnderlying(model::EnumRandomVCO2::EnableSync)) == 0)
        {
            excluded.emplace("VCO2_WAVE_SYNC");
        }
        if (randomizerConfig.vcoDetune == model::EnumRandomVCODetune::Analog
            || randomizerConfig.vcoDetune == model::EnumRandomVCODetune::Digital)
        {
            xpanderTone().detune(randomizerConfig.vcoDetune == model::EnumRandomVCODetune::Analog);
            excluded.emplace("VCO1_DETUNE");
            excluded.emplace("VCO2_DETUNE");
        }
        if (randomizerConfig.vcoFreq != model::EnumRandomVCOFreq::Free)
        {
            xpanderTone().defineVCOFrequenciesTuning(randomizerConfig.vcoFreq);
            excluded.emplace("VCO1_FREQ");
            excluded.emplace("VCO2_FREQ");
        }

        tone().randomizeToneParameters(excluded, arguments.humanizeRatio, arguments.seed);

        const auto matrixFlags = xpl::util::toUnderlying(randomizerConfig.modulationMatrix);
        xpanderTone().randomizeModulationMatrix(
            (matrixFlags & xpl::util::toUnderlying(model::EnumRandomModMatrix::EnableAmount)) != 0,
            (matrixFlags & xpl::util::toUnderlying(model::EnumRandomModMatrix::EnableQuantize)) != 0,
            (matrixFlags & xpl::util::toUnderlying(model::EnumRandomModMatrix::EnableSourcesAndDestinations)) != 0,
            arguments.humanizeRatio, arguments.seed);
        if (randomizerConfig.vca2Env != model::EnumRandomVCAEnv::Free)
        {
            xpanderTone().forceEnv2ModVca2AfterRandomizeMatrix(randomizerConfig.vca2Env);
        }

        tone().setToneName("RANDOM"); // [RQ-CTL-050]
        xpanderTone().setCurrentProgramNumber(xpanderTone().editingProgramNumber());
        updateUIAndSendFullToneToSynth(xpanderTone().editingProgramNumber());
        clearAllChangedFlags();
        setSetParameterEnabled(true);
        start();
    }

    void XpanderController::morphTones(const std::string& firstToneFilename,
                                       const std::string& secondToneFilename, float morphingFactor)
    {
        if (settings().midiConfig.smartAllNotesOff)
        {
            sendAllNotesOffToSynthOutput();
        }
        stop();
        clearClipboard();
        setSetParameterEnabled(false);
        try
        {
            model::XpanderToneReader reader;
            XpanderTone firstTone;
            XpanderTone secondTone;
            reader.readTone(firstToneFilename, firstTone);
            reader.readTone(secondToneFilename, secondTone);
            // Result starts as a copy of the first tone, as the reference.
            reader.readTone(firstToneFilename, tone());
            AbstractTone::morphTones(firstTone, secondTone, tone(), morphingFactor); // [RQ-CTL-051]
            tone().setToneName("MORPH-X");
            xpanderTone().setCurrentProgramNumber(xpanderTone().editingProgramNumber());
            updateUIAndSendFullToneToSynth(xpanderTone().editingProgramNumber());
        }
        catch (...)
        {
            clearAllChangedFlags();
            setSetParameterEnabled(true);
            start();
            throw;
        }
        clearAllChangedFlags();
        setSetParameterEnabled(true);
        start();
    }

    // --- modulation matrix delegations [RQ-CTL-030] ------------------------------

    void XpanderController::changeModulationSource(int newModulationSource, int modulationSourceAmount,
                                                   int modulationQuantize, int modulationDestination,
                                                   int entryNumber)
    {
        if (isSetParameterEnabled())
        {
            const std::lock_guard lock(_modulationMatrixMutex); // [RQ-VST-028]
            xpanderTone().changeModulationSource(newModulationSource, modulationSourceAmount,
                                                 modulationQuantize, modulationDestination, entryNumber,
                                                 [this](const midiapp::model::AbstractParameter& parameter)
                                                 { enqueueParameter(parameter.clone()); });
        }
    }

    void XpanderController::changeModulationSourceAmount(int modulationSource, int modulationSourceAmount,
                                                         int modulationDestination, int entryNumber)
    {
        if (isSetParameterEnabled())
        {
            const std::lock_guard lock(_modulationMatrixMutex); // [RQ-VST-028]
            xpanderTone().changeModulationSourceAmount(modulationSource, modulationSourceAmount,
                                                       modulationDestination, entryNumber,
                                                       [this](const midiapp::model::AbstractParameter& parameter)
                                                       { enqueueParameter(parameter.clone()); });
        }
    }

    void XpanderController::changeModulationSourceQuantize(int modulationSource, int modulationDestination,
                                                           int modulationQuantize, int entryNumber)
    {
        if (isSetParameterEnabled())
        {
            const std::lock_guard lock(_modulationMatrixMutex); // [RQ-VST-028]
            xpanderTone().changeModulationSourceQuantize(modulationSource, modulationDestination,
                                                         modulationQuantize, entryNumber,
                                                         [this](const midiapp::model::AbstractParameter& parameter)
                                                         { enqueueParameter(parameter.clone()); });
        }
    }

    void XpanderController::changeModulationDestination(int modulationSource, int modulationSourceAmount,
                                                        int modulationQuantize, int oldModulationDestination,
                                                        int newModulationDestination, int entryNumber)
    {
        if (isSetParameterEnabled())
        {
            const std::lock_guard lock(_modulationMatrixMutex); // [RQ-VST-028]
            xpanderTone().changeModulationDestination(modulationSource, modulationSourceAmount,
                                                      modulationQuantize, oldModulationDestination,
                                                      newModulationDestination, entryNumber,
                                                      [this](const midiapp::model::AbstractParameter& parameter)
                                                      { enqueueParameter(parameter.clone()); });
        }
    }

    bool XpanderController::isMaxSourceCountForDestinationReached(
        model::EnumModulationDestinations destination) const
    {
        return xpanderTone().isMaxSourceCountForDestinationReached(destination);
    }

    const model::ModulationMatrixEntry& XpanderController::getModulationEntryByNumber(int number) const
    {
        return xpanderTone().modulationMatrix().at(static_cast<std::size_t>(number - 1));
    }

    bool XpanderController::sourceAvailabilityForEntry(int entryNumber) const
    {
        const auto& entry = getModulationEntryByNumber(entryNumber);
        const bool maxReached = isMaxSourceCountForDestinationReached(entry.destination);
        return !maxReached || entry.source != model::EnumModulationSourcesModMatrix::NONE;
    }

    std::vector<model::EnumModulationDestinations>
    XpanderController::getAvailableModulationDestinationsForEntry(int entryNumber) const
    {
        std::vector<model::EnumModulationDestinations> destinations;
        const auto& entry = getModulationEntryByNumber(entryNumber);
        constexpr int destinationCount = xpl::util::toUnderlying(model::EnumModulationDestinations::LAG_RATE) + 1;
        for (int i = 0; i < destinationCount; ++i)
        {
            const auto destination = static_cast<model::EnumModulationDestinations>(i);
            if (!isMaxSourceCountForDestinationReached(destination) || destination == entry.destination)
            {
                destinations.push_back(destination);
            }
        }
        return destinations;
    }

    // --- clipboard [RQ-CTL-040] ---------------------------------------------------

    bool XpanderController::canClipboardPasteTo(std::string_view destination) const
    {
        constexpr std::size_t COMPARE_LENGTH = 4;
        if (_clipboardSource.empty() || destination.size() < COMPARE_LENGTH)
        {
            return false;
        }
        return _clipboardSource.compare(0, COMPARE_LENGTH, destination, 0, COMPARE_LENGTH) == 0
               && destination != _clipboardSource;
    }

    void XpanderController::pasteClipboardTo(const std::string& destination)
    {
        if (!canClipboardPasteTo(destination))
        {
            return;
        }
        std::size_t numberPosition = 0;
        if (destination.starts_with("ENV_") || destination.starts_with("LFO_"))
        {
            numberPosition = 4;
        }
        else if (destination.starts_with("TRACK_"))
        {
            numberPosition = 6;
        }
        else if (destination.starts_with("RAMP_"))
        {
            numberPosition = 5;
        }
        else
        {
            return;
        }
        const std::string sourceNumber = _clipboardSource.substr(numberPosition, 1);

        for (const auto& entry : tone().parameterMap())
        {
            if (!entry.name.starts_with(destination))
            {
                continue;
            }
            const auto sourceParameterName = entry.name.substr(0, numberPosition) + sourceNumber
                                             + entry.name.substr(numberPosition + 1);
            const auto& sourceParameter = tone().parameterMap().at(sourceParameterName);
            entry.parameter->setValue(sourceParameter.value());
            notifyAutomationParameterChangeEvent(entry.name, entry.parameter->value());
        }
    }

    // --- synth utilities ------------------------------------------------------------

    void XpanderController::sendAllNotesOffToSynthOutput()
    {
        if (verifySynthOutputDevice())
        {
            constexpr int ALL_NOTES_OFF = 123;
            // Reference sends on the *configured* channel (settings), not the
            // tone's channel — preserved. [RQ-CTL-060]
            sendDataToSynthOutputDevice(MidiMessage::channelMessage(
                ChannelCommand::Controller, settings().midiConfig.midiChannel, ALL_NOTES_OFF, 0));
        }
    }

    void XpanderController::sendTuneRequestToSynth()
    {
        if (verifySynthOutputDevice())
        {
            // Reference wraps Tune Request (0xF6) inside a SysEx frame —
            // sys common, not sysex
            const std::vector<std::uint8_t> tuneRequest{ 0xF6};
            sendDataToSynthOutputDevice(MidiMessage::fromRawBytes(tuneRequest));
        }
    }

    void XpanderController::sendPageUpdate(int page, int subPage)
    {
        // Unlike forceSendPageSubPage() (which re-sends whatever page/sub-page
        // is already tracked), this sends AND tracks the given page, so a
        // direct UI page selection is not lost behind a stale cached page. [RQ-CTL-028]
        sendPageSubPageAndUpdatePageSubPage(page, subPage);
    }

    void XpanderController::forceSendPageSubPage()
    {
        int page = 0;
        int subPage = 0;
        _pageSubPageHelper.getPageSubPage(page, subPage);
        sendPageSubPageAndUpdatePageSubPage(page, subPage); // [RQ-CTL-020]
    }

    void XpanderController::sendGreetingsToSynth()
    {
        constexpr int PADDING_LENGTH = MAX_DISPLAY_MESSAGE_LENGTH / 2;
        if (!verifySynthOutputDevice())
        {
            return;
        }
        auto padRight = [](std::string text, std::size_t width)
        {
            text.resize(std::max(text.size(), width), ' ');
            return text;
        };
        std::string line1 = _productNameAndVersion;
        std::ranges::transform(line1, line1.begin(),
            [](char c) { return static_cast<char>(::toupper(static_cast<unsigned char>(c))); });
        // padRight only grows a string, never shrinks it: a name+version that
        // does not fit the line must be shortened first, or it silently
        // overruns onto the fixed-width line2 that follows it. Dropping the
        // "-<stream>" suffix (canary/preprod/...) is the one part of the
        // string that is not the product name or the semantic version.
        if (line1.size() > static_cast<std::size_t>(PADDING_LENGTH))
        {
            const auto streamSuffix = line1.find('-');
            if (streamSuffix != std::string::npos)
            {
                line1 = line1.substr(0, streamSuffix);
            }
        }
        line1 = padRight(line1, PADDING_LENGTH);
        const auto line2 = padRight("GITHUB.COM/XPLORER2716/XPLOREREDITOR", PADDING_LENGTH);
        sendDisplayOffOnToSynth();
        sendDisplayMessageToSynth(line1 + line2); // [RQ-CTL-061]
    }

    void XpanderController::sendDisplayCharacterTestToSynth(const std::string& line1,const std::string& line2)
    {
        constexpr int PADDING_LENGTH = MAX_DISPLAY_MESSAGE_LENGTH / 2;
        if (!verifySynthOutputDevice())
        {
            return;
        }
        auto padRight = [](std::string text, std::size_t width)
        {
            text.resize(std::max(text.size(), width), ' ');
            return text;
        };
        const auto pl1 = padRight(line1, PADDING_LENGTH); // [RQ-GUI-082]
        const auto pl2 = padRight(line2, PADDING_LENGTH); // [RQ-GUI-082]
        sendDisplayOffOnToSynth();
        sendDisplayMessageToSynth(pl1+pl2); // [RQ-GUI-082]
    }

    void XpanderController::sendTypeWriterMessageToSynth(std::string_view message)
    {
        constexpr int SCROLL_DELAY = 50;
        if (!verifySynthOutputDevice())
        {
            return;
        }
        sendDisplayOffOnToSynth();
        for (std::size_t i = 0; i <= message.size(); ++i)
        {
            std::string scrollingMessage(message.substr(0, i));
            scrollingMessage.resize(MAX_DISPLAY_MESSAGE_LENGTH, ' ');
            sendDisplayMessageToSynth(scrollingMessage);
            sleepMs(SCROLL_DELAY); // [RQ-CTL-061]
        }
    }

    void XpanderController::sendDisplayOffOnToSynth()
    {
        const std::vector<std::uint8_t> displayOff{0xF0, 0x10, 0x02, displayControlCommand(), 0x00, common::midi::SYSEX_END};
        const std::vector<std::uint8_t> displayOn{0xF0, 0x10, 0x02, displayControlCommand(), 0x02, common::midi::SYSEX_END};
        sendDataToSynthOutputDevice(MidiMessage::sysEx(displayOff));
        sleepMs(parameterTransmitDelay());
        sendDataToSynthOutputDevice(MidiMessage::sysEx(displayOn));
        sleepMs(parameterTransmitDelay());
    }

    void XpanderController::sendDisplayMessageToSynth(const std::string& message)
    {
        constexpr int DISPLAY_INTRO_LENGTH = 5;
        std::vector<std::uint8_t> displayMessage(DISPLAY_INTRO_LENGTH + MAX_DISPLAY_MESSAGE_LENGTH + 1, ' ');
        displayMessage[0] = common::midi::SYSEX_START;
        displayMessage[1] = 0x10;
        displayMessage[2] = 0x02;
        displayMessage[3] = displayControlCommand();
        displayMessage[4] = 0x01;
        for (std::size_t i = 0; i < message.size() && i < MAX_DISPLAY_MESSAGE_LENGTH; ++i)
        {
            displayMessage[DISPLAY_INTRO_LENGTH + i] =
                static_cast<std::uint8_t>(::toupper(static_cast<unsigned char>(message[i])));
        }
        displayMessage.back() = common::midi::SYSEX_END;
        sendDataToSynthOutputDevice(MidiMessage::sysEx(displayMessage));
        sleepMs(parameterTransmitDelay());
    }

    // --- send helpers ------------------------------------------------------------------

    void XpanderController::sendDataToSynthOutputDevice(const MidiMessage& message)
    {
        sendToSynthOutput(message);
        learnName(message); // a patch stored, or a bank sent [RQ-MLT-005]
        notifyMidiDataSendReceiveEvent(EnumMidiDevice::SynthOutputDevice); // [RQ-CTL-027]
    }

    void XpanderController::sendAllDataDumpRequestToSynth()
    {
        const std::vector<std::uint8_t> allDataDumpRequest{
            common::midi::SYSEX_START, 0x10, 0x02, 0x02,
            settings().midiConfig.synthTypeIsMatrix12 ? std::uint8_t{0x01} : std::uint8_t{0x00},
            common::midi::SYSEX_END};
        sendDataToSynthOutputDevice(MidiMessage::sysEx(allDataDumpRequest)); // [RQ-CTL-062]
    }

    void XpanderController::sendProgramChangeToSynthOutput(int programNumber)
    {
        if (verifySynthOutputDevice())
        {
            sendDataToSynthOutputDevice(MidiMessage::channelMessage(
                ChannelCommand::ProgramChange, tone().midiChannel(), programNumber));
            sleepMs(DELAY_BETWEEN_MESSAGES);
            sendPageSubPageAndUpdatePageSubPage(xpl::util::toUnderlying(EnumPages::VCO_1_X), 0x00);
        }
    }

    void XpanderController::sendProgramDumpRequestToSynth(int programNumber)
    {
        {
            const std::lock_guard lock(_patchReadMutex);
            _lateProgram.reset(); // from here, an answer is wanted [RQ-VST-035]
        }
        _names.giveUp(programNumber); // the same answer, but for the edited patch [DEC-MLT-010]
        if (verifySynthOutputDevice())
        {
            const std::vector<std::uint8_t> programDumpRequest{
                common::midi::SYSEX_START, 0x10, 0x02, 0x00, 0x00,
                static_cast<std::uint8_t>(programNumber), common::midi::SYSEX_END};
            sendDataToSynthOutputDevice(MidiMessage::sysEx(programDumpRequest));
        }
    }

    void XpanderController::sendPageSubPageAndUpdatePageSubPage(int page, int subPage)
    {
        const std::vector<std::uint8_t> pageSelectMessage{
            0xF0, 0x10, 0x02, 0x0B, static_cast<std::uint8_t>(page),
            static_cast<std::uint8_t>(subPage), common::midi::SYSEX_END};
        if (verifySynthOutputDevice())
        {
            sendDataToSynthOutputDevice(MidiMessage::sysEx(pageSelectMessage));
        }
        _pageSubPageHelper.updatePageSubPage(page, subPage);
    }

    void XpanderController::sendFullToneToSynthIntoProgram(int programNumber)
    {
        if (verifySynthOutputDevice())
        {
            sendDataToSynthOutputDevice(MidiMessage::sysEx(xpanderTone().toByteArray()));
            sleepMs(parameterTransmitDelay());
            sendProgramChangeToSynthOutput(programNumber);
            xpanderTone().setCurrentProgramNumber(programNumber);
        }
    }

    void XpanderController::updateUIAndSendFullToneToSynth(int programNumber)
    {
        sendFullToneToSynthIntoProgram(programNumber);
        notifyFullToneChangeEvent();
    }

    void XpanderController::clearAllChangedFlags()
    {
        for (const auto& entry : tone().parameterMap())
        {
            entry.parameter->setChanged(false);
        }
    }

    // --- automation by a plugin host [RQ-VST-024, RQ-VST-028, ADR-VST-001 (DEC-VST-007)] ---

    // [RQ-VST-016]
    void XpanderController::playFromHost(ChannelCommand command, int data1, int data2)
    {
        if (verifySynthOutputDevice())
        {
            sendDataToSynthOutputDevice(MidiMessage::channelMessage(command, tone().midiChannel(), data1, data2));
        }
    }

    void XpanderController::setTickHandler(std::function<void()> handler)
    {
        _tickHandler = std::move(handler);
    }

    // [RQ-VST-004, RQ-VST-024]
    bool XpanderController::automateParameter(const std::string& parameterName, int value)
    {
        if (!isSetParameterEnabled())
        {
            return false;
        }
        setParameter(parameterName, value);
        notifyAutomationParameterChangeEvent(parameterName, value);
        return true;
    }

    // The sign and amount commands are made here, thus with the number the
    // source has at this moment. [RQ-VST-008, RQ-VST-028]
    bool XpanderController::automateModulationAmount(int entryNumber, int amount)
    {
        if (!isSetParameterEnabled())
        {
            return false;
        }
        const std::lock_guard lock(_modulationMatrixMutex);
        const auto& entry = xpanderTone().modulationMatrix()[static_cast<std::size_t>(entryNumber - 1)];
        if (entry.source == model::EnumModulationSourcesModMatrix::NONE)
        {
            return true;
        }
        xpanderTone().changeModulationSourceAmount(xpl::util::toUnderlying(entry.source), amount,
                                                   xpl::util::toUnderlying(entry.destination), entryNumber,
                                                   [this](const midiapp::model::AbstractParameter& parameter)
                                                   { enqueueParameter(parameter.clone()); });
        notifyModulationEntryChangeEvent(entry, entryNumber, EnumModulationParameter::MODULATIONAMOUNT);
        return true;
    }

    // --- project of a plugin host [RQ-VST-009, RQ-VST-013, ADR-VST-001 (DEC-VST-008)] ---

    // [RQ-VST-009]
    std::vector<std::uint8_t> XpanderController::patchBytes() const
    {
        return xpanderTone().toByteArray();
    }

    // The sending thread is stopped, as for any whole patch, but by the base
    // class: no all-notes-off, no resynchronization. [RQ-VST-009, RQ-VST-013]
    void XpanderController::restorePatch(std::span<const std::uint8_t> bytes, int programNumber)
    {
        XpanderTone().fromByteArray(bytes); // throws on anything but a patch
        AbstractController::stop();
        setSetParameterEnabled(false);
        xpanderTone().fromByteArray(bytes);
        xpanderTone().setEditingProgramNumber(programNumber);
        xpanderTone().setCurrentProgramNumber(programNumber);
        clearAllChangedFlags();
        clearClipboard();
        setSetParameterEnabled(true);
        AbstractController::start();
        notifyFullToneChangeEvent();
    }

    // [RQ-VST-011, ADR-VST-001 (DEC-VST-015)]
    std::optional<std::vector<std::uint8_t>>
    XpanderController::readPatchApart(int programNumber, const std::function<bool()>& isGivenUp)
    {
        constexpr std::chrono::seconds LONGEST_ANSWER{2};
        constexpr std::chrono::milliseconds LOOK_PERIOD{20};
        {
            const std::lock_guard lock(_patchReadMutex);
            _patchRead = PatchRead{programNumber, {}};
        }
        if (settings().midiConfig.smartAllNotesOff)
        {
            sendAllNotesOffToSynthOutput();
        }
        sendProgramChangeToSynthOutput(programNumber);
        sendProgramDumpRequestToSynth(programNumber);

        std::unique_lock lock(_patchReadMutex);
        const auto end = std::chrono::steady_clock::now() + LONGEST_ANSWER;
        while (_patchRead->bytes.empty() && !isGivenUp() && std::chrono::steady_clock::now() < end)
        {
            _patchReadArrived.wait_for(lock, LOOK_PERIOD);
        }
        auto bytes = std::move(_patchRead->bytes);
        _patchRead.reset();
        if (bytes.empty())
        {
            _lateProgram = programNumber;
        }
        return bytes.empty() ? std::nullopt : std::optional(std::move(bytes));
    }

    // [RQ-VST-032]
    bool XpanderController::isReadablePatch(const MidiMessage& message)
    {
        try
        {
            XpanderTone().fromByteArray(message.bytes());
            return true;
        }
        catch (const ToneException&)
        {
            return false;
        }
    }

    // [RQ-VST-032]
    bool XpanderController::refuseUnreadablePatch(const MidiMessage& message) const
    {
        if (!_unreadablePatchHandler || isReadablePatch(message))
        {
            return false;
        }
        _unreadablePatchHandler();
        return true;
    }

    // Tells whether readPatchApart() was waiting for this patch, or has waited in
    // vain, which must then not replace the edited one. [RQ-VST-011, RQ-VST-035]
    bool XpanderController::takePatchRead(const MidiMessage& message)
    {
        constexpr std::size_t PROGRAM_INDEX = 5;
        if (message.size() <= PROGRAM_INDEX)
        {
            return false;
        }
        const std::lock_guard lock(_patchReadMutex);
        if (!_patchRead.has_value() || message[PROGRAM_INDEX] != _patchRead->programNumber)
        {
            return std::exchange(_lateProgram, std::nullopt) == static_cast<int>(message[PROGRAM_INDEX]);
        }
        if (!isReadablePatch(message))
        {
            return true; // as if it had not come [RQ-VST-032]
        }
        _patchRead->bytes = message.toBytes();
        _patchReadArrived.notify_all();
        return true;
    }

    // As loadTone() does: the values waiting in the queue are in the patch.
    // [RQ-VST-011]
    void XpanderController::overwriteProgram(int programNumber)
    {
        AbstractController::stop();
        xpanderTone().setEditingProgramNumber(programNumber);
        clearAllChangedFlags();
        sendFullToneToSynthIntoProgram(programNumber);
        AbstractController::start();
    }

    // --- transmit worker [RQ-CTL-020, ADR-JUC-005] ---------------------------------------------

    // The transmit loop, and the only place in the application that sends a
    // parameter edit to the synth. Runs on its own std::jthread; every wait is
    // bound to `stopToken`, so stop() interrupts it immediately instead of
    // waiting out the current delay. [RQ-CTL-020, ADR-JUC-005]
    //
    // ONE parameter per tick, deliberately. The delay between ticks is the
    // user's configured SysEx pacing, and the Xpander needs it: sending a
    // burst at wire speed makes it drop frames or hang.
    //
    // The page-select branch is the Xpander's addressing model, not an
    // optimisation. A parameter frame carries only a parameter id, valid
    // within whatever page the synth is currently showing, so the page must be
    // selected first whenever it differs from the last one sent.
    // _pageSubPageHelper is what remembers that, which is why a page select is
    // skipped when consecutive parameters share a page -- and why a stale
    // helper would silently write parameters into the wrong page.
    //
    // The second waitForTransmitDelay() after a page select is not redundant:
    // the synth needs the same pacing between the page select and the
    // parameter frame as between any two frames.
    void XpanderController::workerThreadProc(std::stop_token stopToken)
    {
        while (waitForTransmitDelay(stopToken))
        {
            if (_tickHandler)
            {
                _tickHandler(); // [RQ-VST-024, ADR-VST-001 (DEC-VST-007)]
            }
            _multi.beginTick();
            scanChangedParametersIntoQueue();
            _multi.scanChanges(); // after the single patch [ADR-MLT-001 (DEC-MLT-005)]

            std::unique_ptr<midiapp::model::AbstractParameter> parameterToSend;
            if (!dequeueParameter(parameterToSend))
            {
                askNextName();
                continue;
            }
            if (isMultiEntry(*parameterToSend))
            {
                const bool goesOn = sendMultiEntry(*parameterToSend, stopToken);
                --_waitingMultiEntries;
                if (!goesOn)
                {
                    break;
                }
                continue;
            }
            if (!verifySynthOutputDevice())
            {
                continue;
            }
            if (const auto* xpanderParameter = dynamic_cast<const XpanderParameter*>(parameterToSend.get());
                xpanderParameter != nullptr && needsPageSelect(_pageSubPageHelper, *xpanderParameter))
            {
                sendDataToSynthOutputDevice(xpanderParameter->pageSelectMessage());
                _pageSubPageHelper.updatePageSubPage(xpanderParameter->page(), xpanderParameter->subPage());
                if (!waitForTransmitDelay(stopToken))
                {
                    break;
                }
            }
            sendDataToSynthOutputDevice(parameterToSend->message());
        }
    }

    // --- multi mode in the transmit thread [ADR-MLT-001 (DEC-MLT-005, DEC-MLT-006)] -------------

    // A sequence, or a setting of a page of the multi mode. [FACT-MSR-041]
    bool XpanderController::isMultiEntry(const midiapp::model::AbstractParameter& entry)
    {
        if (dynamic_cast<const MessageSequence*>(&entry) != nullptr)
        {
            return true;
        }
        const auto* parameter = dynamic_cast<const XpanderParameter*>(&entry);
        return parameter != nullptr && parameter->page() >= xpl::util::toUnderlying(EnumPages::NAME_XP)
               && parameter->page() <= xpl::util::toUnderlying(EnumPages::VIB);
    }

    // As for the single patch, the page first when it differs; but never faster
    // than the delay of the multi edits. [RQ-MLT-018, RQ-MLT-022]
    bool XpanderController::sendMultiEntry(const midiapp::model::AbstractParameter& entry,
                                           const std::stop_token& stopToken)
    {
        if (!verifySynthOutputDevice())
        {
            return true;
        }
        if (const auto* sequence = dynamic_cast<const MessageSequence*>(&entry))
        {
            return sendSequence(*sequence, stopToken);
        }
        const auto& parameter = dynamic_cast<const XpanderParameter&>(entry);
        const int delay = std::max(parameterTransmitDelay(), settings().midiConfig.multiEditDelay);
        if (needsPageSelect(_pageSubPageHelper, parameter))
        {
            sendDataToSynthOutputDevice(parameter.pageSelectMessage());
            _pageSubPageHelper.updatePageSubPage(parameter.page(), parameter.subPage());
            if (!waitFor(stopToken, delay))
            {
                return false;
            }
        }
        sendDataToSynthOutputDevice(parameter.message());
        return waitFor(stopToken, delay - parameterTransmitDelay()); // the next turn waits for the rest
    }

    // Afterwards the page is not known: the Xpander changes it with the mode and
    // the patch. [RQ-MLT-018]
    bool XpanderController::sendSequence(const MessageSequence& sequence, const std::stop_token& stopToken)
    {
        constexpr int UNKNOWN_PAGE = xpl::util::toUnderlying(EnumPages::UNKNOWN);
        for (const auto& step : sequence.steps())
        {
            _multi.noteSent(step.message);
            sendDataToSynthOutputDevice(step.message);
            if (!waitFor(stopToken, step.delayAfter))
            {
                return false;
            }
        }
        _pageSubPageHelper.updatePageSubPage(UNKNOWN_PAGE, UNKNOWN_PAGE);
        return true;
    }

    // In multi mode only, when the queue is empty and no answer is expected: an
    // edit always goes first. One name for each answer, thus at the pace of the
    // synth. [RQ-MLT-005, ADR-MLT-001 (DEC-MLT-010)]
    void XpanderController::askNextName()
    {
        if (!_multi.isActive() || _multi.isLoading() || isReceivingAllDataDump() || !verifySynthOutputDevice())
        {
            return;
        }
        std::vector<int> shown;
        for (int voice = 1; voice <= model::XpanderMultiPatch::VOICE_COUNT; ++voice)
        {
            shown.push_back(_multi.patch().value(model::voiceSetting(voice, "PATCH")));
        }
        if (const auto number = _names.askNext(shown, SinglePatchNames::Clock::now()))
        {
            sendDataToSynthOutputDevice(MidiMessage::sysEx(std::vector<std::uint8_t>{
                common::midi::SYSEX_START, 0x10, 0x02, 0x00, 0x00, static_cast<std::uint8_t>(*number),
                common::midi::SYSEX_END}));
        }
    }

    // [RQ-MLT-005]
    void XpanderController::learnName(const MidiMessage& message)
    {
        constexpr std::size_t NUMBER_INDEX = 5;
        if (message.size() != model::XpanderSinglePatch::SINGLE_PATCH_LENGTH || !isSinglePatchProgramDumpSysex(message))
        {
            return;
        }
        const int number = message[NUMBER_INDEX];
        if (_names.learn(number, XpanderTone::getNameFromByteArray(message.toBytes())) && _singlePatchNameHandler)
        {
            postEvent([handler = _singlePatchNameHandler, number] { handler(number); });
        }
    }

    // A sequence cut in the middle would leave a voice selected, or the Xpander in
    // another mode than the editor believes. [RQ-MLT-012]
    void XpanderController::finishMultiEntries() const
    {
        constexpr std::chrono::seconds LONGEST_WAIT{3};
        constexpr int LOOK_PERIOD = 5;
        const auto end = std::chrono::steady_clock::now() + LONGEST_WAIT;
        while (isRunning() && isSendingMulti() && std::chrono::steady_clock::now() < end)
        {
            sleepMs(LOOK_PERIOD);
        }
    }

    // --- event notification ------------------------------------------------------------

    void XpanderController::setFullToneChangeHandler(std::function<void(const FullToneChangeEvent&)> handler)
    {
        _fullToneChangeHandler = std::move(handler);
    }

    void XpanderController::setPageChangeHandler(std::function<void(const PageChangeEvent&)> handler)
    {
        _pageChangeHandler = std::move(handler);
    }

    void XpanderController::setModulationEntryChangeHandler(
        std::function<void(const ModulationEntryChangeEvent&)> handler)
    {
        _modulationEntryChangeHandler = std::move(handler);
    }

    void XpanderController::setAllDataDumpProgressionHandler(
        std::function<void(const AllDataDumpProgressionEvent&)> handler)
    {
        _allDataDumpProgressionHandler = std::move(handler);
    }

    void XpanderController::setMidiActivityHandler(std::function<void(EnumMidiDevice)> handler)
    {
        _midiActivityHandler = std::move(handler);
    }

    void XpanderController::notifyFullToneChangeEvent()
    {
        if (!_fullToneChangeHandler)
        {
            return;
        }
        FullToneChangeEvent event;
        for (const auto& entry : tone().parameterMap())
        {
            event.parameterMap.try_emplace(entry.name, entry.parameter->value());
        }
        event.modulationMatrix = xpanderTone().modulationMatrix();
        postEvent([handler = _fullToneChangeHandler, event = std::move(event)] { handler(event); });
    }

    void XpanderController::notifyPageChangeEvent(int page, int subPage)
    {
        if (_pageChangeHandler)
        {
            const PageChangeEvent event{static_cast<EnumPages>(page), subPage};
            postEvent([handler = _pageChangeHandler, event] { handler(event); });
        }
    }

    void XpanderController::notifyModulationEntryChangeEvent(const model::ModulationMatrixEntry& entry,
                                                             int entryNumber,
                                                             EnumModulationParameter parameter)
    {
        if (_modulationEntryChangeHandler)
        {
            const ModulationEntryChangeEvent event{entry, entryNumber, parameter};
            postEvent([handler = _modulationEntryChangeHandler, event] { handler(event); });
        }
    }

    void XpanderController::notifyAllDataDumpRequestProgressionEvent(bool isWritten)
    {
        if (_allDataDumpProgressionHandler)
        {
            const AllDataDumpProgressionEvent event{
                _allDataDumpRequestState.isWaitingForAllDataDumpRequest(),
                static_cast<int>(_allDataDumpRequestState.singlePatches().size()),
                static_cast<int>(_allDataDumpRequestState.multiPatches().size()),
                isWritten};
            postEvent([handler = _allDataDumpProgressionHandler, event] { handler(event); });
        }
    }

    void XpanderController::notifyMidiDataSendReceiveEvent(EnumMidiDevice device)
    {
        if (_midiActivityHandler)
        {
            postEvent([handler = _midiActivityHandler, device] { handler(device); });
        }
    }
}
