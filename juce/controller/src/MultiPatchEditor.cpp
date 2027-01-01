// [RQ-MLT-001, RQ-MLT-003, RQ-MLT-009, RQ-MLT-010, RQ-MLT-012, RQ-MLT-022,
//  ADR-MLT-001 (DEC-MLT-004, DEC-MLT-005, DEC-MLT-006, DEC-MLT-007, DEC-MLT-008)]
#include "xplorer/controller/MultiPatchEditor.hpp"

#include <algorithm>
#include <cstdint>

namespace xplorer::controller
{
    using common::midi::ChannelCommand;
    using common::midi::MidiMessage;
    using Mode = PanelState::Mode;

    namespace
    {
        // F0 10 02 0D <bits 0-6> <bit 7> F7. [FACT-MID-078]
        MidiMessage makeButtonMessage(int buttons)
        {
            constexpr int LOW_BITS = 0x7F;
            return MidiMessage::sysEx(std::vector<std::uint8_t>{
                0xF0, 0x10, 0x02, 0x0D, static_cast<std::uint8_t>(buttons & LOW_BITS),
                static_cast<std::uint8_t>(buttons >> 7), 0xF7});
        }

        // [FACT-MSR-063]
        MidiMessage makeRequestMessage(int number)
        {
            return MidiMessage::sysEx(std::vector<std::uint8_t>{
                0xF0, 0x10, 0x02, 0x00, 0x01, static_cast<std::uint8_t>(number), 0xF7});
        }

        // The button that a message of makeButtonMessage() carries.
        int buttonsOf(const MidiMessage& message)
        {
            constexpr std::size_t LOW_INDEX = 4;
            return message[LOW_INDEX] | message[LOW_INDEX + 1] << 7;
        }

        int wrapped(int number)
        {
            constexpr int COUNT = model::constants::MULTI_PATCHES_MAX_COUNT;
            return ((number % COUNT) + COUNT) % COUNT;
        }
    }

    // [RQ-MLT-001, RQ-MLT-003, RQ-MLT-020]
    void MultiPatchEditor::enterMulti()
    {
        const std::lock_guard lock(_mutex);
        Steps steps;
        if (_number.has_value())
        {
            if (_panel.mode() == Mode::Multi)
            {
                return; // there already: MULTI would compare the patch
            }
            addWayToMultiPatch(steps);
        }
        else
        {
            addSelection(steps, wrapped(_link.settings().defaultMultiPatchNumber));
        }
        send(std::move(steps));
    }

    // [RQ-MLT-001]
    void MultiPatchEditor::enterSingle()
    {
        const std::lock_guard lock(_mutex);
        if (_panel.mode() == Mode::Single)
        {
            return;
        }
        Steps steps;
        addButton(steps, PanelState::SINGLE_BUTTON);
        send(std::move(steps));
    }

    // [RQ-MLT-001]
    Mode MultiPatchEditor::mode() const
    {
        const std::lock_guard lock(_mutex);
        return _panel.mode();
    }

    // [RQ-MLT-003]
    void MultiPatchEditor::selectPatch(int number)
    {
        const std::lock_guard lock(_mutex);
        forgetChanges();
        Steps steps;
        addSelection(steps, wrapped(number));
        send(std::move(steps));
    }

    // [RQ-MLT-003]
    int MultiPatchEditor::currentNumber() const
    {
        const std::lock_guard lock(_mutex);
        return _number.value_or(wrapped(_link.settings().defaultMultiPatchNumber));
    }

    // [RQ-MLT-010]
    void MultiPatchEditor::setValue(const std::string& settingName, int value)
    {
        const std::lock_guard lock(_mutex);
        _patch.setValue(settingName, value);
        _isEdited = true;
    }

    // [RQ-MLT-013]
    bool MultiPatchEditor::isEdited() const
    {
        const std::lock_guard lock(_mutex);
        return _isEdited;
    }

