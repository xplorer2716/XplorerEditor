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
        void reportClosedOutput();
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
        std::function<void(const std::function<void()>&)> _portChangeWrapper;
        std::atomic<bool> _isEnding{false}; // read by a command, while its thread is being ended
        std::unique_ptr<CommandThread> _commands; // last: destroyed first, it uses the others
    };
}
