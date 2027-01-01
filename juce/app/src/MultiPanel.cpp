// [RQ-MLT-004, RQ-MLT-005, RQ-MLT-006, RQ-MLT-007, RQ-MLT-008, RQ-MLT-010, RQ-MLT-016, RQ-MLT-019,
//  ADR-MLT-002 (DEC-MLT-013, DEC-MLT-014, DEC-MLT-015)]
#include "MultiPanel.hpp"

#include "DesignTokens.hpp"
#include "PanelPainter.hpp"
#include "SectionLayout.hpp"
#include "xplorer/app/ControlTable.hpp"

namespace xplorer::app
{
    // Opaque: what it covers is not painted. [DEC-MLT-013]
    MultiPanel::MultiPanel(controller::MultiPatchEditor& editor, const controller::SinglePatchNames& names)
        : _editor(editor), _names(names),
          _layout(multiLayout(model::XpanderMultiPatch::VOICE_COUNT, model::XpanderMultiPatch::ZONE_COUNT))
    {
        setOpaque(true);
        setBounds(0, 0, LOGICAL_CANVAS_WIDTH, LOGICAL_CANVAS_HEIGHT);
        createVibrato();
        createVoices();
        createZones();
        for (int number = 0; number < model::constants::SINGLE_TONES_MAX_COUNT; ++number)
        {
            refreshName(number);
        }
        refresh();
    }

    // [RQ-MLT-010]
    void MultiPanel::add(MultiControl& control)
    {
        control.onEdit = [this](MultiControl& edited, int value) { edit(edited, value); };
        _controls.push_back(&control);
    }

    // [RQ-MLT-008]
    void MultiPanel::createVibrato()
    {
        const auto& place = _layout.vibrato;
        const auto knob = [this](const char* setting, const char* label, const FieldPlace& at, const char* caption)
        { _vibrato.push_back({std::make_unique<MultiKnob>(setting, label), at, caption}); };
        const auto combo = [this](const char* setting, const char* label, const juce::StringArray& rows,
                                  const FieldPlace& at, const char* caption)
        { _vibrato.push_back({std::make_unique<MultiComboBox>(setting, label, rows), at, caption}); };
        knob("MULTI_VIB_SPEED", "VIB SPEED", place.speed, "SPEED");
        combo("MULTI_VIB_SPEED_SOURCE", "VIB SPEED BY", vibratoSourceTexts(), place.speedSource, "SPEED BY");
        knob("MULTI_VIB_SPEED_AMOUNT", "VIB SPEED AMOUNT", place.speedAmount, "AMOUNT");
        combo("MULTI_VIB_WAVE", "VIB WAVE", vibratoWaveTexts(), place.wave, "WAVE");
        combo("MULTI_VIB_LAG", "VIB LAG", offOnTexts(), place.lag, "LAG");
        knob("MULTI_VIB_AMP", "VIB AMPLITUDE", place.amplitude, "AMPLITUDE");
        combo("MULTI_VIB_AMP_SOURCE", "VIB AMPL. BY", vibratoSourceTexts(), place.amplitudeSource, "AMPL. BY");
        knob("MULTI_VIB_AMP_AMOUNT", "VIB AMPL. AMOUNT", place.amplitudeAmount, "AMOUNT");
        for (auto& each : _vibrato)
        {
            auto& component = each.control->component();
            addAndMakeVisible(component);
            component.setBounds(each.place.control);
            add(*each.control);
        }
    }

    // [RQ-MLT-004, RQ-MLT-016]
    void MultiPanel::createVoices()
    {
        int voice = 1;
        for (const auto& place : _layout.voices)
        {
            auto& column = *_voices.emplace_back(std::make_unique<VoiceColumn>(voice++, place));
            addAndMakeVisible(column);
            for (auto* control : column.controls())
            {
                add(*control);
            }
        }
    }

    // A limit dragged on the keyboard is an edit of its field. [RQ-MLT-006, RQ-MLT-007]
    void MultiPanel::createZones()
    {
        int zone = 1;
        for (const auto& place : _layout.zones)
        {
            auto& block = *_zones.emplace_back(std::make_unique<ZoneBlock>(zone++, place));
            addAndMakeVisible(block);
            for (auto* control : block.controls())
            {
                add(*control);
            }
        }
        addAndMakeVisible(_keyboard);
        _keyboard.onDragged = [this](int dragged, ZoneKeyboard::End end, int note)
        {
            auto& block = *_zones[static_cast<std::size_t>(dragged - 1)];
            edit(end == ZoneKeyboard::End::Low ? block.low() : block.high(), note);
        };
    }

