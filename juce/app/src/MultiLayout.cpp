// [RQ-MLT-004, RQ-MLT-006, RQ-MLT-007, RQ-MLT-008, RQ-MLT-016, RQ-MLT-019,
//  ADR-MLT-002 (DEC-MLT-014)]
#include "MultiLayout.hpp"

#include "DesignTokens.hpp"
#include "xplorer/app/ControlTable.hpp"

#include <algorithm>

namespace xplorer::app
{
    namespace
    {
        using Box = juce::Rectangle<int>;
        using Spot = juce::Point<int>;

        // The sizes are tokens; the places are those of the accepted mockup, as the
        // control table holds those of the SINGLE tab.
        constexpr int LEFT = tokens::component::panelMargin;
        constexpr int RIGHT = LOGICAL_CANVAS_WIDTH - tokens::component::panelMargin;
        constexpr int BLOCK_H = tokens::component::multiBlockHeight;
        constexpr int COMBO_H = tokens::component::multiComboHeight;
        constexpr int KNOB = tokens::component::multiKnobSize;

        constexpr int NOTES = 128;
        constexpr int NOTES_PER_OCTAVE = 12;
        constexpr int WHITE_KEYS_PER_OCTAVE = 7;
        constexpr int WHITE_KEYS = 75; // of 128 notes
        constexpr std::array WHITE_STEPS{0, 2, 4, 5, 7, 9, 11};

        struct Columns
        {
            float width = 0.0F;
            int gap = 0;

            // Rounded at each edge: no gap between the columns is a pixel wider.
            [[nodiscard]] Box at(int index, int y, int height) const
            {
                const auto x = static_cast<float>(LEFT) + static_cast<float>(index) * (width + static_cast<float>(gap));
                const int left = juce::roundToInt(x);
                return {left, y, juce::roundToInt(x + width) - left, height};
            }
        };

        Columns columnsFor(int count, int wideCount)
        {
            const int gap = count <= wideCount ? tokens::component::multiColumnGap : tokens::component::multiColumnGapNarrow;
            return {static_cast<float>(RIGHT - LEFT - gap * (count - 1)) / static_cast<float>(count), gap};
        }

        // [RQ-MLT-008]
        FieldPlace fieldAt(int centre, int y, int width, int height, int captionBelow)
        {
            return {Box(centre - width / 2, y, width, height), Spot(centre, y + height + captionBelow)};
        }

        // [RQ-MLT-008]
        VibratoPlace vibratoPlace()
        {
            constexpr int TITLE_Y = 16;
            constexpr int KNOB_Y = 62;
            constexpr int COMBO_Y = KNOB_Y + (KNOB - COMBO_H) / 2;
            constexpr int CAPTION_BELOW_KNOB = 13;
            constexpr int CAPTION_BELOW_COMBO = CAPTION_BELOW_KNOB + KNOB_Y + KNOB - COMBO_Y - COMBO_H;
            const auto knob = [](int centre) { return fieldAt(centre, KNOB_Y, KNOB, KNOB, CAPTION_BELOW_KNOB); };
            const auto combo = [](int centre, int width)
            { return fieldAt(centre, COMBO_Y, width, COMBO_H, CAPTION_BELOW_COMBO); };
            return {Box(LEFT, TITLE_Y, 422, BLOCK_H), Box(520, TITLE_Y, 320, BLOCK_H),
                    knob(82),       combo(164, 76), knob(244), combo(339, 106),
                    combo(437, 56), knob(565),      combo(667, 80), knob(771)};
        }

        // [RQ-MLT-004, RQ-MLT-005]
        VoicePlace voicePlace(const Columns& columns, int index)
        {
            constexpr int TOP = 186;
            constexpr int HEIGHT = 262;
            constexpr float NARROWEST_WIDE_COLUMN = 150.0F;
            constexpr int VALUE_BELOW_KNOB = 9;
            constexpr int CAPTION_BELOW_KNOB = 21;
            constexpr int VALUE_BELOW_FADER = 14;
            constexpr int CAPTION_BELOW_FADER = 26;

            VoicePlace place;
            place.column = columns.at(index, TOP, HEIGHT);
            place.isWide = columns.width > NARROWEST_WIDE_COLUMN;
            const int width = place.column.getWidth();
            place.title = {0, 0, width, BLOCK_H};
            const auto knob = [width](float ratio, int y)
            {
                const int centre = juce::roundToInt(static_cast<float>(width) * ratio);
                return KnobPlace{Box(centre - KNOB / 2, y, KNOB, KNOB), Spot(centre, y + KNOB + VALUE_BELOW_KNOB),
                                 Spot(centre, y + KNOB + CAPTION_BELOW_KNOB)};
            };
            // The handle goes past the track by its half, at both ends.
            const auto fader = [width](float ratio, int y, int track)
            {
                constexpr int FADER = tokens::component::faderWidth;
                constexpr int HANDLE = tokens::component::faderHandleHeight;
                const int centre = juce::roundToInt(static_cast<float>(width) * ratio);
                return KnobPlace{Box(centre - FADER / 2, y - HANDLE / 2, FADER, track + HANDLE),
                                 Spot(centre, y + track + VALUE_BELOW_FADER), Spot(centre, y + track + CAPTION_BELOW_FADER)};
            };
            const int inset = place.isWide ? tokens::component::multiInset : tokens::component::multiInsetNarrow;
            const auto combo = [width, inset](int y) { return Box(inset, y, width - 2 * inset, COMBO_H); };
            if (place.isWide)
            {
                place.patch = combo(34);
                place.source = combo(61);
                place.transpose = knob(0.3F, 96);
                place.pan = knob(0.3F, 176);
                place.volume = fader(0.74F, 98, 128);
            }
            else
            {
                place.name = {inset, BLOCK_H + 2, width - 2 * inset, 18};
                place.patch = combo(47);
                place.source = combo(73);
                place.transpose = knob(0.27F, 98);
                place.pan = knob(0.73F, 98);
                place.volume = fader(0.5F, 160, 70);
            }
            return place;
        }

