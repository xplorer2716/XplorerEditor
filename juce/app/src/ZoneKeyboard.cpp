// [RQ-MLT-006, RQ-MLT-007, RQ-MLT-016, RQ-MLT-019, RQ-DSN-051, ADR-MLT-002 (DEC-MLT-013, DEC-MLT-014, DEC-MLT-015)]
#include "ZoneKeyboard.hpp"

#include "DesignTokens.hpp"
#include "MultiControls.hpp"
#include "PanelPainter.hpp"
#include "ZoneBlock.hpp"

#include <algorithm>
#include <cmath>

namespace xplorer::app
{
    // [RQ-MLT-007, RQ-MLT-016]
    ZoneKeyboard::ZoneKeyboard(const MultiLayout& layout)
        : _keys(layout.keyboard), _isWide(layout.zones.front().isWide)
    {
        const auto whole = layout.keyboard.getUnion(layout.zones.front().bar);
        setBounds(whole);
        _keys -= whole.getPosition();
        for (const auto& zone : layout.zones)
        {
            _ranges.push_back({zone.bar - whole.getPosition()});
        }
    }

    // [RQ-MLT-007]
    void ZoneKeyboard::show(int zone, int low, int high)
    {
        auto& range = _ranges[static_cast<std::size_t>(zone - 1)];
        if (range.low != low || range.high != high)
        {
            range.low = low;
            range.high = high;
            repaint(range.bar.expanded(1));
        }
    }

    // Its number, for colour is not the only mark. [RQ-MLT-007, RQ-DSN-051]
    juce::String ZoneKeyboard::caption(int zone) const
    {
        return (_isWide ? "ZONE " : "") + juce::String(zone)
               + (_ranges[static_cast<std::size_t>(zone - 1)].isEmpty() ? " EMPTY" : "");
    }

    float ZoneKeyboard::leftOf(const Range& range) const
    {
        return keyEdges(range.low, static_cast<float>(getWidth())).getStart();
    }

    float ZoneKeyboard::rightOf(const Range& range) const
    {
        return keyEdges(range.high, static_cast<float>(getWidth())).getEnd();
    }

    // The nearest end of the bar under the pointer. [RQ-MLT-007]
    std::optional<ZoneKeyboard::Grip> ZoneKeyboard::gripAt(juce::Point<float> place) const
    {
        constexpr auto REACH = static_cast<float>(tokens::component::zoneGripReach);
        for (std::size_t i = 0; i < _ranges.size(); ++i)
        {
            const auto& range = _ranges[i];
            if (place.y < static_cast<float>(range.bar.getY()) || place.y >= static_cast<float>(range.bar.getBottom()))
            {
                continue;
            }
            const float toLow = std::abs(place.x - leftOf(range));
            const float toHigh = std::abs(place.x - rightOf(range));
            if (std::min(toLow, toHigh) > REACH)
            {
                return std::nullopt;
            }
            return Grip{static_cast<int>(i) + 1, toLow < toHigh ? End::Low : End::High};
        }
        return std::nullopt;
    }

    // [RQ-MLT-007]
    void ZoneKeyboard::mouseMove(const juce::MouseEvent& event)
    {
        setMouseCursor(gripAt(event.position).has_value() ? juce::MouseCursor::LeftRightResizeCursor
                                                          : juce::MouseCursor::NormalCursor);
    }

    // [RQ-MLT-007]
    void ZoneKeyboard::mouseDown(const juce::MouseEvent& event)
    {
        _dragged = gripAt(event.position);
    }

    // [RQ-MLT-007]
    void ZoneKeyboard::mouseDrag(const juce::MouseEvent& event)
    {
        if (!_dragged.has_value())
        {
            return;
        }
        const auto& range = _ranges[static_cast<std::size_t>(_dragged->zone - 1)];
        const int note = noteAt(event.position.x, static_cast<float>(getWidth()));
        if (note != (_dragged->end == End::Low ? range.low : range.high) && onDragged)
        {
            onDragged(_dragged->zone, _dragged->end, note);
        }
    }

    // [RQ-MLT-007]
    void ZoneKeyboard::mouseUp(const juce::MouseEvent&)
    {
        _dragged.reset();
    }