    // Refused while the patch is being read: the control then goes back to the
    // value of the patch. One edit can change two limits of a zone.
    // [RQ-MLT-003, RQ-MLT-006, RQ-MLT-010]
    void MultiPanel::edit(MultiControl& control, int value)
    {
        const bool isAccepted = _editor.setValue(control.setting(), value);
        refresh();
        if (isAccepted && onEdited)
        {
            onEdited(control.label(), control.text());
        }
    }

    // [RQ-MLT-003, RQ-MLT-011]
    void MultiPanel::refresh()
    {
        for (auto* control : _controls)
        {
            control->show(_editor.patch());
        }
        for (const auto& column : _voices)
        {
            column->refresh();
        }
        const auto& patch = _editor.patch();
        for (int zone = 1; zone <= static_cast<int>(_zones.size()); ++zone)
        {
            _keyboard.show(zone, patch.value(model::zoneSetting(zone, "LOW")), patch.value(model::zoneSetting(zone, "HIGH")));
        }
        repaint(getLocalBounds().withHeight(_layout.vibratoHeader.y)); // a caption tells an unknown value
    }

    // [RQ-MLT-005]
    void MultiPanel::refreshName(int number)
    {
        const juce::String name(_names.name(number).value_or(std::string()));
        for (const auto& column : _voices)
        {
            column->setPatchName(number, name);
        }
    }

    // [RQ-MLT-008, RQ-MLT-014, RQ-GUI-071]
    void MultiPanel::paintVibrato(juce::Graphics& g) const
    {
        const auto& place = _layout.vibrato;
        const juce::PathStrokeType stroke{tokens::semantic::strokeDiagram, juce::PathStrokeType::curved,
                                          juce::PathStrokeType::rounded};
        const auto line = [&g, &stroke](float x1, float y1, float x2, float y2)
        {
            juce::Path segment;
            segment.startNewSubPath(x1, y1);
            segment.lineTo(x2, y2);
            g.setColour(tokens::semantic::diagramFrame);
            g.strokePath(segment, stroke);
        };
        constexpr int OUTPUT_LENGTH = 22;
        const auto middle = static_cast<float>(place.speedTitle.getCentreY());
        const auto output = static_cast<float>(place.amplitudeTitle.getRight());
        line(static_cast<float>(place.speedTitle.getRight()), middle, static_cast<float>(place.amplitudeTitle.getX()), middle);
        line(output, middle, output + OUTPUT_LENGTH, middle);
        for (const auto& each : _vibrato)
        {
            const auto& control = each.place.control;
            const auto x = static_cast<float>(each.place.caption.x);
            const auto end = dynamic_cast<const MultiKnob*>(each.control.get()) != nullptr
                                 ? layout::knobTickEndReferenceY(control.getY())
                                 : layout::comboTickEndReferenceY(control.getY());
            line(x, static_cast<float>(place.speedTitle.getBottom()), x, end - static_cast<float>(layout::CANVAS_TOP_CROP));
        }

        const auto hue = liveBlockColour(*this, VIBRATO_BLOCK);
        paintTitleBlock(g, place.speedTitle, "VIBRATO LFO", hue);
        paintTitleBlock(g, place.amplitudeTitle, "AMPLITUDE", hue);
        constexpr int LABEL_GAP = 6;
        constexpr int ABOVE = 2;
        constexpr int BELOW = 10;
        const int labelX = place.amplitudeTitle.getRight() + OUTPUT_LENGTH + LABEL_GAP;
        g.setColour(tokens::semantic::diagramTitle);
        g.setFont(panelFont(tokens::semantic::textSmall, true));
        g.drawSingleLineText("TO ALL", labelX, place.speedTitle.getCentreY() - ABOVE);
        g.drawSingleLineText("VOICES", labelX, place.speedTitle.getCentreY() + BELOW);
        for (const auto& each : _vibrato)
        {
            const auto caption = each.control->isValid() ? each.caption : each.caption + " " + MultiControl::UNKNOWN_VALUE;
            paintCaption(g, each.place.caption, caption, tokens::semantic::textCaption, tokens::semantic::diagramCaption);
        }
    }

    // [RQ-MLT-004, RQ-MLT-006, RQ-MLT-008, RQ-MLT-019]
    void MultiPanel::paint(juce::Graphics& g)
    {
        paintPanelPlate(g);
        paintVibrato(g);
        paintSectionHeader(g, _layout.vibratoHeader, "VIBRATO", liveBlockColour(*this, VIBRATO_BLOCK),
                           _layout.vibratoHeaderWidth);
        paintSectionHeader(g, _layout.voicesHeader, "VOICES", liveBlockColour(*this, VOICES_BLOCK), _layout.headerWidth);
        paintSectionHeader(g, _layout.zonesHeader, "ZONES", liveBlockColour(*this, ZONES_BLOCK), _layout.headerWidth);
    }
}
