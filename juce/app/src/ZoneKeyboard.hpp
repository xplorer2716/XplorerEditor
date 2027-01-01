#pragma once

// The ranges of the zones above a keyboard of 128 notes. An end of a range is
// dragged to change a limit. [RQ-MLT-006, RQ-MLT-007, RQ-MLT-016, ADR-MLT-002 (DEC-MLT-013)]

#include "MultiLayout.hpp"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <optional>
#include <vector>

namespace xplorer::app
{
    class ZoneKeyboard final : public juce::Component
    {
    public:
        enum class End
        {
            Low,
            High,
        };

        explicit ZoneKeyboard(const MultiLayout& layout);

        /// @param zone from 1. A low limit above the high one makes an empty range.
        void show(int zone, int low, int high);
        /// The user drags an end of the range of a zone to a note.
        std::function<void(int zone, End end, int note)> onDragged;

        /// What the bar of a zone tells.
        [[nodiscard]] juce::String caption(int zone) const;

        void paint(juce::Graphics& g) override;
        void mouseMove(const juce::MouseEvent& event) override;
        void mouseDown(const juce::MouseEvent& event) override;
        void mouseDrag(const juce::MouseEvent& event) override;
        void mouseUp(const juce::MouseEvent& event) override;

    private:
        struct Range
        {
            juce::Rectangle<int> bar;
            int low = 0;
            int high = 0;
            [[nodiscard]] bool isEmpty() const { return low > high; }
        };
        struct Grip
        {
            int zone = 0;
            End end = End::Low;
        };

        [[nodiscard]] float leftOf(const Range& range) const;
        [[nodiscard]] float rightOf(const Range& range) const;
        [[nodiscard]] std::optional<Grip> gripAt(juce::Point<float> place) const;
        void paintRange(juce::Graphics& g, int zone) const;
        void paintKeys(juce::Graphics& g) const;

        std::vector<Range> _ranges;
        juce::Rectangle<int> _keys;
        bool _isWide = true;
        std::optional<Grip> _dragged;
    };
}
