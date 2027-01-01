#pragma once

// What the SINGLE and MULTI tabs draw the same way: the panel, the frame of a
// block and the header of a section.
// [RQ-GUI-037, RQ-GUI-044, RQ-GUI-062, RQ-MLT-019, ADR-MLT-002 (DEC-MLT-013)]

#include <juce_graphics/juce_graphics.h>

namespace xplorer::app
{
    /// Wood on each side of the panel, in canvas px.
    inline constexpr int PANEL_RAIL_WIDTH = 28;

    [[nodiscard]] juce::Font panelFont(float size, bool bold);
    /// Metal plate and wood rails over the whole canvas, the same at each call.
    void paintPanelPlate(juce::Graphics& g);
    /// Tinted when `block` is given, else the neutral frame of a sub-panel.
    void paintBlockFrame(juce::Graphics& g, float x, float y, float w, float h, const juce::Colour* block);
    /// `width` covers the label and its rule.
    void paintSectionHeader(juce::Graphics& g, juce::Point<int> baselineStart, const juce::String& label,
                            const juce::Colour& block, int width);
}
