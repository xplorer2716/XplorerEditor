#pragma once

// The controls of the MULTI tab: each one shows a setting of the multi patch and
// tells its edits. They are not those of the SINGLE tab, tied to the parameters
// of the single patch. [RQ-MLT-004, RQ-MLT-006, RQ-MLT-008, RQ-MLT-010, RQ-MLT-014,
// ADR-MLT-002 (DEC-MLT-013)]

#include "ModMatrixComboBox.hpp"
#include "NumericEntryKnob.hpp"
#include "xplorer/model/XpanderMultiPatch.hpp"

#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace xplorer::app
{
    /// Value text of a setting.
    using ValueText = std::function<juce::String(int)>;

    class MultiControl
    {
    public:
        /// @param setting its name in the multi patch
        /// @param label what the display calls it
        MultiControl(std::string setting, juce::String label) : _setting(std::move(setting)), _label(std::move(label)) {}
        virtual ~MultiControl() = default;
        MultiControl(const MultiControl&) = delete;
        MultiControl& operator=(const MultiControl&) = delete;

        [[nodiscard]] const std::string& setting() const { return _setting; }
        [[nodiscard]] const juce::String& label() const { return _label; }
        [[nodiscard]] virtual juce::Component& component() = 0;
        /// Does not report it as an edit.
        void show(const model::XpanderMultiPatch& patch);
        /// The value as shown, or UNKNOWN_VALUE.
        [[nodiscard]] juce::String text() const { return _isValid ? validText() : juce::String(UNKNOWN_VALUE); }
        [[nodiscard]] bool isValid() const { return _isValid; }

        /// For a value of the dump that no control gives. [RQ-MLT-014]
        static constexpr auto UNKNOWN_VALUE = "?";

        std::function<void(MultiControl&, int)> onEdit;

    protected:
        virtual void showValue(int value) = 0;
        [[nodiscard]] virtual juce::String validText() const = 0;
        void report(int value);

    private:
        const std::string _setting;
        const juce::String _label;
        bool _isValid = true;
    };

    /// Ring knob. Its range is that of the setting. [RQ-MLT-004, RQ-MLT-008]
    class MultiKnob : public NumericEntryKnob, public MultiControl
    {
    public:
        MultiKnob(std::string setting, juce::String label, ValueText text = {}, SliderStyle style = RotaryHorizontalVerticalDrag);
        juce::Component& component() override { return *this; }

    protected:
        void showValue(int value) override;
        [[nodiscard]] juce::String validText() const override;

    private:
        ValueText _text;
    };

    /// Vertical volume fader. [RQ-MLT-004]
    class MultiFader final : public MultiKnob
    {
    public:
        MultiFader(std::string setting, juce::String label) : MultiKnob(std::move(setting), std::move(label), {}, LinearVertical) {}
        void paint(juce::Graphics& g) override;
    };

    /// List whose rows are the values from 0. [RQ-MLT-004, RQ-MLT-006, RQ-MLT-008]
    class MultiComboBox final : public ModMatrixComboBox, public MultiControl
    {
    public:
        /// @param blockOf the colour of a value; none when empty
        MultiComboBox(std::string setting, juce::String label, const juce::StringArray& rows,
                      std::function<std::optional<BlockId>(int)> blockOf = {});
        juce::Component& component() override { return *this; }
        /// Changes the text of a value, shown or not. [RQ-MLT-005]
        void setRow(int value, const juce::String& text);

    protected:
        void showValue(int value) override;
        [[nodiscard]] juce::String validText() const override { return getText(); }

    private:
        std::function<std::optional<BlockId>(int)> _blockOf;
        int _value = 0;
    };

    // The texts of the values, in the order of the dump. [FACT-MSR-040, FACT-MSR-053]
    [[nodiscard]] const juce::StringArray& panTexts();
    [[nodiscard]] const juce::StringArray& sourceTexts();
    [[nodiscard]] const juce::StringArray& vibratoWaveTexts();
    [[nodiscard]] const juce::StringArray& vibratoSourceTexts();
    [[nodiscard]] const juce::StringArray& offOnTexts();
    /// Sign of a transposition, but for 0.
    [[nodiscard]] juce::String transposeText(int semitones);

    /// Caption centred on a point of its baseline. [RQ-MLT-019]
    void paintCaption(juce::Graphics& g, juce::Point<int> baselineCentre, const juce::String& text, float size,
                      juce::Colour colour);
    /// Tinted block with its title, as those of the SINGLE tab. [RQ-MLT-004, RQ-GUI-044]
    void paintTitleBlock(juce::Graphics& g, juce::Rectangle<int> place, const juce::String& title, juce::Colour block);
    /// From the live palette of the look. [RQ-DSN-095, DEC-MLT-015]
    [[nodiscard]] juce::Colour liveBlockColour(const juce::Component& component, BlockId block);
}
