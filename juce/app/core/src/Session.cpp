// The editing session, independent of its window.
// [RQ-VST-003, ADR-VST-001 (DEC-VST-001)]
#include "xplorer/app/Session.hpp"

#include "midiapp/service/Logger.hpp"
#include "xplorer/app/MidiAutomationTable.hpp"
#include "xplorer/model/XpanderTone.hpp"

#include <algorithm>
#include <utility>

namespace xplorer::app
{
    namespace
    {
        // Channels on the wire; the settings count from 1.
        constexpr int MIN_MIDI_CHANNEL = 0;
        constexpr int MAX_MIDI_CHANNEL = 15;
    }

    void applyMidiSettings(controller::XpanderController& controller,
                           settings::ISettingsService& settingsService)
    {
        const auto& midi = settingsService.allUsersSettings().midiConfig;
        // Reference: SettingsManager.LoadSettings()'s deviceNameError flag, logged as one
        // undifferentiated Warning. Ported as three distinct messages -- one per device -- since
        // that is more diagnosable than the reference's single flag (owner decision, session LOG,
        // ADR-FMW-001 DEC-FMW-004). [RQ-FMW-075, RQ-NFR-008]
        if (!controller.setSynthOutputDevice(midi.synthOutputDeviceName) && !midi.synthOutputDeviceName.empty())
        {
            XPL_LOG(midiapp::service::LogDomain::ControllerCalls, midiapp::service::TraceLevel::Warning,
                    "Unable to open synth output device: " + midi.synthOutputDeviceName);
        }
        if (!controller.setSynthInputDevice(midi.synthInputDeviceName) && !midi.synthInputDeviceName.empty())
        {
            XPL_LOG(midiapp::service::LogDomain::ControllerCalls, midiapp::service::TraceLevel::Warning,
                    "Unable to open synth input device: " + midi.synthInputDeviceName);
        }
        if (!controller.setAutomationInputDevice(midi.automationInputDeviceName)
            && !midi.automationInputDeviceName.empty())
        {
            XPL_LOG(midiapp::service::LogDomain::ControllerCalls, midiapp::service::TraceLevel::Warning,
                    "Unable to open automation input device: " + midi.automationInputDeviceName);
        }
        // Reference MIDI channel is 1-based in settings, 0-based on the wire.
        controller.setMidiChannel(std::clamp(midi.midiChannel - 1, MIN_MIDI_CHANNEL, MAX_MIDI_CHANNEL));
        controller.setParameterTransmitDelay(std::max(0, midi.sysexTransmitDelay));
        controller.setEditingProgramNumber(
            std::clamp(midi.editingProgramNumber, model::XpanderTone::MIN_PROGRAM_NUMBER,
                       model::XpanderTone::MAX_PROGRAM_NUMBER));

        // Load the persisted "NAME;CC" table into the controller dictionary so
        // incoming CCs drive the mapped parameters and the VFD shows the CC.
        // Reference SettingsManager.LoadSettings. [RQ-GUI-036, ADR-JUC-012]
        controller.controlChangeAutomationTable().clear();
        for (const auto& entry : midi.automationTable)
        {
            if (const auto parsed = parseAutomationEntry(entry))
            {
                controller.controlChangeAutomationTable().add(parsed->first, parsed->second);
            }
        }
    }

    // [RQ-VST-003]
    Session::Session(std::unique_ptr<common::midi::MidiBackend> backend,
                     std::unique_ptr<settings::ISettingsService> settingsService,
                     std::shared_ptr<midiapp::controller::EventDispatcher> dispatcher,
                     std::string productNameAndVersion)
        : _backend(std::move(backend)),
          _settingsService(std::move(settingsService)),
          _controller(*_backend, *_settingsService, std::move(dispatcher), std::move(productNameAndVersion))
    {
        connectController();
    }

    // [RQ-VST-003, RQ-CTL-060]
    Session::~Session()
    {
        stop();
    }

    // Once and for all, before any port opens: the MIDI threads read these
    // handlers, so a window that comes and goes must not replace them. Each one
    // holds the audience weakly, since a posted event can outlive the session.
    // [RQ-VST-003]
    void Session::connectController()
    {
        const auto toListener = [audience = std::weak_ptr(_audience)](auto&& inform)
        {
            if (const auto alive = audience.lock(); alive != nullptr && alive->listener != nullptr)
            {
                inform(*alive->listener);
            }
        };
        _controller.setAutomationParameterChangeHandler(
            [toListener](const std::string& name, int value)
            { toListener([&](SessionListener& listener) { listener.onParameterChanged(name, value); }); });
        _controller.setFullToneChangeHandler(
            [toListener](const controller::FullToneChangeEvent&)
            { toListener([](SessionListener& listener) { listener.onFullToneChanged(); }); });
        _controller.setPageChangeHandler(
            [toListener](const controller::PageChangeEvent& event)
            { toListener([&](SessionListener& listener) { listener.onPageChanged(event); }); });
        _controller.setModulationEntryChangeHandler(
            [toListener](const controller::ModulationEntryChangeEvent& event)
            { toListener([&](SessionListener& listener) { listener.onModulationEntryChanged(event); }); });
        _controller.setAllDataDumpProgressionHandler(
            [toListener](const controller::AllDataDumpProgressionEvent& event)
            { toListener([&](SessionListener& listener) { listener.onAllDataDumpProgression(event); }); });
        _controller.setMidiActivityHandler(
            [toListener](controller::EnumMidiDevice device)
            { toListener([&](SessionListener& listener) { listener.onMidiActivity(device); }); });
    }

    // Ports first, then the controller: start() asks the synth for its patch
    // through them. [RQ-BUG-002, RQ-BUG-003, ADR-BUG-002 (DEC-BUG-005, DEC-BUG-006)]
    void Session::start()
    {
        applyMidiSettings(_controller, *_settingsService);
        _controller.start();
        _isStarted = true;
    }

    // Must run while the output is still open, for the all-notes-off it sends.
    // [RQ-CTL-060, ADR-BUG-002 (DEC-BUG-005)]
    void Session::stop()
    {
        if (std::exchange(_isStarted, false))
        {
            _controller.stop();
        }
    }

    // [RQ-VST-003]
    void Session::setListener(SessionListener* listener)
    {
        _audience->listener = listener;
    }
}
