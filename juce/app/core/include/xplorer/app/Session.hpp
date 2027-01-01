#pragma once

// What an editing session owns, whatever window shows it: the settings, the
// MIDI backend and the controller. A plugin host destroys the window each time
// it closes; the sound and the open ports must survive it.
// [RQ-VST-003, ADR-VST-001 (DEC-VST-001)]

#include "xplorer/app/CommandThread.hpp"
#include "midiapp/controller/EventDispatcher.hpp"
#include "xplorer/controller/XpanderController.hpp"
#include "xplorer/settings/SettingsService.hpp"
#include "common/midi/MidiPorts.hpp"

#include <atomic>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace xplorer::app
{
    /// Which program the session works in.
    enum class Product
    {
        Application,
        Plugin,
    };

    /// What a window shows of the session. Called on the thread of the event
    /// dispatcher only, which is the message thread in the application.
    class SessionListener
    {
    public:
        virtual ~SessionListener() = default;

        virtual void onParameterChanged(const std::string& parameterName, int value) = 0;
        virtual void onFullToneChanged() = 0;
        virtual void onPageChanged(const controller::PageChangeEvent& event) = 0;
        virtual void onModulationEntryChanged(const controller::ModulationEntryChangeEvent& event) = 0;
        virtual void onAllDataDumpProgression(const controller::AllDataDumpProgressionEvent& event) = 0;
        virtual void onMidiActivity(controller::EnumMidiDevice device) = 0;
        /// While the session is busy, the window must not edit the sound. In
        /// the application, only a bank being sent makes it so: the other
        /// commands hold the thread instead.
        virtual void onBusyChanged(bool isBusy) = 0;
        /// Something the user of a plugin must know. Never called in the
        /// application.
        virtual void onNotice(const std::string& text) = 0;
        /// `done` messages of a bank were sent, of `total`. [RQ-GUI-084]
        virtual void onSendingProgress(int done, int total) = 0;
        /// A program of the synth differs from the sound of the project: the
        /// window asks, then calls useSynthSound(), sendProjectSound() or
        /// nothing. Never called in the application. [RQ-VST-011]
        virtual void onProjectSoundDiffers(int programNumber) = 0;
        /// The ports and the sound are about to be replaced: what would put the
        /// former ones back must close. Never called in the application. [RQ-VST-029]
        virtual void onProjectReplaced() {/* only a window with dialogs has something to close */}
        /// SINGLE or MULTI was pressed on the panel, or the settings forbid the
        /// multi mode: see controller().multi(). [RQ-MLT-002, RQ-MLT-015]
        virtual void onMultiModeChanged() {/* only a window with tabs follows it */}
        /// The multi patch was read, or changed on the panel. [RQ-MLT-003, RQ-MLT-011]
        virtual void onMultiPatchChanged() {/* the same */}
        /// The name of a single patch was read, or changed. [RQ-MLT-005]
        virtual void onSinglePatchNameChanged(int /*number*/) {/* the same */}
    };

    /// Applies the persisted MIDI settings to the controller (device
    /// assignment, channel, transmit delay). Called at startup and after the
    /// settings dialog is accepted.
    void applyMidiSettings(controller::XpanderController& controller,
                           settings::ISettingsService& settingsService);

    class Session
    {
    public:
        Session(std::unique_ptr<common::midi::MidiBackend> backend,
                std::unique_ptr<settings::ISettingsService> settingsService,
                std::shared_ptr<midiapp::controller::EventDispatcher> dispatcher,
                std::string productNameAndVersion, Product product = Product::Application);
        ~Session();

        Session(const Session&) = delete;
        Session& operator=(const Session&) = delete;

        /// Opens the ports of the settings, then runs the controller. In the
        /// application, its first start asks the synth for the current patch.
        void start();
        /// Opens the ports and sets the channel of the present settings. In a
        /// plugin, the notes held by the host are ended first. [RQ-VST-017]
        void applySettings();
        /// Replaces the ports and the sound by those of a project, nothing being
        /// sent meanwhile but the end of the held notes. Not during a command.
        /// [RQ-VST-029, ADR-VST-002 (DEC-VST-016)]
        void openProject(const settings::AllUsersSettings::MidiConfiguration& midi,
                         std::span<const std::uint8_t> patch, int programNumber);
        /// Balances start(); a second call does nothing.
        void stop();

        /// Runs each change of port or channel, for the plugin to end its notes
        /// before. Unset in the application. [RQ-VST-017]
        void setPortChangeWrapper(std::function<void(const std::function<void()>&)> wrapper)
        {
            _portChangeWrapper = std::move(wrapper);
        }

        /// The window to inform, or nullptr. Must be called on the thread of
        /// the event dispatcher.
        void setListener(SessionListener* listener);

        /// Runs a command that may wait between two messages: in place in the
        /// application; in a plugin on a thread of its own, one at a time and
        /// in order, since the calling thread is that of the host. `onFailure`
        /// receives the text of an exception, on the calling thread; without
        /// it, the application lets the exception through.
        /// [RQ-VST-025, ADR-VST-001 (DEC-VST-009)]
        void run(std::function<void()> command, std::function<void(const std::string&)> onFailure = {});
        /// Sends a bank file to the synth, in both products on the thread of the
        /// commands, and reports its progress. Given up between two messages
        /// when the session ends. [RQ-GUI-084, ADR-VST-001 (DEC-VST-014)]
        void sendBank(const std::string& fileName, std::function<void(const std::string&)> onFailure);
        /// Writes the edited patch to a file. In a plugin, a failure is told to the
        /// user; the application lets the exception through. [RQ-VST-032]
        void savePatch(const std::string& fileName);
        /// Reads the program of the project from the synth and compares it with
        /// the edited sound, which does not change. Nothing if a port is
        /// closed. [RQ-VST-011, ADR-VST-001 (DEC-VST-015)]
        void compareWithSynth();
        /// The two answers to onProjectSoundDiffers(). The second OVERWRITES a
        /// program of the synth. [RQ-VST-011]
        void useSynthSound();
        void sendProjectSound();
        /// Forgets a difference not yet answered. [RQ-VST-011]
        void forgetDifference();
        /// Calls `action` once the commands given so far are done: at once if
        /// there is none.
        void whenIdle(std::function<void()> action);
        [[nodiscard]] bool isBusy() const { return _audience->pendingCommands > 0; }
        /// Shown by the window, now or when it opens. [RQ-VST-013, RQ-VST-014, RQ-VST-015]
        void notify(const std::string& text);

        [[nodiscard]] Product product() const { return _product; }
        [[nodiscard]] controller::XpanderController& controller() { return _controller; }
        [[nodiscard]] settings::ISettingsService& settingsService() { return *_settingsService; }
        [[nodiscard]] common::midi::MidiBackend& backend() { return *_backend; }

    private:
        /// Shared with the events already posted, so that one arriving after
        /// the window, or the session, has gone finds nobody to call.
        struct Audience
        {
            SessionListener* listener = nullptr;
            int pendingCommands = 0;
            std::vector<std::function<void()>> idleActions;
        };

        static void finishCommand(Audience& audience);
        void reportClosedPorts();
        void endComparison(const std::vector<std::uint8_t>& project, int programNumber,
                           const std::optional<std::vector<std::uint8_t>>& onSynth);
        void postSendingProgress(int done, int total);
        void runOnOwnThread(std::function<void()> command, std::function<void(const std::string&)> onFailure);
        void endCommands();

        void connectController();

        const Product _product;
        std::shared_ptr<midiapp::controller::EventDispatcher> _dispatcher;
        std::unique_ptr<common::midi::MidiBackend> _backend;
        std::unique_ptr<settings::ISettingsService> _settingsService;
        std::shared_ptr<Audience> _audience = std::make_shared<Audience>();
        controller::XpanderController _controller;
        bool _isStarted = false;
        std::string _waitingNotice;
        /// What the synth holds instead of the sound of the project.
        struct Difference
        {
            int programNumber = 0;
            std::vector<std::uint8_t> onSynth;
            bool isAsked = false;
        };
        std::optional<Difference> _difference;
        std::function<void(const std::function<void()>&)> _portChangeWrapper;
        std::atomic<bool> _isEnding{false}; // read by a command, while its thread is being ended
        std::unique_ptr<CommandThread> _commands; // last: destroyed first, it uses the others
    };
}
