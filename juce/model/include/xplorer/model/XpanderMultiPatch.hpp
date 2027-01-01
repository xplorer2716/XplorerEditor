#pragma once

// A multi patch of the Xpander: what each voice plays, the zones and the
// vibrato. Dump of 123 bytes: F0 10 02 01 01, the program number, 58 values
// of 2 bytes each, F7. Not valid for the Matrix-12, whose format is unknown.
// [RQ-MLT-014, ADR-MLT-001 (DEC-MLT-001, DEC-MLT-002, DEC-MLT-003)]

#include "midiapp/model/OrderedParameterMap.hpp"
#include "xplorer/model/XpanderConstants.hpp"
#include "xplorer/model/XpanderParameter.hpp"

#include <array>
#include <cstdint>
#include <mutex>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace xplorer::model
{
    /// One setting of a multi patch: where it is in the dump, and which control
    /// of which page changes it. [DEC-MLT-002]
    struct MultiSetting
    {
        std::string name;
        int place = 0;                    ///< among the 58 values of the dump
        EnumPages page = EnumPages::UNKNOWN; ///< UNKNOWN for a single patch, changed by a program change
        int subPage = 0;
        int buttonId = 0; ///< button that carries the value; for a single patch, the voice
        int minValue = 0;
        int maxValue = 0;
    };

    /// Name of a setting of a voice, from 1: TRANSPOSE, VOLUME, PAN, SOURCE, PATCH.
    [[nodiscard]] std::string voiceSetting(int voice, std::string_view setting);
    /// Name of a setting of a zone, from 1: INPUT, LOW, HIGH, MODE.
    [[nodiscard]] std::string zoneSetting(int zone, std::string_view setting);

    class XpanderMultiPatch
    {
    public:
        static constexpr int VOICE_COUNT = 6;
        static constexpr int ZONE_COUNT = 3;
        static constexpr std::size_t VALUE_COUNT = 58;

        /// A playable patch: every voice on zone 1, over all the notes.
        XpanderMultiPatch();

        /// Every value of the dump but the name, in the order of the dump.
        [[nodiscard]] static const std::vector<MultiSetting>& settings();

        /// Replaces the whole patch; nothing is left to send.
        /// @throws midiapp::model::ToneException, before any change, when `dump`
        /// is not exactly one multi patch of the Xpander.
        void fromByteArray(std::span<const std::uint8_t> dump);
        /// The bytes read, but for what was changed since.
        [[nodiscard]] std::vector<std::uint8_t> toByteArray(int programNumber) const;

        /// Within the limits of the setting, even when the dump is not: see
        /// isValid(). These four throw std::out_of_range on an unknown name.
        [[nodiscard]] int value(const std::string& settingName) const;
        /// Change made by the user: to be sent. A limit of a zone that passes the
        /// other one takes it along, as on the panel. [RQ-MLT-006]
        void setValue(const std::string& settingName, int value);
        /// Change made on the panel: not to be sent back.
        void setValueUnchanged(const std::string& settingName, int value);
        /// False while the dump holds a value that no control gives.
        [[nodiscard]] bool isValid(const std::string& settingName) const;

        [[nodiscard]] std::string name() const;
        /// In capitals, on 8 characters; a character that the Xpander does not
        /// have becomes a space.
        void setName(std::string_view name);

        /// What the sending thread scans. Change a value by setValue(), not here.
        [[nodiscard]] const midiapp::model::OrderedParameterMap& parameterMap() const { return _parameterMap; }

    private:
        void change(const std::string& settingName, int value, bool isToSend);
        void store(std::size_t index, int value, bool isToSend);

        mutable std::mutex _mutex; // the two arrays; each parameter has its own
        std::array<std::uint8_t, VALUE_COUNT> _bytes{};
        std::array<bool, VALUE_COUNT> _isOutOfRange{};
        midiapp::model::OrderedParameterMap _parameterMap;
        std::vector<XpanderParameter*> _parameters; // those of the map, in the order of settings()
    };
}