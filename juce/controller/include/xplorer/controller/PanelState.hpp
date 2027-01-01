#pragma once

// What is selected on the panel of the Xpander, which does not tell it: deduced
// from each mode button sent or received. MULTI enters the mode, leaves a voice
// or leaves a comparison, but starts a comparison when there is nothing to leave.
// [RQ-MLT-001, RQ-MLT-012, ADR-MLT-001 (DEC-MLT-007), FACT-OWM-087, FACT-MSR-044]

#include <vector>

namespace xplorer::controller
{
    class PanelState
    {
    public:
        enum class Mode
        {
            Unknown, ///< until the first button
            Single,
            Multi,
        };

        // Bits of the message of the mode buttons. [FACT-MID-078]
        static constexpr int SINGLE_BUTTON = 0x01;
        static constexpr int MULTI_BUTTON = 0x02;
        static constexpr int VOICE_BUTTONS = 0xFC;

        /// @param isEdited whether the multi patch holds edits not stored: only
        /// such a patch can be compared
        void press(int buttons, bool isEdited);
        /// A patch selected is not compared any more.
        void patchLoaded() { _isComparing = false; }

        [[nodiscard]] Mode mode() const { return _mode; }
        [[nodiscard]] bool isVoiceSelected() const { return _voiceButtons != 0; }
        /// From 1. Several buttons pressed together select several voices.
        [[nodiscard]] bool isVoiceSelected(int voice) const { return (_voiceButtons >> (voice + 1) & 1) != 0; }
        /// The buttons that lead to the multi patch itself, with no voice
        /// selected and no comparison; none when it is there already.
        [[nodiscard]] std::vector<int> buttonsToMultiPatch() const;

    private:
        Mode _mode = Mode::Unknown;
        int _voiceButtons = 0;
        bool _isComparing = false;
    };
}
