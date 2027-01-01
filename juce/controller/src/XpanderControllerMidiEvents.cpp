// XpanderController: MIDI event handling (bidirectional sync).
// Port of XpanderController.MIDIEvents.cs. [RQ-CTL-021..027]
//
// This file is the INBOUND half of the editor: everything the synth or a DAW
// sends arrives here. It is the counterpart of the transmit worker in
// XpanderController.cpp, and the two must never fight each other.
//
// THREAD: every handler below runs on a MIDI backend callback thread, NOT the
// message thread. No JUCE component may be touched from here. UI updates leave
// through notify*Event(), which marshals to the message thread via the injected
// EventDispatcher -- that indirection is the whole reason it exists.
//
// THE ECHO PROBLEM, and the two guards that solve it. A value arriving from the
// synth must update the model and the UI, but must NOT be sent straight back to
// the synth that just reported it. Two mechanisms prevent that loop:
//
//   * setSetParameterEnabled(false) around any inbound mutation, so the
//     UI-edit path refuses to re-enter while the model is being written from
//     outside.
//   * setValueUnchanged() rather than setValue(), so the parameter's `changed`
//     flag stays clear and the transmit worker's scan never picks it up.
//
// Both are needed: the first stops the UI from re-sending, the second stops the
// worker from doing it independently. Dropping either reintroduces the echo.
#include "xplorer/controller/XpanderController.hpp"

#include "midiapp/service/FileUtils.hpp"
#include "midiapp/service/Logger.hpp"
#include "xpl/util/EnumUtils.hpp"
#include "xplorer/model/XpanderSinglePatch.hpp"

#include <cmath>
#include <filesystem>
#include <fstream>
#include <optional>

namespace xplorer::controller
{
    using midiapp::service::LogDomain;
    using midiapp::service::TraceLevel;
    using model::EnumModulationEditCommands;
    using model::EnumModulationSourcesModMatrix;
    using model::EnumPages;
    using model::EnumRotaryEncoders;
    using model::ModulationMatrixEntry;
    using model::XpanderParameter;
    using model::XpanderTone;
    using common::midi::ChannelCommand;
    using common::midi::MidiMessage;

    namespace
    {
        // Sign of a modulation amount, and the SETSIGN wire value that means
        // "negative". [RQ-CTL-025]
        constexpr int SIGN_NEGATIVE = -1;
        constexpr int SIGN_POSITIVE = 1;
        constexpr int SETSIGN_VALUE_NEGATIVE = 1;

        int signOfAmount(int amount)
        {
            return amount < 0 ? SIGN_NEGATIVE : SIGN_POSITIVE;
        }

