// [RQ-MLT-004, RQ-MLT-005, RQ-MLT-016, RQ-MLT-019, ADR-MLT-002 (DEC-MLT-013, DEC-MLT-014, DEC-MLT-015)]
#include "VoiceColumn.hpp"

#include "DesignTokens.hpp"

namespace xplorer::app
{
    namespace
    {
        juce::String numberText(int number) { return juce::String(number).paddedLeft('0', 2); }

        juce::StringArray numbers()
        {
            juce::StringArray rows;
            for (int i = 0; i < model::constants::SINGLE_TONES_MAX_COUNT; ++i)
            {
                rows.add(numberText(i));
            }
            return rows;
        }

        // The colour of its zone, grey for CV and MIDI. [RQ-MLT-004]
        std::optional<BlockId> blockOfSource(int source)
        {
            return source < model::XpanderMultiPatch::ZONE_COUNT ? blockOfZone(source + 1) : OTHER_SOURCE_BLOCK;
        }

        juce::String labelOf(int voice, const char* setting) { return "VOICE" + juce::String(voice) + " " + setting; }
    }

    // [RQ-MLT-004]
    VoiceColumn::VoiceColumn(int voice, const VoicePlace& place)
        : juce::Component("VOICE " + juce::String(voice)),
          _voice(voice), _place(place),
          _patch(model::voiceSetting(voice, "PATCH"), labelOf(voice, "PATCH"), numbers()),
          _source(model::voiceSetting(voice, "SOURCE"), labelOf(voice, "SOURCE"), sourceTexts(), blockOfSource),
          _transpose(model::voiceSetting(voice, "TRANSPOSE"), labelOf(voice, "TRANSPOSE"), transposeText),
          _pan(model::voiceSetting(voice, "PAN"), labelOf(voice, "PAN"), [](int value) { return panTexts()[value]; }),
          _volume(model::voiceSetting(voice, "VOLUME"), labelOf(voice, "VOLUME"))
    {
        for (int i = 0; i < model::constants::SINGLE_TONES_MAX_COUNT; ++i)
        {
            _names.add({});
        }
        for (auto* control : controls())
        {
            addAndMakeVisible(control->component());
        }
        _name.setJustificationType(juce::Justification::centred);
        if (!_place.isWide)
        {
            addAndMakeVisible(_name);
        }
        setBounds(_place.column);
    }

    // [RQ-MLT-004, RQ-MLT-005]
    void VoiceColumn::refresh()
    {
        const auto number = _patch.getSelectedId() - 1;
        const auto name = number >= 0 ? _names[number] : juce::String();
        _name.setText(name, juce::dontSendNotification);
        _name.setTooltip(name.isEmpty() ? name : numberText(number) + " " + name);
        repaint();
    }

    // In a narrow column, the number and the name do not fit on one line: the name
    // is above. [RQ-MLT-005]
    void VoiceColumn::setPatchName(int number, const juce::String& name)
    {
        _names.set(number, name);
        if (_place.isWide)
        {
            _patch.setRow(number, name.isEmpty() ? numberText(number) : numberText(number) + " " + name);
        }
        refresh();
    }

    // [RQ-MLT-004, RQ-MLT-014, RQ-MLT-019]
    void VoiceColumn::paint(juce::Graphics& g)
    {
        const auto hue = liveBlockColour(*this, blockOfVoice(_voice));
        g.setColour(hue);
        g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(tokens::semantic::strokeBorder / 2.0F),
                               tokens::semantic::radiusControl, tokens::semantic::strokeBorder);
        paintTitleBlock(g, _place.title, "VOICE " + juce::String(_voice), hue);
        const auto paintTexts = [&g](const KnobPlace& place, const MultiControl& control, const char* caption)
        {
            paintCaption(g, place.value, control.text(), tokens::semantic::textSmall, tokens::semantic::textPrimary);
            paintCaption(g, place.caption, caption, tokens::semantic::textDense, tokens::semantic::diagramCaption);
        };
        paintTexts(_place.transpose, _transpose, _place.isWide ? "TRANSPOSE" : "TRANSP.");
        paintTexts(_place.pan, _pan, "PAN");
        paintTexts(_place.volume, _volume, "VOLUME");
    }

    // [RQ-MLT-016]
    void VoiceColumn::resized()
    {
        _patch.setBounds(_place.patch);
        _source.setBounds(_place.source);
        _transpose.setBounds(_place.transpose.control);
        _pan.setBounds(_place.pan.control);
        _volume.setBounds(_place.volume.control);
        _name.setBounds(_place.name);
        _name.setFont(getLookAndFeel().getComboBoxFont(_patch));
        _name.setMinimumHorizontalScale(1.0F);
        _name.setBorderSize({});
    }
}
