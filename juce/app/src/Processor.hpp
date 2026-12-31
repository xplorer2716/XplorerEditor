#pragma once

// What a plugin host sees of Xplorer: an external instrument, whose sound comes
// from the synth, so its output is silent. It owns the session, which outlives
// the window. [RQ-VST-001, RQ-VST-003, ADR-VST-001 (DEC-VST-001, DEC-VST-003)]

#include "HostParameters.hpp"
#include "SessionFactory.hpp"

#include "xplorer/app/HostPlaying.hpp"
#include "ProjectState.hpp"

#include <juce_audio_processors/juce_audio_processors.h>

#include <mutex>
#include <optional>

namespace xplorer::app
{
    class Processor final : public juce::AudioProcessor
    {
    public:
        Processor();
        /// With another session than that of the product, for the tests.
        explicit Processor(std::unique_ptr<Session> session);
        ~Processor() override;

        [[nodiscard]] Session& session() { return *_session; }
        [[nodiscard]] HostParameters& hostParameters() { return *_hostParameters; }

        /// Width of the window, kept with the project; 0 before the first one.
        /// [RQ-VST-019]
        [[nodiscard]] int windowWidth() const { return _windowWidth; }
        void setWindowWidth(int width) { _windowWidth = width; }

        const juce::String getName() const override;
        void prepareToPlay(double sampleRate, int maximumBlockSize) override;
        void releaseResources() override;
        void processBlock(juce::AudioBuffer<float>& audio, juce::MidiBuffer& midi) override;
        void processBlockBypassed(juce::AudioBuffer<float>& audio, juce::MidiBuffer& midi) override;
        double getTailLengthSeconds() const override;
        bool acceptsMidi() const override;
        bool producesMidi() const override;

        bool hasEditor() const override;
        juce::AudioProcessorEditor* createEditor() override;

        int getNumPrograms() override;
        int getCurrentProgram() override;
        void setCurrentProgram(int index) override;
        const juce::String getProgramName(int index) override;
        void changeProgramName(int index, const juce::String& name) override;

        void getStateInformation(juce::MemoryBlock& state) override;
        void setStateInformation(const void* data, int size) override;

    private:
        bool isBusesLayoutSupported(const BusesLayout& layout) const override;
        void applyWaitingState(bool isHostToTell);
        void applyWaitingStateNow(bool isHostToTell);

        juce::SharedResourcePointer<ProcessLog> _log;
        // Before the session, whose sending thread uses them: destroyed after it.
        std::unique_ptr<HostParameters> _hostParameters;
        std::unique_ptr<Session> _session;
        std::unique_ptr<HostPlaying> _hostPlaying; // ends its notes while the output is open
        std::atomic<int> _windowWidth{0};
        /// Given by the host and not applied yet. [RQ-VST-030]
        struct WaitingState
        {
            ProjectState state;
            int number = 0; ///< tells it from a later one
        };
        mutable std::mutex _waitingMutex;
        std::optional<WaitingState> _waiting;
        int _givenStates = 0;
        bool _isProjectOpened = false; // the first state was given [RQ-VST-011]

        JUCE_DECLARE_WEAK_REFERENCEABLE(Processor)
        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(Processor)
    };
}
