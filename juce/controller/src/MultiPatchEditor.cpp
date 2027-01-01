// [RQ-MLT-001, RQ-MLT-002, RQ-MLT-003, RQ-MLT-009, RQ-MLT-010, RQ-MLT-011,
//  RQ-MLT-012, RQ-MLT-014, RQ-MLT-017, RQ-MLT-022,
//  ADR-MLT-001 (DEC-MLT-004 to DEC-MLT-009)]
#include "xplorer/controller/MultiPatchEditor.hpp"

#include "midiapp/model/ToneIO.hpp"
#include "xpl/util/EnumUtils.hpp"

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

        // 8 bits with their sign, in two bytes, bits 0 to 6 first. [FACT-MID-075]
        int signedValue(std::uint8_t low, std::uint8_t high)
        {
            return static_cast<std::int8_t>(static_cast<std::uint8_t>(low | high << 7));
        }

        int wrapped(int number)
        {
            constexpr int COUNT = model::constants::MULTI_PATCHES_MAX_COUNT;
            return ((number % COUNT) + COUNT) % COUNT;
        }
    }

    // [RQ-MLT-015]
    void MultiPatchEditor::setEnabled(bool isEnabled)
    {
        const std::lock_guard lock(_mutex);
        if (_isEnabled && !isEnabled)
        {
            _outbox.clear(); // else it would wait for ever
            _awaited.reset();
            _panel = PanelState{};
        }
        _isEnabled = isEnabled;
    }

    // [RQ-MLT-015]
    bool MultiPatchEditor::isEnabled() const
    {
        const std::lock_guard lock(_mutex);
        return _isEnabled;
    }

    // [RQ-MLT-017]
    bool MultiPatchEditor::isActive() const
    {
        const std::lock_guard lock(_mutex);
        return _isEnabled && _panel.mode() == Mode::Multi;
    }

    // [RQ-MLT-001, RQ-MLT-003, RQ-MLT-020]
    void MultiPatchEditor::enterMulti()
    {
        const std::lock_guard lock(_mutex);
        if (!_isEnabled)
        {
            return;
        }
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
        if (!_isEnabled || _panel.mode() == Mode::Single)
        {
            return;
        }
        // At once, and not at the next tick: an edit of the single patch made from
        // now on is scanned before. [RQ-MLT-010, DEC-MLT-006]
        collectChanges();
        Steps steps;
        addButton(steps, PanelState::SINGLE_BUTTON);
        send(std::move(steps));
        emptyOutbox();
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
        if (!_isEnabled)
        {
            return;
        }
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
    bool MultiPatchEditor::setValue(const std::string& settingName, int value)
    {
        const std::lock_guard lock(_mutex);
        if (!_isEnabled || isWaitingForDump())
        {
            return false; // the answer would erase it here, and not in the Xpander
        }
        _patch.setValue(settingName, value);
        _isEdited = true;
        return true;
    }

    // [RQ-MLT-003]
    bool MultiPatchEditor::isLoading() const
    {
        const std::lock_guard lock(_mutex);
        return isWaitingForDump();
    }

    // [RQ-MLT-003]
    bool MultiPatchEditor::takeMissingAnswer()
    {
        const std::lock_guard lock(_mutex);
        if (!_awaited.has_value() || isWaitingForDump())
        {
            return false;
        }
        _awaited.reset();
        return true;
    }

    // [RQ-MLT-003]
    bool MultiPatchEditor::isWaitingForDump() const
    {
        return _awaited.has_value() && Clock::now() < _awaited->until;
    }

    // [RQ-MLT-013]
    bool MultiPatchEditor::isEdited() const
    {
        const std::lock_guard lock(_mutex);
        return _isEdited;
    }

    // The dump holds the edits that wait: they are not sent after it. Those
    // already in the queue leave before. [RQ-MLT-012, DEC-MLT-008]
    bool MultiPatchEditor::store(int number)
    {
        const std::lock_guard lock(_mutex);
        if (!_isEnabled || isWaitingForDump())
        {
            return false;
        }
        const int place = wrapped(number);
        Steps steps;
        addWayToMultiPatch(steps);
        forgetChanges();
        steps.push_back({MidiMessage::sysEx(_patch.toByteArray(place)), _link.settings().multiVoiceDelay});
        addSelection(steps, place);
        send(std::move(steps));
        return true;
    }

    // [RQ-MLT-009]
    bool MultiPatchEditor::rename(std::string_view name)
    {
        if (isLoading())
        {
            return false;
        }
        _patch.setName(name);
        return store(currentNumber());
    }

    // Only in multi mode: elsewhere, a page of this mode would receive nothing
    // good. The changes then wait for the way back. [RQ-MLT-010, RQ-MLT-017]
    void MultiPatchEditor::scanChanges()
    {
        const std::lock_guard lock(_mutex);
        if (!_isEnabled || std::ranges::any_of(_outbox, [this](const Asked& each) { return each.tick == _tick; }))
        {
            return; // asked during this tick: an edit made before it can still wait for its scan
        }
        collectChanges();
        emptyOutbox();
    }

    // [DEC-MLT-006]
    void MultiPatchEditor::beginTick()
    {
        const std::lock_guard lock(_mutex);
        ++_tick;
    }

    // [DEC-MLT-006]
    void MultiPatchEditor::ask(std::unique_ptr<midiapp::model::AbstractParameter> entry)
    {
        _outbox.push_back({std::move(entry), _tick});
    }

    // [DEC-MLT-006]
    bool MultiPatchEditor::isWaitingForTick() const
    {
        const std::lock_guard lock(_mutex);
        return !_outbox.empty();
    }

    // [DEC-MLT-006]
    void MultiPatchEditor::emptyOutbox()
    {
        for (auto& each : _outbox)
        {
            _link.enqueue(std::move(each.entry));
        }
        _outbox.clear();
    }

    // [RQ-MLT-010]
    void MultiPatchEditor::collectChanges()
    {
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
                ask(entry.parameter->clone());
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
        addRequest(steps, number);
    }

    // [RQ-MLT-003]
    void MultiPatchEditor::addRequest(Steps& steps, int number)
    {
        steps.push_back({makeRequestMessage(number), _link.settings().multiVoiceDelay});
        _panel.patchLoaded();
        _number = number;
        _isEdited = false;
        constexpr std::chrono::seconds LONGEST_ANSWER{5}; // the delays of a sequence included
        _awaited = Awaited{number, Clock::now() + LONGEST_ANSWER};
    }

    // [DEC-MLT-006]
    void MultiPatchEditor::send(Steps steps)
    {
        if (!steps.empty())
        {
            ask(std::make_unique<MessageSequence>(std::move(steps)));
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

    // --- from the Xpander [DEC-MLT-009] -----------------------------------------------

    // The first time, the number that the Xpander holds is not known: the default
    // one is selected, as from the tab. [RQ-MLT-002, RQ-MLT-003, FACT-MSR-044]
    void MultiPatchEditor::receiveButtons(int buttons)
    {
        bool isModeChanged = false;
        {
            const std::lock_guard lock(_mutex);
            if (!_isEnabled)
            {
                return;
            }
            const auto before = _panel.mode();
            _panel.press(buttons, _isEdited);
            isModeChanged = before != _panel.mode();
            if (_panel.mode() == Mode::Multi && !_number.has_value())
            {
                Steps steps;
                addSelection(steps, wrapped(_link.settings().defaultMultiPatchNumber));
                send(std::move(steps));
            }
        }
        if (isModeChanged)
        {
            _link.modeChanged();
        }
    }

    // [RQ-MLT-011, FACT-MSR-044]
    void MultiPatchEditor::receiveProgramChange(int number)
    {
        {
            const std::lock_guard lock(_mutex);
            if (!_isEnabled)
            {
                return;
            }
            if (_panel.isVoiceSelected())
            {
                for (int voice = 1; voice <= model::XpanderMultiPatch::VOICE_COUNT; ++voice)
                {
                    if (_panel.isVoiceSelected(voice))
                    {
                        _patch.setValueUnchanged(model::voiceSetting(voice, "PATCH"), number);
                        _isEdited = true;
                    }
                }
            }
            else
            {
                askSelected(wrapped(number));
            }
        }
        _link.patchChanged();
    }

    // [RQ-MLT-011, FACT-MSR-069]
    void MultiPatchEditor::receiveProgramStep(int step)
    {
        {
            const std::lock_guard lock(_mutex);
            if (!_isEnabled)
            {
                return;
            }
            if (_panel.isVoiceSelected())
            {
                for (int voice = 1; voice <= model::XpanderMultiPatch::VOICE_COUNT; ++voice)
                {
                    if (_panel.isVoiceSelected(voice))
                    {
                        const auto name = model::voiceSetting(voice, "PATCH");
                        _patch.setValueUnchanged(name, wrapped(_patch.value(name) + step));
                        _isEdited = true;
                    }
                }
            }
            else
            {
                askSelected(wrapped(_number.value_or(0) + step));
            }
        }
        _link.patchChanged();
    }

    // The Xpander has selected it already: only its content is asked. [RQ-MLT-011]
    void MultiPatchEditor::askSelected(int number)
    {
        forgetChanges();
        Steps steps;
        addRequest(steps, number);
        send(std::move(steps));
    }

    // A knob gives its movement, a button the value. [RQ-MLT-011, FACT-MSR-042]
    void MultiPatchEditor::receiveEdit(int page, int subPage, std::span<const std::uint8_t> message)
    {
        constexpr std::size_t EDIT_SIZE = 12;
        constexpr std::size_t CONTROL_INDEX = 5;
        constexpr std::size_t MOVEMENT_INDEX = 7;
        constexpr std::size_t VALUE_INDEX = 9;
        constexpr int FIRST_KNOB = 0x18;
        constexpr int KNOB_TO_BUTTON = 0x10;
        if (message.size() != EDIT_SIZE)
        {
            return;
        }
        const bool isKnob = message[CONTROL_INDEX] >= FIRST_KNOB;
        const int buttonId = message[CONTROL_INDEX] - (isKnob ? KNOB_TO_BUTTON : 0);
        const auto& settings = model::XpanderMultiPatch::settings();
        const auto found = std::ranges::find_if(settings, [&](const model::MultiSetting& setting)
                                                { return xpl::util::toUnderlying(setting.page) == page
                                                         && setting.subPage == subPage && setting.buttonId == buttonId; });
        {
            const std::lock_guard lock(_mutex);
            if (!_isEnabled || found == settings.end())
            {
                return;
            }
            const int value = isKnob ? _patch.value(found->name)
                                           + signedValue(message[MOVEMENT_INDEX], message[MOVEMENT_INDEX + 1])
                                     : signedValue(message[VALUE_INDEX], message[VALUE_INDEX + 1]);
            _patch.setValueUnchanged(found->name, value);
            _isEdited = true;
        }
        _link.patchChanged();
    }

    // [RQ-MLT-003, RQ-MLT-014]
    void MultiPatchEditor::receiveDump(std::span<const std::uint8_t> dump)
    {
        {
            constexpr std::size_t NUMBER_INDEX = 5;
            const std::lock_guard lock(_mutex);
            if (!_isEnabled || !isWaitingForDump() || dump.size() <= NUMBER_INDEX
                || dump[NUMBER_INDEX] != _awaited->number)
            {
                return;
            }
            try
            {
                _patch.fromByteArray(dump);
            }
            catch (const midiapp::model::ToneException&)
            {
                return; // not a patch of the Xpander: as if it had not come
            }
            _awaited.reset();
            _isEdited = false;
        }
        _link.patchChanged();
    }

    // [FACT-MSR-068]
    void MultiPatchEditor::noteSent(const common::midi::MidiMessage& message)
    {
        // Longer, a button pressed just after ours would be taken for it.
        constexpr std::chrono::milliseconds LONGEST_ECHO{300};
        const std::lock_guard lock(_sentMutex);
        const auto now = Clock::now();
        std::erase_if(_sent, [now](const Sent& each) { return each.until < now; });
        _sent.push_back({message.toBytes(), now + LONGEST_ECHO});
    }

    // Each message sent comes back once at most. [FACT-MSR-068]
    bool MultiPatchEditor::isEcho(const common::midi::MidiMessage& message)
    {
        const std::lock_guard lock(_sentMutex);
        const auto now = Clock::now();
        const auto found = std::ranges::find_if(_sent, [&](const Sent& each)
                                                { return each.until >= now && std::ranges::equal(each.bytes, message.bytes()); });
        if (found == _sent.end())
        {
            return false;
        }
        _sent.erase(found);
        return true;
    }
}
