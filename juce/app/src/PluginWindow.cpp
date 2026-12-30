// [RQ-VST-018, RQ-VST-019, ADR-VST-001 (DEC-VST-013)]
#include "PluginWindow.hpp"

#include "xplorer/app/ControlTable.hpp"

namespace xplorer::app
{
    namespace
    {
        // A laptop screen at least, and the largest preset of the application.
        constexpr float SMALLEST_SCALE = 0.5F;
        constexpr float LARGEST_SCALE = WINDOW_SCALE_PRESETS.back();
    }

    // [RQ-VST-019]
    PluginWindow::PluginWindow(Processor& processor)
        : juce::AudioProcessorEditor(processor), _canvas(processor.session())
    {
        addAndMakeVisible(_canvas);
        setResizable(true, true);
        getConstrainer()->setFixedAspectRatio(static_cast<double>(LOGICAL_CANVAS_WIDTH) / LOGICAL_CANVAS_HEIGHT);
        setResizeLimits(juce::roundToInt(LOGICAL_CANVAS_WIDTH * SMALLEST_SCALE),
                        juce::roundToInt(LOGICAL_CANVAS_HEIGHT * SMALLEST_SCALE),
                        juce::roundToInt(LOGICAL_CANVAS_WIDTH * LARGEST_SCALE),
                        juce::roundToInt(LOGICAL_CANVAS_HEIGHT * LARGEST_SCALE));
        setSize(LOGICAL_CANVAS_WIDTH, LOGICAL_CANVAS_HEIGHT);
    }

    // [RQ-VST-019]
    void PluginWindow::resized()
    {
        _canvas.setTransform(canvasTransform(getLocalBounds()));
    }

    // Bars when a host imposes other proportions. [RQ-VST-019]
    void PluginWindow::paint(juce::Graphics& g)
    {
        g.fillAll(juce::Colours::black);
    }
}