        // Applies one modulation-edit command reported by the synth to the
        // matrix row it targets, and names the row parameter that changed so
        // the caller can notify the UI. Empty when the command changes nothing:
        // ADDSOURCE is handled before any row exists, and SETSIGN is a no-op
        // when the sign already matches. `entryNumber` is 1-based.
        // [RQ-CTL-025, RQ-QLT-017, TASK-QLT-013]
        std::optional<EnumModulationParameter> applyModulationEdit(XpanderTone& tone,
                                                                    const ModulationMatrixEntry& entry,
                                                                    int entryNumber,
                                                                    EnumModulationEditCommands command,
                                                                    int value)
        {
            using enum EnumModulationEditCommands;
            const int source = xpl::util::toUnderlying(entry.source);
            const int destination = xpl::util::toUnderlying(entry.destination);
            switch (command)
            {
                case CHANGESOURCE:
                    tone.changeModulationSource(value, entry.amount(), entry.quantize(), destination,
                                                entryNumber, nullptr);
                    return EnumModulationParameter::MODULATIONSOURCE;
                case DELETESOURCE:
                    // setting NONE resets the entry
                    tone.changeModulationSource(xpl::util::toUnderlying(EnumModulationSourcesModMatrix::NONE),
                                                entry.amount(), entry.quantize(), destination, entryNumber,
                                                nullptr);
                    return EnumModulationParameter::MODULATIONSOURCE;
                case DIALVALUEAMOUNTOFCHANGE:
                    tone.changeModulationSourceAmount(source, entry.amount() + value, destination,
                                                      entryNumber, nullptr);
                    return EnumModulationParameter::MODULATIONAMOUNT;
                case SETQUANTIZE:
                    tone.changeModulationSourceQuantize(source, destination, value, entryNumber, nullptr);
                    return EnumModulationParameter::MODULATIONQUANTIZE;
                case SETSIGN:
                {
                    if (const int valueSign = value == SETSIGN_VALUE_NEGATIVE ? SIGN_NEGATIVE : SIGN_POSITIVE;
                        signOfAmount(entry.amount()) == valueSign)
                    {
                        return std::nullopt;
                    }
                    tone.changeModulationSourceAmount(source, entry.amount() * SIGN_NEGATIVE, destination,
                                                      entryNumber, nullptr);
                    return EnumModulationParameter::MODULATIONAMOUNT;
                }
                case SETUNSIGNEDVALUE:
                    tone.changeModulationSourceAmount(source, value * signOfAmount(entry.amount()), destination,
                                                      entryNumber, nullptr);
                    return EnumModulationParameter::MODULATIONAMOUNT;
                case TOGGLEQUANTIZE:
                {
                    const int toggle = entry.quantize() == ModulationMatrixEntry::MAX_QUANTIZE
                                           ? ModulationMatrixEntry::MIN_QUANTIZE
                                           : ModulationMatrixEntry::MAX_QUANTIZE;
                    tone.changeModulationSourceQuantize(source, destination, toggle, entryNumber, nullptr);
                    return EnumModulationParameter::MODULATIONQUANTIZE;
                }
                case ADDSOURCE:
                case UNKNOWN:
                    break;
            }
            return std::nullopt;
        }

        bool startsWith(const MidiMessage& message, std::initializer_list<std::uint8_t> intro)
        {
            if (message.size() < intro.size())
            {
                return false;
            }
            std::size_t i = 0;
            for (const auto byte : intro)
            {
                if (message[i++] != byte)
                {
                    return false;
                }
            }
            return true;
        }

        /// False when the file cannot be written. [RQ-GUI-084]
        [[nodiscard]] bool writeAllBytes(const std::filesystem::path& path, std::span<const std::uint8_t> bytes)
        {
            std::ofstream stream(path, std::ios::binary | std::ios::trunc);
            stream.write(reinterpret_cast<const char*>(bytes.data()),
                         static_cast<std::streamsize>(bytes.size()));
            stream.close();
            return stream.good();
        }
    }

    // --- automation input overrides ------------------------------------------

    void XpanderController::automationInputDeviceSysExMessageReceived(const MidiMessage&)
    {
        // Reference override: notify activity only, no redirect to the synth.
        notifyMidiDataSendReceiveEvent(EnumMidiDevice::AutomationInputDevice);
    }

    void XpanderController::automationInputDeviceChannelMessageReceived(const MidiMessage& message)
    {
        // In multi mode, the automation would aim at one single patch of six: it
        // is off. What is played passes, on the channel it came with, since each
        // zone and each voice can have its own. [RQ-MLT-017, ADR-MLT-001 (DEC-MLT-009)]
        if (_multi.isActive())
        {
            const bool isAutomation = message.command() == ChannelCommand::ProgramChange
                                      || (message.command() == ChannelCommand::Controller
                                          && !controlChangeAutomationTable().parameterNamesFor(message.data1()).empty());
            if (!isAutomation)
            {
                sendToSynthOutput(message);
            }
            notifyMidiDataSendReceiveEvent(EnumMidiDevice::AutomationInputDevice); // [RQ-CTL-027]
            return;
        }
        if (message.command() == ChannelCommand::ProgramChange)
        {
            // Reference addition: an automation Program Change in range steers
            // the edited program. [RQ-CTL-024-adjacent behavior]
            if (message.data1() >= XpanderTone::MIN_PROGRAM_NUMBER
                && message.data1() <= XpanderTone::MAX_PROGRAM_NUMBER)
            {
                xpanderTone().setCurrentProgramNumber(message.data1());
                sendProgramChangeAndGetSinglePatchFromSynth(xpanderTone().currentProgramNumber());
            }
        }
        else
        {
            // CC mapping/forwarding behavior is the framework's. [RQ-FMW-050..051]
            AbstractController::automationInputDeviceChannelMessageReceived(message);
        }
        notifyMidiDataSendReceiveEvent(EnumMidiDevice::AutomationInputDevice); // [RQ-CTL-027]
    }

