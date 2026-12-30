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
        const auto text = toText(state);
        data.replaceAll(text.toRawUTF8(), text.getNumBytesAsUTF8());
    }

    // [RQ-VST-009]
    void Processor::setStateInformation(const void* data, int size)
    {
        const auto text = juce::String::fromUTF8(static_cast<const char*>(data), size);
        if (juce::MessageManager::existsAndIsCurrentThread())
        {
            restore(text);
            return;
        }
        // Ports are opened on the message thread only.
        juce::MessageManager::callAsync(
            [plugin = juce::WeakReference<Processor>(this), text]
            {
                if (plugin != nullptr)
                {
                    plugin->restore(text);
                }
            });
    }

    // The text is read whole before any change. The synth gets no patch: it is
    // read, then the user decides. [RQ-VST-009, RQ-VST-011, RQ-VST-010, RQ-VST-013, RQ-VST-014]
    void Processor::restore(const juce::String& text)
    {
        std::string fault;
        const auto state = readProjectState(text, fault);
        if (!state.has_value())
        {
            _session->notify("The sound of the project was not restored: " + fault + ".");
            return;
        }
        _session->whenIdle(
            [this, state = *state]
            {
                auto settings = _session->settingsService().allUsersSettings();
                settings.midiConfig = state.midi;
                _session->settingsService().saveSettings(settings);
                _session->applySettings();
                _session->controller().restorePatch(state.patch, state.programNumber);
                _hostParameters->adoptModel();
                _windowWidth = state.windowWidth;
                // A host gives states again later, on undo for example: only
                // the editor follows. [RQ-VST-011]
                _session->forgetDifference();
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
