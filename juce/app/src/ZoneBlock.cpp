// [RQ-MLT-006, RQ-MLT-014, RQ-MLT-016, RQ-MLT-019, ADR-MLT-002 (DEC-MLT-013, DEC-MLT-014, DEC-MLT-015)]
#include "ZoneBlock.hpp"

#include "DesignTokens.hpp"
#include "XplorerLookAndFeel.hpp"

#include <juce_audio_basics/juce_audio_basics.h>

namespace xplorer::app
{
    namespace
    {
        // In the order of the dump. [FACT-MSR-040, FACT-MSR-053]
        const juce::StringArray& inputTexts()
        {
            static const juce::StringArray texts = []
            {
                constexpr int CHANNEL_COUNT = 16;
                juce::StringArray made;
                for (int channel = 1; channel <= CHANNEL_COUNT; ++channel)
                {
                    made.add(juce::String(channel));
                }
                made.add("OMNI");
                return made;
            }();
            return texts;
        }

        const juce::StringArray& modeTexts()
        {
            static const juce::StringArray texts{"ROTATE", "REASSIGN", "RESET", "UNI-LOW", "UNI-HIGH", "UNI-LAST"};
            return texts;
        }

        juce::String labelOf(int zone, const char* setting) { return "ZONE" + juce::String(zone) + " " + setting; }
    }

    // [RQ-MLT-006]
    juce::String noteName(int note)
    {
        constexpr int OCTAVE_OF_NOTE_60 = 3;
        return juce::MidiMessage::getMidiNoteName(note, true, true, OCTAVE_OF_NOTE_60);
    }

    // [RQ-MLT-006]
    NoteField::NoteField(std::string setting, juce::String label)
        : MultiKnob(std::move(setting), std::move(label),
                    [](int note) { return juce::String(note) + "  " + noteName(note); })
    {
    }

    // As a combo box, but for its arrow. [RQ-MLT-006, RQ-MLT-019, RQ-DSN-031]
    void NoteField::paint(juce::Graphics& g)
    {
        const auto area = getLocalBounds().toFloat();
        const auto fill = tokens::semantic::surfaceRecessed;
        g.setColour(isMouseOverOrDragging() ? fill.brighter(tokens::semantic::hoverBrighten) : fill);
        g.fillRoundedRectangle(area, tokens::semantic::radiusControl);
        g.setColour(findColour(juce::ComboBox::outlineColourId));
        g.drawRoundedRectangle(area.reduced(tokens::semantic::strokeBorder / 2.0F), tokens::semantic::radiusControl,
                               tokens::semantic::strokeBorder);
        if (const auto* look = dynamic_cast<XplorerLookAndFeel*>(&getLookAndFeel()); look != nullptr)
        {
            g.setFont(look->comboFont());
        }
        g.setColour(tokens::semantic::textPrimary);
        g.drawText(text(), getLocalBounds(), juce::Justification::centred, false);
    }

    // [RQ-MLT-006]
    ZoneBlock::ZoneBlock(int zone, const ZonePlace& place)
        : juce::Component("ZONE " + juce::String(zone)),
          _zone(zone), _place(place),
          _input(model::zoneSetting(zone, "INPUT"), labelOf(zone, "INPUT"), inputTexts()),
          _mode(model::zoneSetting(zone, "MODE"), labelOf(zone, "MODE"), modeTexts()),
          _low(model::zoneSetting(zone, "LOW"), labelOf(zone, "LOW")),
          _high(model::zoneSetting(zone, "HIGH"), labelOf(zone, "HIGH"))
    {
        for (auto* control : controls())
        {
            addAndMakeVisible(control->component());
        }
        setBounds(_place.block);
        _input.setBounds(_place.input.control);
        _mode.setBounds(_place.mode.control);
        _low.setBounds(_place.low.control);
        _high.setBounds(_place.high.control);
    }

    // [RQ-MLT-006, RQ-MLT-019]
    void ZoneBlock::paint(juce::Graphics& g)
    {
        const auto hue = liveBlockColour(*this, blockOfZone(_zone));
        g.setColour(hue);
        g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(tokens::semantic::strokeBorder / 2.0F),
                               tokens::semantic::radiusControl, tokens::semantic::strokeBorder);
        paintTitleBlock(g, _place.title, "ZONE " + juce::String(_zone), hue);
        for (const auto& [place, caption] : {std::pair{_place.input, "INPUT"}, std::pair{_place.mode, "MODE"},
                                             std::pair{_place.low, "LOW"}, std::pair{_place.high, "HIGH"}})
        {
            paintCaption(g, place.caption, caption, tokens::semantic::textDense, tokens::semantic::diagramCaption);
        }
    }
}