    // --- synth input overrides --------------------------------------------------

    void XpanderController::synthInputDeviceSysRealtimeMessageReceived(const MidiMessage&)
    {
        notifyMidiDataSendReceiveEvent(EnumMidiDevice::SynthInputDevice);
    }

    void XpanderController::synthInputDeviceSysCommonMessageReceived(const MidiMessage&)
    {
        notifyMidiDataSendReceiveEvent(EnumMidiDevice::SynthInputDevice);
    }

    void XpanderController::synthInputDeviceChannelMessageReceived(const MidiMessage& message)
    {
        if (message.command() == ChannelCommand::ProgramChange && !giveToMulti(message))
        {
            if (settings().midiConfig.smartAllNotesOff)
            {
                sendAllNotesOffToSynthOutput();
            }
            xpanderTone().setCurrentProgramNumber(message.data1());
            sendProgramDumpRequestToSynth(message.data1()); // [RQ-CTL-024]
        }
        notifyMidiDataSendReceiveEvent(EnumMidiDevice::SynthInputDevice);
    }

    // Told apart by the mode, not by the message: a program change has two
    // meanings in multi mode and another one in single mode. A page select is left
    // to the dispatcher, which follows the page in every mode. What only concerns
    // the sound of a voice is ignored. During a bank reception, the dumps are
    // those of the bank. [RQ-MLT-002, RQ-MLT-011, RQ-MLT-017, ADR-MLT-001 (DEC-MLT-009)]
    bool XpanderController::giveToMulti(const MidiMessage& message)
    {
        constexpr std::size_t BUTTONS_INDEX = 4;
        constexpr std::size_t BUTTONS_SIZE = 7;
        if (message.size() == BUTTONS_SIZE && startsWith(message, {0xF0, 0x10, 0x02, 0x0D}))
        {
            if (!_multi.isEcho(message))
            {
                _multi.receiveButtons(message[BUTTONS_INDEX] | message[BUTTONS_INDEX + 1] << 7);
            }
            return false; // the single patch has no use for it either
        }
        // The answer to a name asked, even in single mode again: never for the
        // edited patch. Any other single patch tells its name too. [RQ-MLT-005, DEC-MLT-010]
        constexpr std::size_t NUMBER_INDEX = 5;
        if (isSinglePatchProgramDumpSysex(message) && message.size() > NUMBER_INDEX)
        {
            const bool isForItsName = _names.isAsked(message[NUMBER_INDEX], SinglePatchNames::Clock::now());
            learnName(message);
            if (isForItsName && !isReceivingAllDataDump())
            {
                return true;
            }
        }
        // STORE pressed on the panel, which can write a single patch. [FACT-MSR-045]
        constexpr std::size_t STORE_SIZE = 6;
        if (message.size() == STORE_SIZE && startsWith(message, {0xF0, 0x10, 0x02, 0x07}))
        {
            _names.forget(message[STORE_SIZE - 2]);
            return false;
        }
        // The answer can come after a return to the single mode. [RQ-MLT-003]
        if (isMultiPatchProgramDumpSysex(message) && !isReceivingAllDataDump() && _multi.isLoading())
        {
            _multi.receiveDump(message.bytes());
            return true;
        }
        if (!_multi.isActive())
        {
            return false;
        }
        if (message.command() == ChannelCommand::ProgramChange)
        {
            if (!_multi.isEcho(message))
            {
                _multi.receiveProgramChange(message.data1());
            }
            return true;
        }
        if (isProgramChangeUpSysex(message) || isProgramChangeDownSysex(message))
        {
            _multi.receiveProgramStep(isProgramChangeUpSysex(message) ? 1 : -1);
            return true;
        }
        if (startsWith(message, {0xF0, 0x10, 0x02, 0x0A}))
        {
            int page = 0;
            int subPage = 0;
            _pageSubPageHelper.getPageSubPage(page, subPage);
            _multi.receiveEdit(page, subPage, message.bytes());
            return true;
        }
        constexpr std::uint8_t MODULATION_EDIT = 0x0F;
        return startsWith(message, {0xF0, 0x10, 0x02, MODULATION_EDIT})
               || (isSinglePatchProgramDumpSysex(message) && !isReceivingAllDataDump());
    }