        // [RQ-MLT-006, RQ-MLT-007]
        ZonePlace zonePlace(const Columns& columns, int index)
        {
            constexpr int TOP = 488;
            constexpr float NARROWEST_WIDE_BLOCK = 300.0F;
            constexpr int CAPTION_BELOW = 11;
            constexpr int FIRST_ROW = 32;
            constexpr int SECOND_ROW = 70;
            const auto field = [](int x, int y, int width)
            { return FieldPlace{Box(x, y, width, COMBO_H), Spot(x + width / 2, y + COMBO_H + CAPTION_BELOW)}; };

            ZonePlace place;
            place.isWide = columns.width > NARROWEST_WIDE_BLOCK;
            place.block = columns.at(index, TOP, place.isWide ? 72 : 108);
            const int width = place.block.getWidth();
            place.title = {0, 0, width, BLOCK_H};
            if (place.isWide)
            {
                place.input = field(8, FIRST_ROW, 74);
                place.mode = field(92, FIRST_ROW, 104);
                place.low = field(206, FIRST_ROW, 74);
                place.high = field(290, FIRST_ROW, 74);
            }
            else
            {
                place.input = field(4, FIRST_ROW, 74);
                place.mode = field(width - 102, FIRST_ROW, 98);
                place.low = field(4, SECOND_ROW, 80);
                place.high = field(width - 84, SECOND_ROW, 80);
            }
            const int height = place.isWide ? tokens::component::zoneBarHeight : tokens::component::zoneBarHeightNarrow;
            const int firstBar = TOP + (place.isWide ? 82 : 116);
            place.bar = {LEFT, firstBar + index * (height + tokens::component::zoneBarGap), RIGHT - LEFT, height};
            return place;
        }
    }

    // [RQ-MLT-016, DEC-MLT-014]
    MultiLayout multiLayout(int voiceCount, int zoneCount)
    {
        constexpr int WIDE_VOICES = 6;
        constexpr int WIDE_ZONES = 3;
        constexpr int VIBRATO_BASELINE = 160;
        constexpr int VOICES_BASELINE = 470;
        constexpr int ZONES_BASELINE = 774;
        constexpr int KEYBOARD_BOTTOM = 752;

        MultiLayout layout;
        layout.vibrato = vibratoPlace();
        const auto voices = columnsFor(voiceCount, WIDE_VOICES);
        for (int i = 0; i < voiceCount; ++i)
        {
            layout.voices.push_back(voicePlace(voices, i));
        }
        const auto zones = columnsFor(zoneCount, WIDE_ZONES);
        for (int i = 0; i < zoneCount; ++i)
        {
            layout.zones.push_back(zonePlace(zones, i));
        }
        const int keysTop = layout.zones.back().bar.getBottom() + 2 * tokens::component::zoneBarGap;
        layout.keyboard = {LEFT, keysTop, RIGHT - LEFT, KEYBOARD_BOTTOM - keysTop};
        layout.vibratoHeader = {LEFT, VIBRATO_BASELINE};
        layout.voicesHeader = {LEFT, VOICES_BASELINE};
        layout.zonesHeader = {LEFT, ZONES_BASELINE};
        layout.vibratoHeaderWidth = 878; // the display begins after it
        layout.headerWidth = RIGHT - LEFT;
        return layout;
    }

    // [RQ-MLT-007]
    bool isWhiteKey(int note)
    {
        return std::ranges::find(WHITE_STEPS, note % NOTES_PER_OCTAVE) != WHITE_STEPS.end();
    }

    // A black key is centred on the limit of its neighbours. [RQ-MLT-007]
    juce::Range<float> keyEdges(int note, float keyboardWidth)
    {
        const float white = keyboardWidth / static_cast<float>(WHITE_KEYS);
        const int step = note % NOTES_PER_OCTAVE;
        const auto before = std::ranges::count_if(WHITE_STEPS, [step](int each) { return each < step; });
        const float left =
            static_cast<float>(note / NOTES_PER_OCTAVE * WHITE_KEYS_PER_OCTAVE + static_cast<int>(before)) * white;
        if (isWhiteKey(note))
        {
            return {left, left + white};
        }
        const float half = white * tokens::component::zoneBlackKeyWidth / 2.0F;
        return {left - half, left + half};
    }

    // The black keys come first, being over the white ones. [RQ-MLT-007]
    int noteAt(float x, float keyboardWidth)
    {
        for (const bool isWhite : {false, true})
        {
            for (int note = 0; note < NOTES; ++note)
            {
                if (isWhiteKey(note) == isWhite && keyEdges(note, keyboardWidth).contains(x))
                {
                    return note;
                }
            }
        }
        return x < 0.0F ? 0 : NOTES - 1;
    }
}
