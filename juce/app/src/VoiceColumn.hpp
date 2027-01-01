#pragma once

// One voice of the mixer of the MULTI tab. [RQ-MLT-004, RQ-MLT-005, RQ-MLT-016, ADR-MLT-002 (DEC-MLT-013)]

#include "MultiControls.hpp"
#include "MultiLayout.hpp"

#include <array>
#include <functional>

namespace xplorer::app
{
    class VoiceColumn final : public juce::Component
    {
    public:
        /// @param voice from 1
        VoiceColumn(int voice, const VoicePlace& place);

        [[nodiscard]] std::array<MultiControl*, 5> controls() { return {&_patch, &_source, &_transpose, &_pan, &_volume}; }
        /// After a change of the controls: the texts beside them.
        void refresh();
        /// The name of a single patch is known, or changed. [RQ-MLT-005]
        void setPatchName(int number, const juce::String& name);

        void paint(juce::Graphics& g) override;
        void resized() override;

    private:
        const int _voice;
        const VoicePlace _place;
        juce::StringArray _names; ///< by number; empty while it is not known
        MultiComboBox _patch;
        MultiComboBox _source;
        MultiKnob _transpose;
        MultiKnob _pan;
        MultiFader _volume;
        juce::Label _name; ///< of the patch shown, in a narrow column
    };
}