    // The synth's SysEx dispatcher: one if/else chain over every frame shape the
    // Xpander emits. Each is*Sysex() predicate both TESTS the frame and, where
    // relevant, PARSES its fields into the out-parameters declared at the top --
    // which is why those locals are declared before the chain rather than in the
    // branches that use them.
    //
    // Order matters only in that the dump cases come first; the remaining shapes
    // are mutually exclusive by frame layout.
    //
    // An unrecognised frame falls through with isMessageHandled false and is
    // silently ignored -- deliberate, since the instrument emits frames this
    // editor has no use for, and a warning per frame would flood a log.
    void XpanderController::synthInputDeviceSysExMessageReceived(const MidiMessage& message)
    {
        int page = xpl::util::toUnderlying(EnumPages::UNKNOWN);
        int subPage = xpl::util::toUnderlying(EnumPages::UNKNOWN);
        int buttonId = 0;
        int parameterValue = 0;
        bool isRotaryButton = false;
        auto modulationEditCommand = EnumModulationEditCommands::UNKNOWN;
        int modulationEditValue = 0;
        int modulationSourceNumber = 0;
        bool isMessageHandled = false;

        if (giveToMulti(message))
        {
            isMessageHandled = true;
        }
        else if (isSinglePatchProgramDumpSysex(message))
        {
            isMessageHandled = true;
            XPL_LOG(LogDomain::Midi, TraceLevel::Info,
                    "RECV: SingleVoiceProgramDump " + message.toString());
            // Two very different meanings for the same frame, disambiguated by
            // state: during an all-data dump this patch is one of a hundred
            // being collected, so handleAllDataDumpRequest consumes it and
            // returns true. Outside a dump it is the reply to a single-patch
            // request, and replaces the editing buffer wholesale.
            // A patch read apart, for a comparison, stops here. [RQ-VST-011]
            if (!takePatchRead(message) && !handleAllDataDumpRequest(message, true) && !refuseUnreadablePatch(message))
            {
                // Live reload of the edited tone from the synth. [RQ-CTL-021]
                // Full bracket: the worker is stopped so it cannot transmit
                // while 227 parameters are replaced under it, and the UI-edit
                // path is suppressed so the reload is not mistaken for user
                // input. notifyFullToneChangeEvent tells the UI to re-read
                // every control at once, which is far cheaper than 227
                // individual change notifications.
                stop();
                setSetParameterEnabled(false);
                xpanderTone().fromByteArray(message.bytes());
                clearAllChangedFlags();
                notifyFullToneChangeEvent();
                setSetParameterEnabled(true);
                start();
            }
        }
        else if (isMultiPatchProgramDumpSysex(message))
        {
            XPL_LOG(LogDomain::Midi, TraceLevel::Info,
                    "RECV: MultiPatchProgramDumpSysex " + message.toString());
            // Outside a dump request, multi patches are ignored. [RQ-CTL-026]
            isMessageHandled = handleAllDataDumpRequest(message, false);
        }
        else if (isProgramChangeDownSysex(message))
        {
            isMessageHandled = true;
            // [RQ-FMW-074, ADR-FMW-001 (DEC-FMW-002, DEC-FMW-004)]
            XPL_LOG(LogDomain::Midi, TraceLevel::Info, "RECV: ProgramChangeDOWN " + message.toString());
            xpanderTone().setCurrentProgramNumber(xpanderTone().currentProgramNumber() - 1); // [RQ-CTL-024]
            if (settings().midiConfig.smartAllNotesOff)
            {
                sendAllNotesOffToSynthOutput();
            }
            sendProgramDumpRequestToSynth(xpanderTone().currentProgramNumber());
        }
        else if (isProgramChangeUpSysex(message))
        {
            isMessageHandled = true;
            // [RQ-FMW-074, ADR-FMW-001 (DEC-FMW-002, DEC-FMW-004)]
            XPL_LOG(LogDomain::Midi, TraceLevel::Info, "RECV: ProgramChangeUP " + message.toString());
            xpanderTone().setCurrentProgramNumber(xpanderTone().currentProgramNumber() + 1);
            if (settings().midiConfig.smartAllNotesOff)
            {
                sendAllNotesOffToSynthOutput();
            }
            sendProgramDumpRequestToSynth(xpanderTone().currentProgramNumber());
        }
        else if (isPageSubPageSelectSysex(message, page, subPage))
        {
            // The user turned a page on the instrument's own panel. Tracking it
            // is mandatory, not cosmetic: the transmit worker decides whether to
            // emit a page-select from this same helper, so a missed update here
            // would make it write parameters into the wrong page.
            isMessageHandled = true;
            // [RQ-FMW-074, ADR-FMW-001 (DEC-FMW-002, DEC-FMW-004)]
            XPL_LOG(LogDomain::Midi, TraceLevel::Info, "RECV: PageSubPageSelect " + message.toString());
            _pageSubPageHelper.updatePageSubPage(page, subPage);
            // In multi mode, such a page is that of a voice, not of the single patch. [RQ-MLT-017]
            if (_pageSubPageHelper.isPageEnvLfoRampTrack() && !_multi.isActive())
            {
                notifyPageChangeEvent(page, subPage); // [RQ-CTL-023]
            }
        }
        else if (isPageEditFollowsSysex(message, buttonId, parameterValue, isRotaryButton))
        {
            // A control moved on the instrument. The frame identifies the
            // control only by its position on the CURRENT page, so it has to be
            // resolved through the page the helper is tracking -- there is no
            // parameter name on the wire.
            //
            // A null parameter here means the page/id pair maps to nothing this
            // editor models; ignored rather than treated as an error.
            isMessageHandled = true;
            // [RQ-FMW-074, ADR-FMW-001 (DEC-FMW-002, DEC-FMW-004)]
            XPL_LOG(LogDomain::Midi, TraceLevel::Info, "RECV: PageEditFollows " + message.toString());
            setSetParameterEnabled(false);
            int parameterPage = 0;
            int parameterSubPage = 0;
            _pageSubPageHelper.getPageSubPage(parameterPage, parameterSubPage);
            if (auto* parameter = getParameterForPageSubPageAndId(parameterPage, parameterSubPage, buttonId);
                parameter != nullptr)
            {
                // [RQ-CTL-022] rotaries are relative, buttons absolute.
                parameter->setValueUnchanged(isRotaryButton ? parameter->value() + parameterValue
                                                            : parameterValue);
                notifyAutomationParameterChangeEvent(parameter->name(), parameter->value());
            }
            setSetParameterEnabled(true);
        }
        else if (isModulationEditFollowsSysex(message, modulationSourceNumber, modulationEditCommand,
                                              modulationEditValue))
        {
            isMessageHandled = true;
            setSetParameterEnabled(false);
            handleModulationEditFromSynth(modulationSourceNumber, modulationEditCommand,
                                          modulationEditValue); // [RQ-CTL-025]
            setSetParameterEnabled(true);
        }

        if (isMessageHandled)
        {
            notifyMidiDataSendReceiveEvent(EnumMidiDevice::SynthInputDevice);
        }
    }

