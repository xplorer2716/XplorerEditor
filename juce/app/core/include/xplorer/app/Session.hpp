#pragma once

// What an editing session owns, whatever window shows it: the settings, the
// MIDI backend and the controller. A plugin host destroys the window each time
// it closes; the sound and the open ports must survive it.
// [RQ-VST-003, ADR-VST-001 (DEC-VST-001)]

#include "midiapp/controller/EventDispatcher.hpp"
#include "xplorer/controller/XpanderController.hpp"
#include "xplorer/settings/SettingsService.hpp"
#include "common/midi/MidiPorts.hpp"

#include <memory>
#include <string>

namespace xplorer::app
{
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
                std::string productNameAndVersion);
        ~Session();

        Session(const Session&) = delete;
        Session& operator=(const Session&) = delete;

        /// Opens the ports of the settings, then runs the controller, whose
        /// first start asks the synth for the current patch.
        void start();
        /// Balances start(); a second call does nothing.
        void stop();

        /// The window to inform, or nullptr. Must be called on the thread of
        /// the event dispatcher.
        void setListener(SessionListener* listener);

        [[nodiscard]] controller::XpanderController& controller() { return _controller; }
        [[nodiscard]] settings::ISettingsService& settingsService() { return *_settingsService; }
        [[nodiscard]] common::midi::MidiBackend& backend() { return *_backend; }

    private:
        /// Shared with the events already posted, so that one arriving after
        /// the window, or the session, has gone finds nobody to call.
        struct Audience
        {
            SessionListener* listener = nullptr;
        };

        void connectController();

        std::unique_ptr<common::midi::MidiBackend> _backend;
        std::unique_ptr<settings::ISettingsService> _settingsService;
        std::shared_ptr<Audience> _audience = std::make_shared<Audience>();
        controller::XpanderController _controller; // last: destroyed first
        bool _isStarted = false;
    };
}
