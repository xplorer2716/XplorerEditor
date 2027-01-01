// [RQ-MLT-001, RQ-MLT-012, ADR-MLT-001 (DEC-MLT-007)]
#include "xplorer/controller/PanelState.hpp"

namespace xplorer::controller
{
    // [RQ-MLT-001, RQ-MLT-011]
    void PanelState::press(int buttons, bool isEdited)
    {
        if ((buttons & SINGLE_BUTTON) != 0)
        {
            _mode = Mode::Single;
            _voiceButtons = 0;
            _isComparing = false;
        }
        else if ((buttons & MULTI_BUTTON) != 0)
        {
            const bool hasNothingToLeave = _mode == Mode::Multi && !isVoiceSelected();
            _isComparing = hasNothingToLeave && !_isComparing && isEdited;
            _mode = Mode::Multi;
            _voiceButtons = 0;
        }
        else if ((buttons & VOICE_BUTTONS) != 0 && _mode == Mode::Multi)
        {
            _voiceButtons = buttons & VOICE_BUTTONS;
            _isComparing = false;
        }
    }

    // SINGLE first when the mode is unknown: MULTI alone, sent in multi mode,
    // would compare the patch. Right from every mode. [FACT-MSR-085]
    std::vector<int> PanelState::buttonsToMultiPatch() const
    {
        switch (_mode)
        {
            case Mode::Unknown: return {SINGLE_BUTTON, MULTI_BUTTON};
            case Mode::Single: return {MULTI_BUTTON};
            case Mode::Multi: break;
        }
        return isVoiceSelected() || _isComparing ? std::vector{MULTI_BUTTON} : std::vector<int>{};
    }
}