    // --- all-data dump reception [RQ-CTL-004, RQ-CTL-005] --------------------------

    // Accumulator for an in-flight all-data dump. Returns true when it consumed
    // the frame, which is what tells the caller not to treat it as a live edit.
    //
    // Completion is detected by COUNT, not by an end marker: the Xpander sends
    // its hundred single patches with nothing to say it has finished, so the
    // state machine closes when the expected number has arrived. A dump
    // interrupted midway therefore leaves the state waiting -- which is exactly
    // why backupAllDataDumpToFile refuses to start a second one.
    // [RQ-CTL-004, RQ-CTL-005]
    bool XpanderController::handleAllDataDumpRequest(const MidiMessage& message, bool isSinglePatchDataDump)
    {
        if (!_allDataDumpRequestState.isWaitingForAllDataDumpRequest())
        {
            return false;
        }
        const auto data = message.toBytes();
        bool isWritten = true;
        if (isSinglePatchDataDump)
        {
            _allDataDumpRequestState.singlePatches().emplace_back(XpanderTone::getNameFromByteArray(data), data);
            if (_allDataDumpRequestState.receptionMode() == AllDataDumpRequestState::Mode::SinglePatch
                && _allDataDumpRequestState.singlePatches().size()
                       >= static_cast<std::size_t>(model::constants::SINGLE_TONES_MAX_COUNT))
            {
                _allDataDumpRequestState.setWaitingForAllDataDumpRequest(false);
                for (const auto& [name, bytes] : _allDataDumpRequestState.singlePatches())
                {
                    // Trailing spaces trimmed first: the name comes straight off
                    // the synth's fixed-width on-wire tone-name storage, same
                    // padding the save-patch dialog's default file name already
                    // trims via the same shared helper. [RQ-GUI-077]
                    const auto filename = midiapp::service::makeUniqueFilenameFromString(
                        midiapp::service::trimTrailingSpaces(name),
                        midiapp::service::SYSEX_FILE_EXTENSION_WITH_DOT,
                        _allDataDumpRequestState.destination());
                    isWritten = writeAllBytes(
                                    std::filesystem::path(_allDataDumpRequestState.destination()) / filename, bytes)
                                && isWritten;
                }
            }
            notifyAllDataDumpRequestProgressionEvent(isWritten);
        }
        else if (_allDataDumpRequestState.receptionMode() == AllDataDumpRequestState::Mode::All)
        {
            _allDataDumpRequestState.multiPatches().push_back(data);
            if (_allDataDumpRequestState.multiPatches().size()
                >= static_cast<std::size_t>(model::constants::MULTI_PATCHES_MAX_COUNT))
            {
                _allDataDumpRequestState.setWaitingForAllDataDumpRequest(false);
                std::ofstream stream(_allDataDumpRequestState.destination(),
                                     std::ios::binary | std::ios::trunc);
                for (const auto& [name, bytes] : _allDataDumpRequestState.singlePatches())
                {
                    stream.write(reinterpret_cast<const char*>(bytes.data()),
                                 static_cast<std::streamsize>(bytes.size()));
                }
                for (const auto& bytes : _allDataDumpRequestState.multiPatches())
                {
                    stream.write(reinterpret_cast<const char*>(bytes.data()),
                                 static_cast<std::streamsize>(bytes.size()));
                }
                stream.close();
                isWritten = stream.good();
            }
            notifyAllDataDumpRequestProgressionEvent(isWritten);
        }
        return true;
    }

