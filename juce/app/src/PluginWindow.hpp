#pragma once

// The window of the plugin in its host: the canvas of the application without
// its menu bar. [RQ-VST-003, RQ-VST-018, RQ-VST-019, ADR-VST-001 (DEC-VST-013)]

#include "MainComponent.hpp"
#include "Processor.hpp"

#include <juce_audio_processors/juce_audio_processors.h>

namespace xplorer::app
{
    class PluginWindow final : public juce::AudioProcessorEditor
    {
    public:
        explicit PluginWindow(Processor& processor);

        void resized() override;
        void paint(juce::Graphics& g) override;

    private:
        Processor& _owner;
        MainComponent _canvas;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PluginWindow)
    };
}
