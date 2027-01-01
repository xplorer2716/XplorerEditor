#pragma once

// Where the controls of the MULTI tab are, from the numbers of voices and zones
// only: no component, so that the case of 12 voices and 6 zones is tested
// without a Matrix-12. Same rules as tools/generate_multi_mockup.py.
// [RQ-MLT-004, RQ-MLT-006, RQ-MLT-007, RQ-MLT-008, RQ-MLT-016,
//  ADR-MLT-002 (DEC-MLT-014, DEC-MLT-015)]

#include "xplorer/app/BlockIdentity.hpp"

#include <juce_graphics/juce_graphics.h>

#include <array>
#include <cstddef>
#include <vector>

namespace xplorer::app
{
    /// A caption is centred on a point of its baseline.
    struct KnobPlace
    {
        juce::Rectangle<int> control;
        juce::Point<int> value;
        juce::Point<int> caption;
    };

    /// Within its column, whose place is in the canvas.
    struct VoicePlace
    {
        juce::Rectangle<int> column;
        juce::Rectangle<int> title;
        juce::Rectangle<int> name; ///< above its number in a narrow column, else empty [RQ-MLT-005]
        juce::Rectangle<int> patch;
        juce::Rectangle<int> source;
        KnobPlace transpose;
        KnobPlace pan;
        KnobPlace volume;
        bool isWide = true;
    };

    struct FieldPlace
    {
        juce::Rectangle<int> control;
        juce::Point<int> caption;
    };

    /// Within its block, but for the bar, in the canvas.
    struct ZonePlace
    {
        juce::Rectangle<int> block;
        juce::Rectangle<int> title;
        FieldPlace input;
        FieldPlace mode;
        FieldPlace low;
        FieldPlace high;
        juce::Rectangle<int> bar; ///< the 128 notes
        bool isWide = true;
    };

    /// In the canvas. The same for every synthesizer. [RQ-MLT-008]
    struct VibratoPlace
    {
        juce::Rectangle<int> speedTitle;
        juce::Rectangle<int> amplitudeTitle;
        FieldPlace speed;
        FieldPlace speedSource;
        FieldPlace speedAmount;
        FieldPlace wave;
        FieldPlace lag;
        FieldPlace amplitude;
        FieldPlace amplitudeSource;
        FieldPlace amplitudeAmount;
    };

    struct MultiLayout
    {
        VibratoPlace vibrato;
        std::vector<VoicePlace> voices;
        std::vector<ZonePlace> zones;
        juce::Rectangle<int> keyboard;
        /// Start of the baseline of the header of each section.
        juce::Point<int> vibratoHeader;
        juce::Point<int> voicesHeader;
        juce::Point<int> zonesHeader;
        int vibratoHeaderWidth = 0;
        int headerWidth = 0;
    };

    [[nodiscard]] MultiLayout multiLayout(int voiceCount, int zoneCount);

    /// Left and right edge of a key, for a keyboard of 128 notes of this width.
    /// [RQ-MLT-007]
    [[nodiscard]] juce::Range<float> keyEdges(int note, float keyboardWidth);
    [[nodiscard]] bool isWhiteKey(int note);
    /// The note whose column holds `x`, within 0 to 127. [RQ-MLT-007]
    [[nodiscard]] int noteAt(float x, float keyboardWidth);

    // The colours of the blocks, in the live palette: no other table.
    // [RQ-MLT-004, RQ-MLT-006, DEC-MLT-015]
    inline constexpr std::array ZONE_BLOCKS{BlockId::Vco, BlockId::Track, BlockId::Ramp,
                                            BlockId::Env, BlockId::Vcf,   BlockId::Matrix};
    inline constexpr BlockId VIBRATO_BLOCK = BlockId::Lfo;
    inline constexpr BlockId VOICES_BLOCK = BlockId::Vcf;
    inline constexpr BlockId ZONES_BLOCK = BlockId::Matrix;
    inline constexpr BlockId OTHER_SOURCE_BLOCK = BlockId::Lag; ///< CV and MIDI
    /// From 1, as everywhere a voice or a zone is numbered.
    [[nodiscard]] constexpr BlockId blockOfZone(int zone)
    {
        return ZONE_BLOCKS[static_cast<std::size_t>(zone - 1) % ZONE_BLOCKS.size()];
    }
    /// The voices go two by two, in the colours of the zones in order.
    [[nodiscard]] constexpr BlockId blockOfVoice(int voice) { return blockOfZone((voice + 1) / 2); }
}