    // --- modulation edit follows [RQ-CTL-025] ------------------------------------------

    void XpanderController::handleModulationEditFromSynth(int modulationSourceNumber,
                                                          EnumModulationEditCommands command, int value)
    {
        int page = 0;
        int subPage = 0;
        _pageSubPageHelper.getPageSubPage(page, subPage);
        // [RQ-FMW-074, ADR-FMW-001 (DEC-FMW-002, DEC-FMW-004)]
        XPL_LOG(LogDomain::Midi, TraceLevel::Verbose,
                "RECV: ModulationEdit: page=" + std::to_string(page) + ", subpage=" + std::to_string(subPage)
                    + ", cmd=" + std::to_string(xpl::util::toUnderlying(command))
                    + ", idSource=" + std::to_string(modulationSourceNumber)
                    + ", value=" + std::to_string(value));
        const std::lock_guard lock(_modulationMatrixMutex); // [RQ-VST-028]
        auto& xTone = xpanderTone();
        const auto destination = model::modulationDestinationForPageSubPage(page, subPage);

        if (command == EnumModulationEditCommands::ADDSOURCE)
        {
            if (const int entryNumber = xTone.getNextAvailableModEntry();
                entryNumber != XpanderTone::NO_AVAILABLE_MOD_ENTRY)
            {
                xTone.addModulationSource(value, 0, ModulationMatrixEntry::MIN_QUANTIZE,
                                          xpl::util::toUnderlying(destination), entryNumber + 1, nullptr);
                notifyModulationEntryChangeEvent(xTone.modulationMatrix()[static_cast<std::size_t>(entryNumber)],
                                                 entryNumber + 1, EnumModulationParameter::ALL);
            }
            return;
        }

        int entryNumber = 0;
        for (const auto& entry : xTone.modulationMatrix())
        {
            if (entry.destination == destination && entry.idSource == modulationSourceNumber)
            {
                if (const auto changed = applyModulationEdit(xTone, entry, entryNumber + 1, command, value);
                    changed.has_value())
                {
                    notifyModulationEntryChangeEvent(entry, entryNumber + 1, *changed);
                }
                break;
            }
            ++entryNumber;
        }
    }

