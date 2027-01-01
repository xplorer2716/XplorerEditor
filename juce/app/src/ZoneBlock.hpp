#pragma once

// The settings of one zone in the MULTI tab. [RQ-MLT-006, RQ-MLT-016, ADR-MLT-002 (DEC-MLT-013)]

#include "MultiControls.hpp"
#include "MultiLayout.hpp"

#include <array>

namespace xplorer::app
{
    /// Number of a note, then its name, 60 being C3 as in the piano window. [RQ-MLT-006]
    [[nodiscard]] juce::String noteName(int note);

    /// Limit of a zone, in a field without arrow: dragged, or typed after a double
    /// click. [RQ-MLT-006]
    class NoteField final : public MultiKnob
    {
    public:
        NoteField(std::string setting, juce::String label);
        void paint(juce::Graphics& g) override;
    };

    class ZoneBlock final : public juce::Component
    {
    public:
        /// @param zone from 1
        ZoneBlock(int zone, const ZonePlace& place);

        [[nodiscard]] std::array<MultiControl*, 4> controls() { return {&_input, &_mode, &_low, &_high}; }
        [[nodiscard]] NoteField& low() { return _low; }
        [[nodiscard]] NoteField& high() { return _high; }

        void paint(juce::Graphics& g) override;

    private:
        const int _zone;
        const ZonePlace _place;
        MultiComboBox _input;
        MultiComboBox _mode;
        NoteField _low;
        NoteField _high;
    };
}
