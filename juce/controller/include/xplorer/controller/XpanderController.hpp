#pragma once

// Port of Xplorer.Controller.XpanderController (all partial classes).
// [RQ-CTL-001..008, RQ-CTL-020..027, RQ-CTL-030, RQ-CTL-040, RQ-CTL-050..051,
//  RQ-CTL-060..062, RQ-CTL-070]

#include "midiapp/controller/AbstractController.hpp"
#include "xplorer/controller/AllDataDumpRequestState.hpp"
#include "xplorer/controller/MultiPatchEditor.hpp"
#include "xplorer/controller/PageSubPageHelper.hpp"
#include "xplorer/controller/SinglePatchNames.hpp"
#include "xplorer/controller/XpanderControllerEvents.hpp"
#include "xplorer/model/XpanderTone.hpp"
#include "xplorer/model/XpanderToneIO.hpp"
#include "xplorer/settings/SettingsService.hpp"

#include <atomic>
#include <condition_variable>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace xplorer::controller
{
    class XpanderController : public midiapp::controller::AbstractController
    {
    public:
        /// @param settingsService injected (reference kept). [RQ-SET-005]
        /// @param productNameAndVersion shown on the synth VFD greetings.
        XpanderController(common::midi::MidiBackend& backend,
                          settings::ISettingsService& settingsService,
                          std::shared_ptr<midiapp::controller::EventDispatcher> dispatcher = nullptr,
                          std::string productNameAndVersion = "XPLORER");

        // --- program / tone identity ---------------------------------------
        [[nodiscard]] int currentProgramNumber() const override;
        void setEditingProgramNumber(int programNumber);

        /// Renaming retransmits the full tone and resynchronizes the synth,
        /// as the reference ToneName setter does.
        void setToneName(const std::string& name) override;

        // --- lifecycle ------------------------------------------------------
        /// First start sends program change + patch request to sync with the
        /// synth; stop sends smart all-notes-off when enabled.
        void start() override;
        void stop() override;
        /// start() without the program change and the patch request, for a
        /// sound that belongs to a project. [RQ-VST-012]
        void startWithoutSynchronizing();

        // --- patch operations [RQ-CTL-001..008] -----------------------------
        /// Xplorer-level load, symmetric with `saveXplorerTone`: picks the
        /// Xplorer reader, delegates to the override below, then clears the
        /// page clipboard. Named apart from `loadTone` for the same reason —
        /// it is a distinct operation, not a specialisation of the inherited
        /// contract. Here the shared name would have been harmless (the
        /// override below is declared too, so nothing gets hidden), but the
        /// naming states the intent instead of relying on that accident.
        void loadXplorerTone(const std::string& filename);
        /// Genuine specialisation of the inherited contract, unlike the save
        /// side: loading into the Xplorer controller really does more than the
        /// base (all-notes-off, resync, full tone sent to the synth), so it
        /// belongs in the virtual every polymorphic caller reaches.
        void loadTone(const std::string& filename, midiapp::model::IToneReader& reader) override;
        /// Xplorer-level save: picks the Xplorer writer, delegates to the
        /// inherited `AbstractController::saveTone(filename, writer)`, then
        /// clears the page clipboard — state the base class knows nothing
        /// about. Deliberately NOT an override and deliberately NOT named
        /// `saveTone`: it is a distinct operation that happens to build on the
        /// inherited one, so it must not join its overload set. Sharing the
        /// name would hide the inherited overload (C++ hides by name, not by
        /// signature, unlike the C# original this was ported from) and would
        /// invite a future reader to "fix" it by making it an override, which
        /// would push the clipboard concern into a base contract that has no
        /// clipboard. [RQ-CTL-002]
        void saveXplorerTone(const std::string& filename);
        [[nodiscard]] model::SysexFileType determineSysexFileType(const std::string& fileName) const;
        [[nodiscard]] std::vector<std::pair<std::string, std::unique_ptr<midiapp::model::AbstractTone>>>
        extractSinglePatchesFromAllDataDumpFileToDirectory(const std::string& bankFilename,
                                                           const std::string& directoryName) override;
        void backupAllDataDumpToFile(const std::string& fileName);
        void restoreAllDataDumpToSynth(const std::string& fileName,
                                       const std::function<void(int, int)>& progressionAction);
        void getSingleTonesFromSynth(const std::string& destinationFolder);
        /// True from the request of the whole memory to its last patch. [RQ-GUI-084]
        [[nodiscard]] bool isReceivingAllDataDump() const;
        /// Gives up a reception: nothing is written. [RQ-GUI-084]
        void cancelAllDataDump();
        void storeSinglePatchToSynth(int programNumber);
        void sendProgramChangeAndGetSinglePatchFromSynth(int programNumber);
        /// Selects and reads the patch of the present mode again, after its memory or
        /// the ports changed. A multi patch with edits not stored is left as it is:
        /// the Xpander still plays them. [RQ-CTL-006, RQ-MLT-013, RQ-MLT-017]
        void synchronizeCurrentPatch();
        void increaseCurrentProgramNumber();
        void decreaseCurrentProgramNumber();
        void sendProgrammerModeSinglePatch();

        // --- multi patch [ADR-MLT-001 (DEC-MLT-004)] -------------------------
        [[nodiscard]] MultiPatchEditor& multi() { return _multi; }
        /// Filled in the background in multi mode. [RQ-MLT-005]
        [[nodiscard]] const SinglePatchNames& singlePatchNames() const { return _names; }
        /// A name was read, or changed: its number.
        void setSinglePatchNameHandler(std::function<void(int)> handler) { _singlePatchNameHandler = std::move(handler); }
        /// True while messages of the multi mode wait in the queue.
        [[nodiscard]] bool isSendingMulti() const { return _multi.isWaitingForTick() || _waitingMultiEntries > 0; }

        // --- randomize / morph [RQ-CTL-050..051] ----------------------------
        void randomizeTone(const midiapp::controller::RandomizeToneArguments& arguments) override;
        void morphTones(const std::string& firstToneFilename, const std::string& secondToneFilename,
                        float morphingFactor);

        // --- modulation matrix [RQ-CTL-030] ---------------------------------
        void changeModulationSource(int newModulationSource, int modulationSourceAmount,
                                    int modulationQuantize, int modulationDestination, int entryNumber);
        void changeModulationSourceAmount(int modulationSource, int modulationSourceAmount,
                                          int modulationDestination, int entryNumber);
        void changeModulationSourceQuantize(int modulationSource, int modulationDestination,
                                            int modulationQuantize, int entryNumber);
        void changeModulationDestination(int modulationSource, int modulationSourceAmount,
                                         int modulationQuantize, int oldModulationDestination,
                                         int newModulationDestination, int entryNumber);
        [[nodiscard]] bool isMaxSourceCountForDestinationReached(model::EnumModulationDestinations destination) const;
        [[nodiscard]] bool sourceAvailabilityForEntry(int entryNumber) const;
        [[nodiscard]] std::vector<model::EnumModulationDestinations>
        getAvailableModulationDestinationsForEntry(int entryNumber) const;
        [[nodiscard]] const model::ModulationMatrixEntry& getModulationEntryByNumber(int number) const;

        // --- automation by a plugin host [RQ-VST-024, RQ-VST-028] ------------
        /// Sends a note or a controller of the host on the channel of the
        /// settings, at once. [RQ-VST-016]
        void playFromHost(common::midi::ChannelCommand command, int data1, int data2);
        /// Called on the sending thread at each tick, before the changed
        /// parameters enter the transmit queue. Must be set before start().
        /// Unset in the application, whose transmission is unchanged.
        void setTickHandler(std::function<void()> handler);
        /// Both change the model as an edit of the user does, then inform the
        /// window. They return false when an exchange with the synth forbids
        /// any edit at that moment: the caller has to try again later.
        bool automateParameter(const std::string& parameterName, int value);
        /// False while a patch is being exchanged, thus half read. [RQ-VST-007]
        [[nodiscard]] bool acceptsEdits() const { return isSetParameterEnabled(); }
        /// Does nothing on a line without a source. [RQ-VST-008]
        bool automateModulationAmount(int entryNumber, int amount);

        // --- project of a plugin host [RQ-VST-009, RQ-VST-013] ---------------
        /// The whole patch, as the synth receives it.
        [[nodiscard]] std::vector<std::uint8_t> patchBytes() const;
        /// Replaces the patch without a message to the synth. Throws, before
        /// any change, when `bytes` are not a patch.
        void restorePatch(std::span<const std::uint8_t> bytes, int programNumber);
        [[nodiscard]] bool hasSynthOutput() const { return verifySynthOutputDevice(); }
        /// Called on the thread of the MIDI input for a patch that cannot be read,
        /// which is then ignored. Unset, as in the application, the exception goes
        /// through. Before start(). [RQ-VST-032]
        void setUnreadablePatchHandler(std::function<void()> handler) { _unreadablePatchHandler = std::move(handler); }
        [[nodiscard]] bool hasSynthInput() const { return verifySynthInputDevice(); }
        /// Selects a program of the synth and reads its patch, which is given
        /// here instead of replacing the edited one. Waits for the answer, 2 s
        /// at most or until `isGivenUp`: not for the message thread.
        /// [RQ-VST-011, ADR-VST-001 (DEC-VST-015)]
        [[nodiscard]] std::optional<std::vector<std::uint8_t>> readPatchApart(int programNumber,
                                                                              const std::function<bool()>& isGivenUp);
        /// Sends the edited patch to a program of the synth, WHOSE MEMORY IT
        /// OVERWRITES, and selects it. [RQ-VST-011]
        void overwriteProgram(int programNumber);

        // --- clipboard (page families) [RQ-CTL-040] --------------------------
        [[nodiscard]] const std::string& clipboardSource() const { return _clipboardSource; }
        void setClipboardSource(std::string_view source) { _clipboardSource = source; }
        [[nodiscard]] bool canClipboardPasteTo(std::string_view destination) const;
        void clearClipboard() { _clipboardSource.clear(); }
        [[nodiscard]] bool isClipboardEmpty() const { return _clipboardSource.empty(); }
        void pasteClipboardTo(const std::string& destination);

        // --- synth utilities [RQ-CTL-060..062] --------------------------------
        void sendAllNotesOffToSynthOutput();
        void sendTuneRequestToSynth();
        /// Sends a page-select SysEx for the given page/sub-page and records it
        /// as the current one — used when the UI selects a page directly (e.g.
        /// a page-family instance button), as opposed to forceSendPageSubPage()
        /// which just re-sends whatever page is already tracked. [RQ-CTL-028]
        void sendPageUpdate(int page, int subPage);
        void forceSendPageSubPage();
        void sendGreetingsToSynth();
      
        void sendTypeWriterMessageToSynth(std::string_view message);
        /// Sends the uppercase alphabet, the digits 0-9 and the reference
        /// symbol set <>/+-*$ across the two VFD lines, so every glyph the
        /// display can show is exercised from one menu action. [RQ-GUI-082]
        void sendDisplayCharacterTestToSynth(const std::string &line1, const std::string &line2);

        // --- event handlers (set by the view) [RQ-CTL-070] --------------------
        void setFullToneChangeHandler(std::function<void(const FullToneChangeEvent&)> handler);
        void setPageChangeHandler(std::function<void(const PageChangeEvent&)> handler);
        void setModulationEntryChangeHandler(std::function<void(const ModulationEntryChangeEvent&)> handler);
        void setAllDataDumpProgressionHandler(std::function<void(const AllDataDumpProgressionEvent&)> handler);
        void setMidiActivityHandler(std::function<void(EnumMidiDevice)> handler);
        /// SINGLE or MULTI pressed on the panel: see multi().mode(). [RQ-MLT-002]
        void setMultiModeChangeHandler(std::function<void()> handler) { _multiModeChangeHandler = std::move(handler); }
        /// The multi patch was read, or changed on the panel. [RQ-MLT-003, RQ-MLT-011]
        void setMultiPatchChangeHandler(std::function<void()> handler) { _multiPatchChangeHandler = std::move(handler); }

    protected:
        /// Page-select-before-edit transmit loop. [RQ-CTL-020, ADR-JUC-005]
        void workerThreadProc(std::stop_token stopToken) override;

        /// Automation overrides (reference XpanderController.MIDIEvents).
        void automationInputDeviceSysExMessageReceived(const common::midi::MidiMessage& message) override;
        void automationInputDeviceChannelMessageReceived(const common::midi::MidiMessage& message) override;

        /// Synth input overrides. [RQ-CTL-021..027]
        void synthInputDeviceChannelMessageReceived(const common::midi::MidiMessage& message) override;
        void synthInputDeviceSysExMessageReceived(const common::midi::MidiMessage& message) override;
        void synthInputDeviceSysCommonMessageReceived(const common::midi::MidiMessage& message) override;
        void synthInputDeviceSysRealtimeMessageReceived(const common::midi::MidiMessage& message) override;

    private:
        static constexpr int DELAY_BETWEEN_ALL_DATA_DUMP_SEND_SINGLE_PATCH = 150;
        static constexpr int DELAY_BETWEEN_MESSAGES = 100;
        static constexpr int MAX_DISPLAY_MESSAGE_LENGTH = 80;

        [[nodiscard]] model::XpanderTone& xpanderTone();
        [[nodiscard]] const model::XpanderTone& xpanderTone() const;
        /// Forwards the settings service's read accessor, and is const for the
        /// same reason it is. [RQ-BUG-004, ADR-BUG-003 (DEC-BUG-010)]
        [[nodiscard]] const settings::AllUsersSettings& settings() const;
        [[nodiscard]] std::uint8_t displayControlCommand() const;

        // guarded send + MIDI-activity notification (reference SendDataToSynthOutputDevice)
        void sendDataToSynthOutputDevice(const common::midi::MidiMessage& message);

        void sendAllDataDumpRequestToSynth();
        void sendProgramChangeToSynthOutput(int programNumber);
        void sendProgramDumpRequestToSynth(int programNumber);
        void sendPageSubPageAndUpdatePageSubPage(int page, int subPage);
        void sendFullToneToSynthIntoProgram(int programNumber);
        void updateUIAndSendFullToneToSynth(int programNumber);
        void sendDisplayMessageToSynth(const std::string& message);
        void sendDisplayOffOnToSynth();
        void clearAllChangedFlags();

        /// True when the message was for the multi patch: the single one must not
        /// see it. [RQ-MLT-017, ADR-MLT-001 (DEC-MLT-009)]
        bool giveToMulti(const common::midi::MidiMessage& message);

        // synth-input SysEx decoding (reference Is*SysEx helpers)
        bool handleAllDataDumpRequest(const common::midi::MidiMessage& message, bool isSinglePatchDataDump);
        void handleModulationEditFromSynth(int modulationSourceNumber,
                                           model::EnumModulationEditCommands command, int value);
        [[nodiscard]] model::XpanderParameter* getParameterForPageSubPageAndId(int page, int subPage, int buttonId);
        [[nodiscard]] static bool isSinglePatchProgramDumpSysex(const common::midi::MidiMessage& message);
        [[nodiscard]] static bool isMultiPatchProgramDumpSysex(const common::midi::MidiMessage& message);
        [[nodiscard]] static bool isProgramChangeUpSysex(const common::midi::MidiMessage& message);
        [[nodiscard]] static bool isProgramChangeDownSysex(const common::midi::MidiMessage& message);
        [[nodiscard]] static bool isPageSubPageSelectSysex(const common::midi::MidiMessage& message,
                                                           int& page, int& subPage);
        [[nodiscard]] bool isPageEditFollowsSysex(const common::midi::MidiMessage& message, int& buttonId,
                                                  int& parameterValue, bool& isRotary) const;
        [[nodiscard]] static bool isModulationEditFollowsSysex(const common::midi::MidiMessage& message,
                                                               int& modulationSourceNumber,
                                                               model::EnumModulationEditCommands& command,
                                                               int& value);

        // the multi mode in the sending thread [DEC-MLT-005, DEC-MLT-006]
        [[nodiscard]] static bool isMultiEntry(const midiapp::model::AbstractParameter& entry);
        /// False when the thread has to stop.
        bool sendMultiEntry(const midiapp::model::AbstractParameter& entry, const std::stop_token& stopToken);
        bool sendSequence(const MessageSequence& sequence, const std::stop_token& stopToken);
        void finishMultiEntries() const;
        void askNextName(); // [RQ-MLT-005]
        /// Takes the name of a single patch dump, sent or received. [RQ-MLT-005]
        void learnName(const common::midi::MidiMessage& message);

        // event notification (posted through the dispatcher)
        void notifyFullToneChangeEvent();
        void notifyPageChangeEvent(int page, int subPage);
        void notifyModulationEntryChangeEvent(const model::ModulationMatrixEntry& entry, int entryNumber,
                                              EnumModulationParameter parameter);
        void notifyAllDataDumpRequestProgressionEvent(bool isWritten = true);
        void requireSynthPorts() const;
        void notifyMidiDataSendReceiveEvent(EnumMidiDevice device);

        // Held during each edit of the matrix image: without it, an automated
        // amount could enter the queue between two commands of one edit.
        // Never held while the worker is being stopped, which would wait for
        // ever. [RQ-VST-028, ADR-VST-001 (DEC-VST-005)]
        std::mutex _modulationMatrixMutex;

        /// The answer readPatchApart() waits for. [RQ-VST-011]
        struct PatchRead
        {
            int programNumber = 0;
            std::vector<std::uint8_t> bytes; // empty until it comes
        };
        [[nodiscard]] bool takePatchRead(const common::midi::MidiMessage& message);
        [[nodiscard]] static bool isReadablePatch(const common::midi::MidiMessage& message);
        [[nodiscard]] bool refuseUnreadablePatch(const common::midi::MidiMessage& message) const;
        std::function<void()> _unreadablePatchHandler;
        std::mutex _patchReadMutex;
        std::condition_variable _patchReadArrived;
        std::optional<PatchRead> _patchRead;
        std::optional<int> _lateProgram; ///< its answer did not come in time [RQ-VST-035]

        std::function<void()> _tickHandler;

        settings::ISettingsService& _settingsService;
        std::string _productNameAndVersion;
        PageSubPageHelper _pageSubPageHelper;
        AllDataDumpRequestState _allDataDumpRequestState;
        std::string _clipboardSource;
        bool _firstStart = true;
        std::atomic<int> _waitingMultiEntries{0};
        MultiPatchEditor _multi;
        SinglePatchNames _names;

        std::function<void(const FullToneChangeEvent&)> _fullToneChangeHandler;
        std::function<void(const PageChangeEvent&)> _pageChangeHandler;
        std::function<void(const ModulationEntryChangeEvent&)> _modulationEntryChangeHandler;
        std::function<void(const AllDataDumpProgressionEvent&)> _allDataDumpProgressionHandler;
        std::function<void(EnumMidiDevice)> _midiActivityHandler;
        std::function<void()> _multiModeChangeHandler;
        std::function<void()> _multiPatchChangeHandler;
        std::function<void(int)> _singlePatchNameHandler;
    };
}