    // The dump holds the edits that wait: they are not sent after it. Those
    // already in the queue leave before. [RQ-MLT-012, DEC-MLT-008]
    void MultiPatchEditor::store(int number)
    {
        const std::lock_guard lock(_mutex);
        const int place = wrapped(number);
        Steps steps;
        addWayToMultiPatch(steps);
        forgetChanges();
        steps.push_back({MidiMessage::sysEx(_patch.toByteArray(place)), _link.settings().multiVoiceDelay});
        addSelection(steps, place);
        send(std::move(steps));
    }

    // [RQ-MLT-009]
    void MultiPatchEditor::rename(std::string_view name)
    {
        _patch.setName(name);
        store(currentNumber());
    }

    // Only in multi mode: elsewhere, a page of this mode would receive nothing
    // good. The changes then wait for the way back. [RQ-MLT-010, RQ-MLT-017]
    void MultiPatchEditor::scanChanges()
    {
        const std::lock_guard lock(_mutex);
        if (_panel.mode() != Mode::Multi)
        {
            return;
        }
        for (const auto& entry : _patch.parameterMap())
        {
            if (!entry.parameter->changed())
            {
                continue;
            }
            entry.parameter->setChanged(false);
            Steps way;
            addWayToMultiPatch(way);
            send(std::move(way));
            if (const auto* voicePatch = dynamic_cast<const model::XpanderVoicePatchParameter*>(entry.parameter.get()))
            {
                sendVoicePatch(*voicePatch);
            }
            else
            {
                _link.enqueue(entry.parameter->clone());
            }
        }
    }

    // A change of mode takes longer than leaving a voice. [RQ-MLT-022, FACT-MSR-085, FACT-MSR-086]
    void MultiPatchEditor::addButton(Steps& steps, int button)
    {
        const auto before = _panel.mode();
        _panel.press(button, _isEdited);
        const auto& settings = _link.settings();
        steps.push_back({makeButtonMessage(button),
                         before == _panel.mode() ? settings.multiVoiceDelay : settings.multiModeDelay});
    }

    // [DEC-MLT-007]
    void MultiPatchEditor::addWayToMultiPatch(Steps& steps)
    {
        for (const int button : _panel.buttonsToMultiPatch())
        {
            addButton(steps, button);
        }
    }

    // The request comes last: it gives the stored patch, not the edits.
    // [RQ-MLT-003, FACT-MSR-064, FACT-MSR-075]
    void MultiPatchEditor::addSelection(Steps& steps, int number)
    {
        const bool isModeChanged = _panel.mode() != Mode::Multi;
        addWayToMultiPatch(steps);
        const auto& settings = _link.settings();
        // Measured with the delay of the mode after this message too, when it
        // follows a change of mode. [FACT-MSR-085]
        steps.push_back({MidiMessage::channelMessage(ChannelCommand::ProgramChange, _link.midiChannel(), number),
                         isModeChanged ? settings.multiModeDelay : settings.multiVoiceDelay});
        steps.push_back({makeRequestMessage(number), settings.multiVoiceDelay});
        _panel.patchLoaded();
        _number = number;
        _isEdited = false;
    }

    // [DEC-MLT-006]
    void MultiPatchEditor::send(Steps steps)
    {
        if (!steps.empty())
        {
            _link.enqueue(std::make_unique<MessageSequence>(std::move(steps)));
        }
    }

    // PATCH EDIT, the program change, which then means a single patch, and MULTI,
    // without which the voice would stay selected. [RQ-MLT-010, FACT-MSR-067]
    void MultiPatchEditor::sendVoicePatch(const model::XpanderVoicePatchParameter& parameter)
    {
        Steps steps;
        addButton(steps, buttonsOf(parameter.message()));
        steps.push_back({MidiMessage::channelMessage(ChannelCommand::ProgramChange, _link.midiChannel(), parameter.value()),
                         _link.settings().multiVoiceDelay});
        addButton(steps, PanelState::MULTI_BUTTON);
        send(std::move(steps));
    }

    // [DEC-MLT-008]
    void MultiPatchEditor::forgetChanges()
    {
        for (const auto& entry : _patch.parameterMap())
        {
            entry.parameter->setChanged(false);
        }
    }
}