    // [RQ-MLT-006, RQ-MLT-007, RQ-MLT-019]
    void ZoneKeyboard::paintRange(juce::Graphics& g, int zone) const
    {
        const auto& range = _ranges[static_cast<std::size_t>(zone - 1)];
        const auto hue = liveBlockColour(*this, blockOfZone(zone));
        const auto bar = range.bar.toFloat();
        g.setColour(tokens::semantic::surfaceBase.withAlpha(tokens::component::blockFillAlpha));
        g.fillRoundedRectangle(bar, tokens::semantic::radiusControl);

        const float left = leftOf(range);
        const float right = rightOf(range);
        const auto played = bar.withLeft(std::min(left, right)).withRight(std::max(left, right));
        if (!range.isEmpty())
        {
            g.setColour(hue.withAlpha(2.0F * tokens::component::blockFillAlpha));
            g.fillRoundedRectangle(played, tokens::semantic::radiusControl);
        }
        g.setColour(hue);
        g.drawRoundedRectangle(played.reduced(tokens::semantic::strokeBorder / 2.0F), tokens::semantic::radiusControl,
                               tokens::semantic::strokeBorder);

        constexpr auto GRIP = static_cast<float>(tokens::component::zoneGripWidth);
        g.setColour(tokens::semantic::diagramTitle);
        g.fillRoundedRectangle(bar.withX(left).withWidth(GRIP), tokens::semantic::strokeBorder);
        g.fillRoundedRectangle(bar.withX(right - GRIP).withWidth(GRIP), tokens::semantic::strokeBorder);

        const auto font = panelFont(_isWide ? tokens::semantic::textSmall : tokens::semantic::textDense, true);
        const auto text = caption(zone);
        // Beside a range too short for it, and always whole.
        const float width = juce::GlyphArrangement::getStringWidth(font, text) + 2.0F * GRIP;
        float x = played.getCentreX() - width / 2.0F;
        if (played.getWidth() < width + 2.0F * GRIP)
        {
            x = played.getRight() + width <= bar.getRight() ? played.getRight() : played.getX() - width;
        }
        g.setColour(tokens::semantic::textPrimary);
        g.setFont(font);
        g.drawText(text, bar.withX(x).withWidth(width), juce::Justification::centred, false);
    }

    // The black keys over the white ones. [RQ-MLT-007, RQ-MLT-019]
    void ZoneKeyboard::paintKeys(juce::Graphics& g) const
    {
        constexpr int NOTES = 128;
        constexpr int NOTES_PER_OCTAVE = 12;
        constexpr int NAME_ABOVE_BOTTOM = 4;
        const auto keys = _keys.toFloat();
        for (const bool isWhite : {true, false})
        {
            const float height = isWhite ? keys.getHeight() : keys.getHeight() * tokens::component::zoneBlackKeyHeight;
            for (int note = 0; note < NOTES; ++note)
            {
                if (isWhiteKey(note) != isWhite)
                {
                    continue;
                }
                const auto edges = keyEdges(note, keys.getWidth());
                const juce::Rectangle<float> key(edges.getStart(), keys.getY(), edges.getLength(), height);
                g.setColour(isWhite ? tokens::semantic::diagramFrame : tokens::semantic::surfaceBase);
                g.fillRect(key);
                g.setColour(tokens::semantic::surfaceBase);
                g.drawRect(key, tokens::semantic::strokeBorder / 2.0F);
                if (note % NOTES_PER_OCTAVE == 0)
                {
                    paintCaption(g, {juce::roundToInt(key.getCentreX()), _keys.getBottom() - NAME_ABOVE_BOTTOM},
                                 noteName(note), tokens::semantic::textDense, tokens::semantic::surfaceBase);
                }
            }
        }
    }

    // [RQ-MLT-007]
    void ZoneKeyboard::paint(juce::Graphics& g)
    {
        for (int zone = 1; zone <= static_cast<int>(_ranges.size()); ++zone)
        {
            paintRange(g, zone);
        }
        if (g.getClipBounds().intersects(_keys))
        {
            paintKeys(g);
        }
    }
}
