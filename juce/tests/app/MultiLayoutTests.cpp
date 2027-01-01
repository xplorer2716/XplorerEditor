#include <catch2/catch_test_macros.hpp>

#include "MultiLayout.hpp"
#include "PanelPainter.hpp"
#include "xplorer/app/ControlTable.hpp"

#include <set>
#include <string>
#include <vector>

using namespace xplorer::app;

namespace
{
    struct Placed
    {
        std::string name;
        juce::Rectangle<int> place;
    };

    std::vector<Placed> controlsOf(const MultiLayout& layout)
    {
        const auto& v = layout.vibrato;
        std::vector<Placed> all{{"speed", v.speed.control}, {"speed by", v.speedSource.control},
                                {"speed amount", v.speedAmount.control}, {"wave", v.wave.control}, {"lag", v.lag.control},
                                {"amplitude", v.amplitude.control}, {"amplitude by", v.amplitudeSource.control},
                                {"amplitude amount", v.amplitudeAmount.control}, {"keyboard", layout.keyboard}};
        int number = 1;
        for (const auto& voice : layout.voices)
        {
            const auto origin = voice.column.getPosition();
            const auto name = "voice " + std::to_string(number++) + " ";
            all.push_back({name + "patch", voice.patch + origin});
            all.push_back({name + "source", voice.source + origin});
            all.push_back({name + "transpose", voice.transpose.control + origin});
            all.push_back({name + "pan", voice.pan.control + origin});
            all.push_back({name + "volume", voice.volume.control + origin});
            if (!voice.name.isEmpty())
            {
                all.push_back({name + "name", voice.name + origin});
            }
        }
        number = 1;
        for (const auto& zone : layout.zones)
        {
            const auto origin = zone.block.getPosition();
            const auto name = "zone " + std::to_string(number++) + " ";
            all.push_back({name + "input", zone.input.control + origin});
            all.push_back({name + "mode", zone.mode.control + origin});
            all.push_back({name + "low", zone.low.control + origin});
            all.push_back({name + "high", zone.high.control + origin});
            all.push_back({name + "bar", zone.bar});
        }
        for (const auto& spec : controlTable()) // over the panel, in both tabs
        {
            if (spec.kind == ControlKind::VacuumFluoDisplayControl || spec.kind == ControlKind::BackgroundImageButton)
            {
                all.push_back({spec.id, {spec.x, spec.y, spec.width, spec.height}});
            }
        }
        return all;
    }
}

SCENARIO("The controls of the MULTI tab neither overlap nor are cut", "[RQ-MLT-016][DEC-MLT-014]")
{
    for (const auto& [voices, zones] : {std::pair{6, 3}, std::pair{12, 6}})
    {
        GIVEN(std::to_string(voices) + " voices and " + std::to_string(zones) + " zones")
        {
            const auto layout = multiLayout(voices, zones);
            const auto controls = controlsOf(layout);
            const juce::Rectangle<int> between(PANEL_RAIL_WIDTH, 0, LOGICAL_CANVAS_WIDTH - 2 * PANEL_RAIL_WIDTH,
                                               LOGICAL_CANVAS_HEIGHT);
            THEN("each control is alone, whole, between the wood rails")
            {
                for (std::size_t i = 0; i < controls.size(); ++i)
                {
                    CAPTURE(controls[i].name);
                    CHECK_FALSE(controls[i].place.isEmpty());
                    CHECK(between.contains(controls[i].place));
                    for (std::size_t j = i + 1; j < controls.size(); ++j)
                    {
                        CAPTURE(controls[j].name);
                        CHECK_FALSE(controls[i].place.intersects(controls[j].place));
                    }
                }
            }
            THEN("the columns and the blocks use the whole width")
            {
                CHECK(layout.voices.front().column.getX() == layout.keyboard.getX());
                CHECK(layout.voices.back().column.getRight() == layout.keyboard.getRight());
                CHECK(layout.zones.front().block.getX() == layout.keyboard.getX());
                CHECK(layout.zones.back().block.getRight() == layout.keyboard.getRight());
            }
            THEN("the captions stay within their column")
            {
                for (const auto& voice : layout.voices)
                {
                    CHECK(voice.volume.caption.y < voice.column.getHeight());
                    CHECK(voice.pan.caption.y < voice.column.getHeight());
                }
            }
        }
    }
}

SCENARIO("The voices go two by two in the colours of the zones", "[RQ-MLT-004][RQ-MLT-006][DEC-MLT-015]")
{
    GIVEN("12 voices and 6 zones")
    {
        THEN("voices 1 and 2 are as zone 1, and so on, and no zone has the colour of another")
        {
            std::set<BlockId> different;
            for (int zone = 1; zone <= 6; ++zone)
            {
                CHECK(blockOfVoice(2 * zone - 1) == blockOfZone(zone));
                CHECK(blockOfVoice(2 * zone) == blockOfZone(zone));
                different.insert(blockOfZone(zone));
            }
            CHECK(different.size() == 6);
        }
    }
}

SCENARIO("The keyboard has its 128 notes from edge to edge", "[RQ-MLT-007]")
{
    GIVEN("a keyboard")
    {
        constexpr float WIDTH = 1164.0F;
        THEN("it begins with note 0 and ends with note 127")
        {
            CHECK(keyEdges(0, WIDTH).getStart() == 0.0F);
            CHECK(std::abs(keyEdges(127, WIDTH).getEnd() - WIDTH) < 0.01F);
        }
        THEN("the note under the middle of a key is this one")
        {
            for (int note = 0; note < 128; ++note)
            {
                // Above the black keys, the white ones show their lower part only:
                // a point near their free edge is taken.
                const auto edges = keyEdges(note, WIDTH);
                const float middle = edges.getStart() + edges.getLength() / 2.0F;
                CHECK(noteAt(middle, WIDTH) == note);
            }
        }
        THEN("outside, it is the nearest end")
        {
            CHECK(noteAt(-5.0F, WIDTH) == 0);
            CHECK(noteAt(WIDTH + 5.0F, WIDTH) == 127);
        }
    }
}
