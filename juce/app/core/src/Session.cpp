// The editing session, independent of its window.
// [RQ-VST-003, ADR-VST-001 (DEC-VST-001)]
#include "xplorer/app/Session.hpp"

#include "common/midi/ReservedMidiBackend.hpp"
#include "midiapp/service/Logger.hpp"
#include "xplorer/app/MidiAutomationTable.hpp"
#include "xplorer/model/XpanderTone.hpp"

#include <algorithm>
#include <stdexcept>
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
                     std::string productNameAndVersion, Product product)
        : _product(product),
          _dispatcher(std::move(dispatcher)),
          _backend(std::move(backend)),
          _settingsService(std::move(settingsService)),
          _controller(*_backend, *_settingsService, _dispatcher, std::move(productNameAndVersion))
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
        applySettings();
        if (_product == Product::Plugin)
        {
            _controller.startWithoutSynchronizing(); // [RQ-VST-012]
        }
        else
        {
            _controller.start();
        }
        _isStarted = true;
    }

    // [RQ-VST-017]
    void Session::applySettings()
    {
        const auto apply = [this]
        {
            if (_product == Product::Plugin)
            {
                // A project without a port must close that of the former one,
                // and the output reserved here be free again. [RQ-VST-010]
                _controller.closeMidiDevices();
            }
            applyMidiSettings(_controller, *_settingsService);
        };
        if (_portChangeWrapper)
        {
            _portChangeWrapper(apply);
        }
        else
        {
            apply();
        }
        if (_product == Product::Plugin)
        {
            reportClosedOutput();
        }
    }

    // [RQ-VST-013, RQ-VST-015]
    void Session::reportClosedOutput()
    {
        const auto& name = _settingsService->allUsersSettings().midiConfig.synthOutputDeviceName;
        if (!name.empty() && !_controller.hasSynthOutput())
        {
            notify("MIDI output \"" + name
                   + (common::midi::ReservedMidiBackend::isReserved(name)
                          ? "\" is already used by another Xplorer plugin."
                          : "\" is not available.")
                   + " Nothing is sent to the synthesizer.");
        }
    }

    // [RQ-VST-013, RQ-VST-014]
    void Session::notify(const std::string& text)
    {
        if (_audience->listener != nullptr)
        {
            _audience->listener->onNotice(text);
        }
        else
        {
            _waitingNotice = text;
        }
    }

    // Must run while the output is still open, for the all-notes-off it sends.
    // [RQ-CTL-060, ADR-BUG-002 (DEC-BUG-005)]
    void Session::stop()
    {
        endCommands(); // the one in progress uses the ports
        if (std::exchange(_isStarted, false))
        {
            _controller.stop();
        }
    }

    // [RQ-VST-025, ADR-VST-001 (DEC-VST-009)]
    void Session::run(std::function<void()> command, std::function<void(const std::string&)> onFailure)
    {
        if (_product == Product::Application)
        {
            if (!onFailure)
            {
                command();
                return;
            }
            try
            {
                command();
            }
            catch (const std::exception& e)
            {
                onFailure(e.what());
            }
            return;
        }
        runOnOwnThread(std::move(command), std::move(onFailure));
    }

    // [RQ-VST-025, RQ-GUI-084]
    void Session::runOnOwnThread(std::function<void()> command, std::function<void(const std::string&)> onFailure)
    {
        if (_commands == nullptr)
        {
            _commands = std::make_unique<CommandThread>();
        }
        if (++_audience->pendingCommands == 1 && _audience->listener != nullptr)
        {
            _audience->listener->onBusyChanged(true);
        }
        _commands->add(
            [command = std::move(command), onFailure = std::move(onFailure), dispatcher = _dispatcher,
             audience = std::weak_ptr(_audience)]
            {
                std::string failure;
                try
                {
                    command();
                }
                catch (const std::exception& e)
                {
                    failure = e.what();
                }
                dispatcher->post(
                    [audience, failure, onFailure]
                    {
                        if (const auto alive = audience.lock(); alive != nullptr)
                        {
                            finishCommand(*alive);
                            if (!failure.empty() && onFailure)
                            {
                                onFailure(failure);
                            }
                        }
                    });
            });
    }

    // The flag first: a bank would else be sent to its end, tens of seconds
    // later. [RQ-VST-025, RQ-GUI-084]
    void Session::endCommands()
    {
        _isEnding = true;
        _commands.reset();
        _isEnding = false;
    }

    // [RQ-GUI-084, RQ-CTL-005, ADR-VST-001 (DEC-VST-014)]
    void Session::sendBank(const std::string& fileName, std::function<void(const std::string&)> onFailure)
    {
        runOnOwnThread(
            [this, fileName]
            {
                _controller.restoreAllDataDumpToSynth(
                    fileName,
                    [this](int index, int total)
                    {
                        if (_isEnding)
                        {
                            throw std::runtime_error("The transfer was interrupted.");
                        }
                        _dispatcher->post(
                            [audience = std::weak_ptr(_audience), done = index + 1, total]
                            {
                                if (const auto alive = audience.lock();
                                    alive != nullptr && alive->listener != nullptr)
                                {
                                    alive->listener->onSendingProgress(done, total);
                                }
                            });
                    });
            },
            std::move(onFailure));
    }

    // [RQ-VST-025]
    void Session::finishCommand(Audience& audience)
    {
        if (--audience.pendingCommands > 0)
        {
            return;
        }
        if (audience.listener != nullptr)
        {
            audience.listener->onBusyChanged(false);
        }
        for (const auto& action : std::exchange(audience.idleActions, {}))
        {
            action();
        }
    }

    // [RQ-VST-025]
    void Session::whenIdle(std::function<void()> action)
    {
        if (isBusy())
        {
            _audience->idleActions.push_back(std::move(action));
        }
        else
        {
            action();
        }
    }

    // [RQ-VST-003]
    void Session::setListener(SessionListener* listener)
    {
        _audience->listener = listener;
        if (listener != nullptr && !_waitingNotice.empty())
        {
            listener->onNotice(std::exchange(_waitingNotice, {}));
        }
    }
}