    // --- SysEx decoders (reference Is* helpers) -------------------------------------------

    XpanderParameter* XpanderController::getParameterForPageSubPageAndId(int page, int subPage, int buttonId)
    {
        for (const auto& entry : tone().parameterMap())
        {
            auto* parameter = dynamic_cast<XpanderParameter*>(entry.parameter.get());
            if (parameter != nullptr && parameter->page() == page && parameter->subPage() == subPage
                && parameter->buttonId() == buttonId)
            {
                return parameter;
            }
        }
        XPL_LOG(LogDomain::Midi, TraceLevel::Error,
                "Unable to get param for: page=" + std::to_string(page)
                    + ", subPage=" + std::to_string(subPage)
                    + ", buttonID=" + std::to_string(buttonId));
        return nullptr;
    }

    bool XpanderController::isSinglePatchProgramDumpSysex(const MidiMessage& message)
    {
        return model::SinglePatchIterator::isSinglePatch(message.bytes());
    }

    bool XpanderController::isMultiPatchProgramDumpSysex(const MidiMessage& message)
    {
        // 3rd byte is 0x02 (Xpander) or 0x04 (Matrix-12).
        if (message.size() < 5 || message[0] != 0xF0 || message[1] != 0x10
            || (message[2] != 0x02 && message[2] != 0x04) || message[3] != 0x01 || message[4] != 0x01)
        {
            return false;
        }
        return true;
    }

    bool XpanderController::isProgramChangeUpSysex(const MidiMessage& message)
    {
        return startsWith(message, {0xF0, 0x10, 0x02, 0x0E, 0x04, 0xF7});
    }

    bool XpanderController::isProgramChangeDownSysex(const MidiMessage& message)
    {
        return startsWith(message, {0xF0, 0x10, 0x02, 0x0E, 0x08, 0xF7});
    }

