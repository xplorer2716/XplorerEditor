#include "xplorer/model/XpanderParameter.hpp"

#include "xpl/util/EnumUtils.hpp"
#include "xplorer/model/XpanderConstants.hpp"

#include <cmath>
#include <cstdint>
#include <vector>

namespace xplorer::model
{
    using common::midi::MidiMessage;

    // --- XpanderParameter -------------------------------------------------

    XpanderParameter::XpanderParameter(const std::string& name, int page, int subPage, int minValue,
                                       int maxValue, int step, const MidiMessage& message, int value,
                                       const std::string& label)
        : AbstractParameter(name, minValue, maxValue, step, message, label),
          _page(page),
          _subPage(subPage)
    {
        initializeValue(value);
    }

    void XpanderParameter::updateMessageFromValue()
    {
        rawMessageBytes()[SYSEX_VALUE_INDEX] = static_cast<std::uint8_t>(rawValue());
    }

    MidiMessage XpanderParameter::pageSelectMessage() const
    {
        return MidiMessage::sysEx(std::vector<std::uint8_t>{
            0xF0, 0x10, 0x02, 0x0B, static_cast<std::uint8_t>(_page),
            static_cast<std::uint8_t>(_subPage), 0xF7});
    }

    int XpanderParameter::buttonId() const
    {
        return message()[SYSEX_BUTTON_ID];
    }

    void XpanderParameter::setValueUnchanged(int value)
    {
        setValue(value);
        setChanged(false);
    }

    std::unique_ptr<midiapp::model::AbstractParameter> XpanderParameter::clone() const
    {
        return std::unique_ptr<AbstractParameter>(new XpanderParameter(*this));
    }

    // --- XpanderSignedParameter -------------------------------------------

    XpanderSignedParameter::XpanderSignedParameter(const std::string& name, int page, int subPage,
                                                   int minValue, int maxValue, int step,
                                                   const MidiMessage& message, int value,
                                                   const std::string& label)
        : XpanderParameter(name, page, subPage, minValue, maxValue, step, message, 0, label)
    {
        // The base constructor already ran initializeValue(0) with *this*
        // vtable not yet active; re-apply through the final override.
        initializeValue(value);
    }

    void XpanderSignedParameter::updateMessageFromValue()
    {
        std::uint8_t byteValue = 0;
        if (rawValue() < 0)
        {
            byteValue = static_cast<std::uint8_t>(0x80 - std::abs(rawValue()));
            rawMessageBytes()[SYSEX_VALUE_INDEX + 1] = 0x01;
        }
        else
        {
            byteValue = static_cast<std::uint8_t>(rawValue());
            rawMessageBytes()[SYSEX_VALUE_INDEX + 1] = 0x00;
        }
        rawMessageBytes()[SYSEX_VALUE_INDEX] = byteValue;
    }

    std::unique_ptr<midiapp::model::AbstractParameter> XpanderSignedParameter::clone() const
    {
        return std::unique_ptr<AbstractParameter>(new XpanderSignedParameter(*this));
    }

    // --- XpanderModMatrixParameter ------------------------------------------

    XpanderModMatrixParameter::XpanderModMatrixParameter(const std::string& name, int page,
                                                         int subPage, int minValue, int maxValue,
                                                         int step, const MidiMessage& message, int value)
        : XpanderParameter(name, page, subPage, minValue, maxValue, step, message, value)
    {
        setChanged(false); // avoid auto-send of mod sources (reference ctor)
    }

    int XpanderModMatrixParameter::idSource() const
    {
        return message()[ID_SOURCE_INDEX];
    }

    void XpanderModMatrixParameter::setIdSource(int idSource)
    {
        rawMessageBytes()[ID_SOURCE_INDEX] = static_cast<std::uint8_t>(idSource);
    }

    std::unique_ptr<midiapp::model::AbstractParameter> XpanderModMatrixParameter::clone() const
    {
        return std::unique_ptr<AbstractParameter>(new XpanderModMatrixParameter(*this));
    }

    // --- XpanderVoicePatchParameter -------------------------------------------

    namespace
    {
        // F0 10 02 0D <bits 0-6> <bit 7> F7: bit 2 for voice 1, to bit 7 for voice 6.
        // [FACT-MID-078, FACT-MSR-067]
        MidiMessage makeVoiceButtonMessage(int voice)
        {
            constexpr unsigned VOICE_1_BIT = 0x04;
            constexpr unsigned LOW_BITS = 0x7F;
            const unsigned bits = VOICE_1_BIT << static_cast<unsigned>(voice - 1);
            return MidiMessage::sysEx(std::vector<std::uint8_t>{
                0xF0, 0x10, 0x02, 0x0D, static_cast<std::uint8_t>(bits & LOW_BITS),
                static_cast<std::uint8_t>(bits >> 7U), 0xF7});
        }
    }

    // [RQ-MLT-010]
    XpanderVoicePatchParameter::XpanderVoicePatchParameter(const std::string& name, int voice, int minValue,
                                                           int maxValue)
        : XpanderParameter(name, xpl::util::toUnderlying(EnumPages::UNKNOWN), 0, minValue, maxValue, 1,
                           makeVoiceButtonMessage(voice), minValue)
    {
    }

    // [RQ-MLT-010]
    std::unique_ptr<midiapp::model::AbstractParameter> XpanderVoicePatchParameter::clone() const
    {
        return std::unique_ptr<AbstractParameter>(new XpanderVoicePatchParameter(*this));
    }

    // --- XpanderFullToneParameter -------------------------------------------

    XpanderFullToneParameter::XpanderFullToneParameter(const MidiMessage& message)
        : AbstractParameter("FullTone", 0, 1, 1, message)
    {
        initializeValue(0);
        setChanged(true); // sent as soon as the worker scans it
    }

    XpanderFullToneParameter::XpanderFullToneParameter(const XpanderFullToneParameter& other)
        : AbstractParameter(other)
    {
        setChanged(true); // clones re-arm transmission (reference clone ctor)
    }

    std::unique_ptr<midiapp::model::AbstractParameter> XpanderFullToneParameter::clone() const
    {
        return std::unique_ptr<AbstractParameter>(new XpanderFullToneParameter(*this));
    }
}
