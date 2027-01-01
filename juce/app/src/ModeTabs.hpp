#pragma once

// The SINGLE and MULTI tabs under the canvas of the application. The plugin has
// none. [RQ-MLT-001, RQ-MLT-002, RQ-MLT-015, ADR-MLT-002 (DEC-MLT-011)]

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>

namespace xplorer::app
{
    /// The editor shown by the window.
    enum class EditorMode
    {
        Single,
        Multi,
    };

    class ModeTabs final : public juce::Component
    {
    public:
        ModeTabs();

        /// Shows the mode without choosing it. Without the multi mode, its tab is
        /// disabled and tells why.
        void show(EditorMode mode, bool isMultiAvailable);
        /// A tab was clicked, even the one shown. It changes only by show().
        std::function<void(EditorMode)> onChosen;

        void paint(juce::Graphics& g) override;
        void resized() override;

    private:
        class Tab final : public juce::Button
        {
        public:
            explicit Tab(const juce::String& name);
            void paintButton(juce::Graphics& g, bool isHovered, bool isDown) override;
        };

        Tab _single{"SINGLE"};
        Tab _multi{"MULTI"};
    };
}
