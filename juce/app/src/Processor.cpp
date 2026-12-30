// [RQ-VST-001, RQ-VST-003, RQ-VST-012, ADR-VST-001 (DEC-VST-001, DEC-VST-003)]
#include "Processor.hpp"

#include "PluginWindow.hpp"

#include <limits>

namespace xplorer::app
{
    namespace
    {
        constexpr int PROGRAM_COUNT = 1; // VST3 wants one; the patches are not host programs
        constexpr int ONLY_PROGRAM = 0;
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
        _session->start();
    }

    // [RQ-VST-003]
    Processor::~Processor() = default;

    // [RQ-VST-001]
    const juce::String Processor::getName() const
    {
        return JucePlugin_Name;
    }

    // Nothing depends on the audio settings. [RQ-VST-001]
    void Processor::prepareToPlay(double, int) {/* no sound is made */}

    // [RQ-VST-001]
    void Processor::releaseResources() {/* no sound is made */}

    // [ADR-VST-001 (DEC-VST-003)]
    bool Processor::isBusesLayoutSupported(const BusesLayout& layout) const
    {
        return layout.inputBuses.isEmpty() && layout.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
    }

    // What the host left in the buffers must be neither heard nor sent back.
    // [RQ-VST-023, ADR-VST-001 (DEC-VST-003)]
    void Processor::processBlock(juce::AudioBuffer<float>& audio, juce::MidiBuffer& midi)
    {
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
    void Processor::getStateInformation(juce::MemoryBlock&) {/* TASK-VST-010 */}

    // [RQ-VST-009]
    void Processor::setStateInformation(const void*, int) {/* TASK-VST-010 */}
}

// Entry point asked by JUCE. [RQ-VST-001]
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new xplorer::app::Processor();
}
