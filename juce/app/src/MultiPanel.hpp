#pragma once

// The MULTI tab: the vibrato, the mixer of the voices, then the zones. Covers the canvas
// under the display, the lamps and the buttons, which both tabs share.
// [RQ-MLT-004, RQ-MLT-005, RQ-MLT-006, RQ-MLT-007, RQ-MLT-008, RQ-MLT-010, RQ-MLT-016,
//  ADR-MLT-002 (DEC-MLT-013, DEC-MLT-014, DEC-MLT-015)]

#include "MultiControls.hpp"
#include "MultiLayout.hpp"
#include "VoiceColumn.hpp"
#include "ZoneBlock.hpp"
#include "ZoneKeyboard.hpp"
#include "xplorer/controller/MultiPatchEditor.hpp"
#include "xplorer/controller/SinglePatchNames.hpp"

#include <functional>
#include <memory>
#include <vector>

namespace xplorer::app
{
    class MultiPanel final : public juce::Component
    {
    public:
        MultiPanel(controller::MultiPatchEditor& editor, const controller::SinglePatchNames& names);

        /// Shows the values of the multi patch. [RQ-MLT-003, RQ-MLT-011]
        void refresh();
        /// The name of a single patch was read, or changed. [RQ-MLT-005]
        void refreshName(int number);

        /// An edit of the user was accepted: what the display tells of it.
        std::function<void(const juce::String& label, const juce::String& value)> onEdited;

        void paint(juce::Graphics& g) override;

    private:
        struct VibratoControl
        {
            std::unique_ptr<MultiControl> control;
            FieldPlace place;
            juce::String caption;
        };

        void createVibrato();
        void createVoices();
        void createZones();
        void add(MultiControl& control);
        void edit(MultiControl& control, int value);
        void paintVibrato(juce::Graphics& g) const;

        controller::MultiPatchEditor& _editor;
        const controller::SinglePatchNames& _names;
        const MultiLayout _layout;
        std::vector<VibratoControl> _vibrato;
        std::vector<std::unique_ptr<VoiceColumn>> _voices;
        std::vector<std::unique_ptr<ZoneBlock>> _zones;
        ZoneKeyboard _keyboard{_layout};
        std::vector<MultiControl*> _controls; ///< all of them
    };
}
