// [RQ-MLT-004, RQ-MLT-005, RQ-MLT-006, RQ-MLT-008, RQ-MLT-010, RQ-MLT-014, RQ-MLT-019,
//  ADR-MLT-002 (DEC-MLT-013, DEC-MLT-015)]
#include "MultiControls.hpp"

#include "DesignTokens.hpp"
#include "PanelPainter.hpp"
#include "XplorerLookAndFeel.hpp"

#include <algorithm>

namespace xplorer::app
{
    namespace
    {
        const model::MultiSetting& settingNamed(const std::string& name)
        {
            const auto& settings = model::XpanderMultiPatch::settings();
            const auto found = std::ranges::find(settings, name, &model::MultiSetting::name);
            jassert(found != settings.end());
            return *found;
        }

        void addNumbered(juce::StringArray& texts, const juce::String& name, int count)
        {
            for (int i = 1; i <= count; ++i)
            {
                texts.add(name + " " + juce::String(i));
            }
        }
    }

    // [RQ-MLT-014]
    void MultiControl::show(const model::XpanderMultiPatch& patch)
    {
        _isValid = patch.isValid(_setting);
        showValue(patch.value(_setting));
    }

    // [RQ-MLT-010]
    void MultiControl::report(int value)
    {
        if (onEdit)
        {
            onEdit(*this, value);
        }
    }

    // [RQ-MLT-004, RQ-MLT-008]
    MultiKnob::MultiKnob(std::string setting, juce::String label, ValueText text, SliderStyle style)
        : NumericEntryKnob(style, NoTextBox), MultiControl(std::move(setting), std::move(label)), _text(std::move(text))
    {
        const auto& range = settingNamed(this->setting());
        setRange(range.minValue, range.maxValue, 1);
        if (!_text)
        {
            _text = [](int value) { return juce::String(value); };
        }
        textFromValueFunction = [this](double value) { return _text(juce::roundToInt(value)); };
        onValueChange = [this] { report(juce::roundToInt(getValue())); };
    }

    // [RQ-MLT-010]
    void MultiKnob::showValue(int value)
    {
        setValue(value, juce::dontSendNotification);
    }

    // [RQ-MLT-004]
    juce::String MultiKnob::validText() const
    {
        return _text(juce::roundToInt(getValue()));
    }

    // Lit from the bottom to the handle, as the ring of a knob is from its start.
    // [RQ-MLT-004, RQ-MLT-019, RQ-DSN-031]
    void MultiFader::paint(juce::Graphics& g)
    {
        constexpr int MARK_COUNT = 5;
        const auto* look = dynamic_cast<XplorerLookAndFeel*>(&getLookAndFeel());
        auto accent = look != nullptr ? look->ledColour() : tokens::semantic::indicatorSynthIn;
        if (isMouseOverOrDragging())
        {
            accent = accent.brighter(tokens::component::knobRingHoverBrighten);
        }
        const auto centre = static_cast<float>(getWidth()) / 2.0F;
        const auto top = static_cast<float>(getPositionOfValue(getMaximum()));
        const auto bottom = static_cast<float>(getPositionOfValue(getMinimum()));
        const auto handle = static_cast<float>(getPositionOfValue(getValue()));
        constexpr float HALF_HANDLE = static_cast<float>(tokens::component::faderHandleWidth) / 2.0F;
        constexpr auto MARK = static_cast<float>(tokens::component::faderMarkLength);

        g.setColour(tokens::semantic::controlTrack.withAlpha(tokens::component::knobTrackAlpha));
        for (int i = 0; i < MARK_COUNT; ++i)
        {
            const float y = top + (bottom - top) * static_cast<float>(i) / static_cast<float>(MARK_COUNT - 1);
            g.drawLine(centre - HALF_HANDLE, y, centre - HALF_HANDLE + MARK, y, tokens::semantic::strokeBorder);
            g.drawLine(centre + HALF_HANDLE - MARK, y, centre + HALF_HANDLE, y, tokens::semantic::strokeBorder);
        }
        g.drawLine(centre, top, centre, bottom, tokens::semantic::strokeKnobRing);
        g.setColour(accent);
        g.drawLine(centre, handle, centre, bottom, tokens::semantic::strokeKnobRing);

        const auto shape = juce::Rectangle<float>(static_cast<float>(tokens::component::faderHandleWidth),
                                                  static_cast<float>(tokens::component::faderHandleHeight))
                               .withCentre({centre, handle})
                               .reduced(tokens::semantic::strokeDiagram / 2.0F);
        g.setColour(tokens::semantic::surfaceRecessed);
        g.fillRoundedRectangle(shape, tokens::semantic::radiusControl);
        g.setColour(accent);
        g.drawRoundedRectangle(shape, tokens::semantic::radiusControl, tokens::semantic::strokeDiagram);
    }