    bool XpanderController::isPageSubPageSelectSysex(const MidiMessage& message, int& page, int& subPage)
    {
        page = -1;
        subPage = -1;
        if (constexpr std::size_t PAGESUBPAGE_SELECTMESSAGE_LENGTH = 6;
            message.size() < PAGESUBPAGE_SELECTMESSAGE_LENGTH
            || !startsWith(message, {0xF0, 0x10, 0x02, 0x0B}))
        {
            return false;
        }
        page = message[4];
        subPage = message[5];
        return true;
    }

    bool XpanderController::isPageEditFollowsSysex(const MidiMessage& message, int& buttonId,
                                                   int& parameterValue, bool& isRotary) const
    {
        constexpr int MAX_BUTTON_ID = 0x18;
        constexpr int BUTTON_TO_ROTARY_OFFSET = 0x10;
        buttonId = std::numeric_limits<int>::min();
        parameterValue = std::numeric_limits<int>::min();
        isRotary = false;

        if (message.size() < XpanderParameter::SYSEX_MESSAGE_LENGTH
            || !startsWith(message, {0xF0, 0x10, 0x02, 0x0A, 0x00}))
        {
            return false;
        }
        buttonId = message[XpanderParameter::SYSEX_BUTTON_ID];
        std::uint8_t lowByte = 0;
        std::uint8_t highByte = 0;
        if (buttonId >= MAX_BUTTON_ID)
        {
            if (!_pageSubPageHelper.isAuthorizedRotary(static_cast<EnumRotaryEncoders>(buttonId)))
            {
                return false;
            }
            int parameterPage = 0;
            int parameterSubPage = 0;
            _pageSubPageHelper.getPageSubPage(parameterPage, parameterSubPage);
            if (!_pageSubPageHelper.isLfoRetrig(parameterPage, parameterSubPage, buttonId))
            {
                buttonId -= BUTTON_TO_ROTARY_OFFSET;
            }
            isRotary = true;
            lowByte = message[XpanderParameter::SYSEX_BUTTON_ID + 2];
            highByte = message[XpanderParameter::SYSEX_BUTTON_ID + 3];
        }
        else
        {
            lowByte = message[XpanderParameter::SYSEX_BUTTON_ID + 4];
            highByte = message[XpanderParameter::SYSEX_BUTTON_ID + 5];
        }
        parameterValue = highByte == 0x01 ? (0x80 - lowByte) * -1 : lowByte; // sign bit
        return true;
    }

    bool XpanderController::isModulationEditFollowsSysex(const MidiMessage& message,
                                                         int& modulationSourceNumber,
                                                         EnumModulationEditCommands& command, int& value)
    {
        constexpr std::size_t MOD_EDIT_MESSAGE_LENGTH = 11;
        constexpr std::size_t MOD_EDIT_SOURCE_NUMBER_INDEX = 5;
        constexpr std::size_t MOD_EDIT_COMMAND_INDEX = 7;
        constexpr std::size_t MOD_EDIT_VALUE_LOW_BYTE_INDEX = MOD_EDIT_COMMAND_INDEX + 2;
        constexpr std::size_t MOD_EDIT_VALUE_HIGH_BYTE_INDEX = MOD_EDIT_VALUE_LOW_BYTE_INDEX + 1;

        modulationSourceNumber = 0;
        command = EnumModulationEditCommands::UNKNOWN;
        value = 0;
        if (message.size() < MOD_EDIT_MESSAGE_LENGTH
            || !startsWith(message, {0xF0, 0x10, 0x02, 0x0F, 0x00}))
        {
            return false;
        }
        modulationSourceNumber = message[MOD_EDIT_SOURCE_NUMBER_INDEX];
        command = static_cast<EnumModulationEditCommands>(message[MOD_EDIT_COMMAND_INDEX]);
        const std::uint8_t lowByte = message[MOD_EDIT_VALUE_LOW_BYTE_INDEX];
        const std::uint8_t highByte = message[MOD_EDIT_VALUE_HIGH_BYTE_INDEX];
        value = highByte == 0x01 ? (0x80 - lowByte) * -1 : lowByte; // sign bit
        return true;
    }
}
