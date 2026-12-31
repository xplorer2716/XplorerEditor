// [RQ-VST-001, RQ-VST-003, RQ-VST-012, ADR-VST-001 (DEC-VST-001, DEC-VST-003)]
#include "Processor.hpp"

#include "PluginWindow.hpp"

#include <limits>
#include <utility>

namespace xplorer::app
{
    namespace
    {
        constexpr int PROGRAM_COUNT = 1; // VST3 wants one; the patches are not host programs
        constexpr int ONLY_PROGRAM = 0;
        constexpr std::uint8_t COMMAND_MASK = 0xF0;
        constexpr std::uint8_t PROGRAM_CHANGE = 0xC0;
        constexpr std::uint8_t SYSTEM_MESSAGE = 0xF0;
        constexpr int LONGEST_CHANNEL_MESSAGE = 3;
        constexpr int READING_ATTEMPTS = 25;
        constexpr int READING_PERIOD_MILLISECONDS = 2;
    }

    // [RQ-VST-001]
    Processor::Processor()
        : Processor(makePluginSession())
    {
    }

    // No port is open yet: hosts create plugins only to list them. [RQ-VST-012]
    Processor::Processor(std::unique_ptr<Session> session)
        : AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true)),
          _session(std::move(session))
    {
        // [RQ-VST-004, RQ-VST-007, RQ-VST-024]
        _hostParameters = std::make_unique<HostParameters>(
            *this, _session->controller(),
            [this] { updateHostDisplay(ChangeDetails{}.withNonParameterStateChanged(true)); });
        _session->controller().setTickHandler([this] { _hostParameters->applyHostChanges(); });
        // [RQ-VST-016, RQ-VST-017]
        _hostPlaying = std::make_unique<HostPlaying>(
            [&controller = _session->controller()](const PlayedMessage& message)
            {
                controller.playFromHost(static_cast<common::midi::ChannelCommand>(message.command), message.data1,
                                        message.data2);
            });
        _session->setPortChangeWrapper([this](const std::function<void()>& apply) { _hostPlaying->change(apply); });
        _session->start();
    }

    // [RQ-VST-003]
    Processor::~Processor()
    {
        _session->setPortChangeWrapper({});
    }

    // [RQ-VST-001]
    const juce::String Processor::getName() const
    {
        return JucePlugin_Name;
    }

    // Nothing depends on the audio settings. [RQ-VST-001]
    void Processor::prepareToPlay(double, int) {/* no sound is made */}

    // [RQ-VST-001]
    void Processor::releaseResources()
    {
        _hostPlaying->requestRelease(); // the host stops calling the plugin [RQ-VST-017]
    }

    // [ADR-VST-001 (DEC-VST-003)]
    bool Processor::isBusesLayoutSupported(const BusesLayout& layout) const
    {
        return layout.inputBuses.isEmpty() && layout.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
    }

    // What the host left in the buffers must be neither heard nor sent back. A
    // program change would replace the sound of the project, and an export goes
    // faster than the synth can play.
    // [RQ-VST-016, RQ-VST-023, ADR-VST-001 (DEC-VST-003)]
    void Processor::processBlock(juce::AudioBuffer<float>& audio, juce::MidiBuffer& midi)
    {
        if (!isNonRealtime())
        {
            _hostPlaying->keepAwake();
            for (const auto metadata : midi)
            {
                const auto status = metadata.data[0];
                const auto command = static_cast<std::uint8_t>(status & COMMAND_MASK);
                if (metadata.numBytes <= LONGEST_CHANNEL_MESSAGE && command < SYSTEM_MESSAGE
                    && command != PROGRAM_CHANGE)
                {
                    _hostPlaying->put({command, metadata.numBytes > 1 ? metadata.data[1] : std::uint8_t{0},
                                       metadata.numBytes > 2 ? metadata.data[2] : std::uint8_t{0}});
                }
            }
        }
        audio.clear();
        midi.clear();
    }

    // The end of a held note would be lost with the rest of the playing. Asked at
    // each block: nothing is sent once all is ended.
    // [RQ-VST-023, RQ-VST-031, ADR-VST-002 (DEC-VST-018)]
    void Processor::processBlockBypassed(juce::AudioBuffer<float>& audio, juce::MidiBuffer& midi)
    {
        _hostPlaying->keepAwake();
        _hostPlaying->requestRelease();
        audio.clear();
        midi.clear();
    }

    // A finite tail would let the host stop calling a silent plugin, thus its
    // automation. [ADR-VST-001 (DEC-VST-003)]
    double Processor::getTailLengthSeconds() const
    {
        return std::numeric_limits<double>::infinity();
    }

    // [ADR-VST-001 (DEC-VST-003)]
    bool Processor::acceptsMidi() const
    {
        return true;
    }

    // The messages of the synth do not go through the host. [ADR-VST-001 (DEC-VST-003)]
    bool Processor::producesMidi() const
    {
        return false;
    }

    // [RQ-VST-001]
    bool Processor::hasEditor() const
    {
        return true;
    }

    // [RQ-VST-003]
    juce::AudioProcessorEditor* Processor::createEditor()
    {
        return new PluginWindow(*this);
    }

    // [RQ-VST-026]
    int Processor::getNumPrograms()
    {
        return PROGRAM_COUNT;
    }

    // [RQ-VST-026]
    int Processor::getCurrentProgram()
    {
        return ONLY_PROGRAM;
    }

    // [RQ-VST-026]
    void Processor::setCurrentProgram(int) {/* there is only one */}

    // The validator refuses a program without a name. [RQ-VST-026]
    const juce::String Processor::getProgramName(int)
    {
        return getName();
    }

    // [RQ-VST-026]
    void Processor::changeProgramName(int, const juce::String&) {/* there is only one */}

    // [RQ-VST-009]
    void Processor::getStateInformation(juce::MemoryBlock& data)
    {
        const auto write = [&data](const ProjectState& saved)
        {
            const auto text = toText(saved);
            data.replaceAll(text.toRawUTF8(), text.getNumBytesAsUTF8());
        };
        {
            const std::lock_guard lock(_waitingMutex);
            if (_waiting.has_value())
            {
                write(_waiting->state); // the sound of the project is this one [RQ-VST-030]
                return;
            }
        }
        auto& controller = _session->controller();
        ProjectState state;
        // A patch that is being received is half read for a few milliseconds:
        // the project must not keep that. [RQ-VST-009]
        for (int attempt = 0; attempt < READING_ATTEMPTS; ++attempt)
        {
            const bool isWhole = controller.acceptsEdits();
            state.patch = controller.patchBytes();
            if (isWhole && controller.acceptsEdits())
            {
                break;
            }
            juce::Thread::sleep(READING_PERIOD_MILLISECONDS);
        }
        state.programNumber = controller.currentProgramNumber();
        state.midi = _session->settingsService().allUsersSettings().midiConfig;
        state.windowWidth = _windowWidth;
        write(state);
    }

    // The text is read whole before any change. Ports are opened on the message
    // thread only. [RQ-VST-009, RQ-VST-014, RQ-VST-030, ADR-VST-002 (DEC-VST-017)]
    void Processor::setStateInformation(const void* data, int size)
    {
        std::string fault;
        auto state = readProjectState(juce::String::fromUTF8(static_cast<const char*>(data), size), fault);
        const bool isReadable = state.has_value();
        if (isReadable)
        {
            const std::lock_guard lock(_waitingMutex);
            _waiting = WaitingState{std::move(*state), ++_givenStates};
        }
        const auto finish = [isReadable, fault](Processor& plugin, bool isLater)
        {
            if (isReadable)
            {
                plugin.applyWaitingState(isLater);
            }
            else
            {
                plugin._session->notify("The sound of the project was not restored: " + fault + ".");
            }
        };
        if (juce::MessageManager::existsAndIsCurrentThread())
        {
            finish(*this, _session->isBusy());
            return;
        }
        juce::MessageManager::callAsync(
            [plugin = juce::WeakReference<Processor>(this), finish]
            {
                if (plugin != nullptr)
                {
                    finish(*plugin, true);
                }
            });
    }

    // The synth gets no patch: it is read, then the user decides. A host reads
    // the parameters right after it has given a state; if that was too early,
    // they are given to it. [RQ-VST-009, RQ-VST-010, RQ-VST-011, RQ-VST-013, RQ-VST-030]
    void Processor::applyWaitingState(bool isHostToTell)
    {
        _session->whenIdle(
            [this, isHostToTell]
            {
                std::optional<WaitingState> taken;
                {
                    const std::lock_guard lock(_waitingMutex);
                    taken = _waiting;
                }
                if (!taken.has_value())
                {
                    return; // applied with an earlier call
                }
                const auto& state = taken->state;
                _session->openProject(state.midi, state.patch, state.programNumber);
                if (isHostToTell)
                {
                    _hostParameters->reportModelChanges();
                }
                else
                {
                    _hostParameters->adoptModel();
                }
                _windowWidth = state.windowWidth;
                {
                    const std::lock_guard lock(_waitingMutex);
                    if (_waiting.has_value() && _waiting->number == taken->number)
                    {
                        _waiting.reset();
                    }
                }
                // A host gives states again later, on undo for example: only
                // the editor follows. [RQ-VST-011]
                if (!std::exchange(_isProjectOpened, true))
                {
                    _session->compareWithSynth();
                }
            });
    }
}

// Entry point asked by JUCE. [RQ-VST-001]
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new xplorer::app::Processor();
}