    // The identifier of a row is its value and 1: 0 means no row in JUCE.
    // [RQ-MLT-004, RQ-MLT-006, RQ-MLT-008]
    MultiComboBox::MultiComboBox(std::string setting, juce::String label, const juce::StringArray& rows,
                                 std::function<std::optional<BlockId>(int)> blockOf)
        : MultiControl(std::move(setting), std::move(label)), _blockOf(std::move(blockOf))
    {
        addItemList(rows, 1);
        onChange = [this]
        {
            if (const int id = getSelectedId(); id > 0)
            {
                report(id - 1);
            }
        };
    }

    // [RQ-MLT-010, RQ-MLT-014]
    void MultiComboBox::showValue(int value)
    {
        _value = value;
        if (isValid())
        {
            setSelectedId(value + 1, juce::dontSendNotification);
        }
        else
        {
            setText(UNKNOWN_VALUE, juce::dontSendNotification);
        }
        setBlockId(_blockOf && isValid() ? _blockOf(value) : std::nullopt);
    }

    // [RQ-MLT-005]
    void MultiComboBox::setRow(int value, const juce::String& text)
    {
        changeItemText(value + 1, text);
        if (value == _value && isValid())
        {
            setText(text, juce::dontSendNotification); // JUCE does not refresh what it shows
        }
    }

    // [RQ-MLT-004]
    const juce::StringArray& panTexts()
    {
        static const juce::StringArray texts{"LEFT", "LF2", "LF1", "MID", "RT1", "RT2", "RIGHT", "DIR"};
        return texts;
    }

    // [RQ-MLT-004]
    const juce::StringArray& sourceTexts()
    {
        static const juce::StringArray texts = []
        {
            constexpr int CV_COUNT = 6;
            constexpr int CHANNEL_COUNT = 16;
            juce::StringArray made;
            addNumbered(made, "ZONE", model::XpanderMultiPatch::ZONE_COUNT);
            addNumbered(made, "CV", CV_COUNT);
            addNumbered(made, "MIDI", CHANNEL_COUNT);
            return made;
        }();
        return texts;
    }

    // [RQ-MLT-008]
    const juce::StringArray& vibratoWaveTexts()
    {
        static const juce::StringArray texts{"TRIANGLE", "UP SAW", "DOWN SAW", "SQUARE", "RANDOM", "NOISE"};
        return texts;
    }

    // [RQ-MLT-008]
    const juce::StringArray& vibratoSourceTexts()
    {
        static const juce::StringArray texts{"OFF", "LEV2", "PED2"};
        return texts;
    }

    // [RQ-MLT-008]
    const juce::StringArray& offOnTexts()
    {
        static const juce::StringArray texts{"OFF", "ON"};
        return texts;
    }

    // [RQ-MLT-004]
    juce::String transposeText(int semitones)
    {
        return (semitones > 0 ? "+" : "") + juce::String(semitones);
    }

    // [RQ-MLT-019]
    void paintCaption(juce::Graphics& g, juce::Point<int> baselineCentre, const juce::String& text, float size,
                      juce::Colour colour)
    {
        g.setColour(colour);
        g.setFont(panelFont(size, false));
        g.drawSingleLineText(text, baselineCentre.x, baselineCentre.y, juce::Justification::horizontallyCentred);
    }

    // [RQ-MLT-004, RQ-MLT-019, RQ-GUI-044]
    void paintTitleBlock(juce::Graphics& g, juce::Rectangle<int> place, const juce::String& title, juce::Colour block)
    {
        constexpr int BASELINE_BELOW_TOP = 18; // as the blocks of this height in the SINGLE tab
        // Half the frame is outside its path: kept within the component.
        const auto area = place.toFloat().reduced(tokens::semantic::strokeDiagram / 2.0F);
        paintBlockFrame(g, area.getX(), area.getY(), area.getWidth(), area.getHeight(), &block);
        g.setColour(tokens::semantic::diagramTitle);
        g.setFont(panelFont(tokens::semantic::textLabel, true));
        g.drawSingleLineText(title, place.getCentreX(), place.getY() + BASELINE_BELOW_TOP,
                             juce::Justification::horizontallyCentred);
    }

    // [RQ-MLT-004, RQ-DSN-095, DEC-MLT-015]
    juce::Colour liveBlockColour(const juce::Component& component, BlockId block)
    {
        const auto* look = dynamic_cast<XplorerLookAndFeel*>(&component.getLookAndFeel());
        return blockColourOf(look != nullptr ? look->blockPalette() : defaultBlockPalette(), block);
    }
}
