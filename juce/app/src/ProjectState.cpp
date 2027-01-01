// [RQ-VST-009, RQ-VST-010, RQ-VST-014, ADR-VST-001 (DEC-VST-008)]
#include "ProjectState.hpp"

#include "midiapp/model/ToneIO.hpp"
#include "xplorer/model/XpanderTone.hpp"

#include <exception>

namespace xplorer::app
{
    namespace
    {
        constexpr int FORMAT = 1;
        constexpr auto KEY_FORMAT = "format";
        constexpr auto KEY_PATCH = "patch";
        constexpr auto KEY_PROGRAM = "program";
        constexpr auto KEY_MIDI = "midi";
        constexpr auto KEY_INPUT = "synthInput";
        constexpr auto KEY_OUTPUT = "synthOutput";
        constexpr auto KEY_CHANNEL = "channel";
        constexpr auto KEY_DELAY = "sysexDelay";
        constexpr auto KEY_NOTES_OFF = "smartAllNotesOff";
        constexpr auto KEY_MATRIX_12 = "isMatrix12";
        constexpr auto KEY_WINDOW_WIDTH = "windowWidth";
        constexpr int LAST_MIDI_CHANNEL = 16;

        bool isIntegerIn(const juce::var& value, int first, int last)
        {
            return value.isInt() && static_cast<int>(value) >= first && static_cast<int>(value) <= last;
        }
    }

    // [RQ-VST-009, RQ-VST-010]
    juce::String toText(const ProjectState& state)
    {
        auto midi = std::make_unique<juce::DynamicObject>();
        midi->setProperty(KEY_INPUT, juce::String::fromUTF8(state.midi.synthInputDeviceName.c_str()));
        midi->setProperty(KEY_OUTPUT, juce::String::fromUTF8(state.midi.synthOutputDeviceName.c_str()));
        midi->setProperty(KEY_CHANNEL, state.midi.midiChannel);
        midi->setProperty(KEY_DELAY, state.midi.sysexTransmitDelay);
        midi->setProperty(KEY_NOTES_OFF, state.midi.smartAllNotesOff);
        midi->setProperty(KEY_MATRIX_12, state.midi.synthTypeIsMatrix12);
        auto root = std::make_unique<juce::DynamicObject>();
        root->setProperty(KEY_FORMAT, FORMAT);
        root->setProperty(KEY_PATCH, juce::String::toHexString(state.patch.data(), static_cast<int>(state.patch.size()), 0));
        root->setProperty(KEY_PROGRAM, state.programNumber);
        root->setProperty(KEY_MIDI, juce::var(midi.release()));
        root->setProperty(KEY_WINDOW_WIDTH, state.windowWidth);
        return juce::JSON::toString(juce::var(root.release()));
    }

    // [RQ-VST-014]
    std::optional<ProjectState> readProjectState(const juce::String& text, std::string& fault)
    {
        juce::var root;
        if (juce::JSON::parse(text, root).failed() || !root.isObject() || !root[KEY_FORMAT].isInt())
        {
            fault = "the saved data is damaged";
            return std::nullopt;
        }
        if (static_cast<int>(root[KEY_FORMAT]) != FORMAT)
        {
            fault = "it was saved by a later version of Xplorer";
            return std::nullopt;
        }
        const auto& midi = root[KEY_MIDI];
        if (!root[KEY_PATCH].isString() || !midi.isObject() || !midi[KEY_INPUT].isString()
            || !midi[KEY_OUTPUT].isString() || !isIntegerIn(midi[KEY_CHANNEL], 1, LAST_MIDI_CHANNEL)
            || !isIntegerIn(midi[KEY_DELAY], 0, std::numeric_limits<int>::max()) || !midi[KEY_NOTES_OFF].isBool()
            || !midi[KEY_MATRIX_12].isBool()
            || !isIntegerIn(root[KEY_PROGRAM], model::XpanderTone::MIN_PROGRAM_NUMBER,
                            model::XpanderTone::MAX_PROGRAM_NUMBER)
            || !isIntegerIn(root[KEY_WINDOW_WIDTH], 0, std::numeric_limits<int>::max()))
        {
            fault = "the saved data is damaged";
            return std::nullopt;
        }

        ProjectState state;
        juce::MemoryBlock patch;
        patch.loadFromHexString(root[KEY_PATCH].toString());
        const auto* bytes = static_cast<const std::uint8_t*>(patch.getData());
        state.patch.assign(bytes, bytes + patch.getSize());
        try
        {
            model::XpanderTone().fromByteArray(state.patch);
        }
        catch (const midiapp::model::ToneException&)
        {
            fault = "the saved patch is damaged";
            return std::nullopt;
        }
        state.programNumber = root[KEY_PROGRAM];
        state.midi.synthInputDeviceName = midi[KEY_INPUT].toString().toStdString();
        state.midi.synthOutputDeviceName = midi[KEY_OUTPUT].toString().toStdString();
        state.midi.midiChannel = midi[KEY_CHANNEL];
        state.midi.sysexTransmitDelay = midi[KEY_DELAY];
        state.midi.smartAllNotesOff = midi[KEY_NOTES_OFF];
        state.midi.synthTypeIsMatrix12 = midi[KEY_MATRIX_12];
        state.midi.editingProgramNumber = state.programNumber;
        state.windowWidth = root[KEY_WINDOW_WIDTH];
        return state;
    }
}
