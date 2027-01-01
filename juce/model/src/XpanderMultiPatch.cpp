// [RQ-MLT-004, RQ-MLT-006, RQ-MLT-008, RQ-MLT-009, RQ-MLT-014,
//  ADR-MLT-001 (DEC-MLT-001, DEC-MLT-002, DEC-MLT-003)]
#include "xplorer/model/XpanderMultiPatch.hpp"

#include "midiapp/model/ToneIO.hpp"
#include "xpl/util/EnumUtils.hpp"
#include "xplorer/model/PacketizedBinary.hpp"

#include <algorithm>
#include <iterator>
#include <stdexcept>

namespace xplorer::model
{
    using midiapp::model::ToneException;

    namespace
    {
        constexpr std::array<std::uint8_t, 5> INTRO{0xF0, 0x10, 0x02, 0x01, 0x01};
        constexpr std::uint8_t END_OF_SYSEX = 0xF7;
        constexpr std::size_t DATA_INDEX = INTRO.size() + 1; // after the program number
        constexpr std::size_t DUMP_SIZE = DATA_INDEX + 2 * XpanderMultiPatch::VALUE_COUNT + 1;

        // Places in the dump: FACT-MSR-040.
        constexpr int TRANSPOSE_PLACE = 0;
        constexpr int VOLUME_PLACE = 6;
        constexpr int PAN_PLACE = 12;
        constexpr int VIBRATO_PLACE = 18;
        constexpr int SOURCE_PLACE = 26;
        constexpr int INPUT_PLACE = 32;
        constexpr int LIMITS_PLACE = 35;
        constexpr int MODE_PLACE = 41;
        constexpr int PATCH_PLACE = 44;
        constexpr int NAME_PLACE = 50;

        // Limits: FACT-MSR-040, FACT-MSR-053, FACT-MSR-076.
        constexpr int TRANSPOSE_MIN = -36; // three octaves down, against FACT-OWM-146
        constexpr int TRANSPOSE_MAX = 24;
        constexpr int LEVEL_MAX = 63; // volume, vibrato speed, amplitude and amounts
        constexpr int PAN_MAX = 7;    // DIR, its own output
        constexpr int WAVE_MAX = xpl::util::toUnderlying(EnumLFOWaveShapes::NOISE); // no SAMPLE
        constexpr int VIBRATO_SOURCE_MAX = 2;
        constexpr int SOURCE_MAX = 24; // 3 zones, 6 CV, 16 MIDI channels
        constexpr int INPUT_MAX = 16;  // OMNI
        constexpr int NOTE_MAX = 127;
        constexpr int MODE_MAX = 5;

        // Buttons that carry a value: under the display, from left to right, and
        // the first above it for the lag. FACT-MSR-042, FACT-MSR-043, FACT-MSR-065.
        constexpr int FIRST_BUTTON_ID = 0x08;
        constexpr int LAG_BUTTON_ID = 0x00;
        constexpr int CONTROLS_PER_ZONE = 2;

        constexpr char FIRST_CHARACTER = ' ';
        constexpr char LAST_CHARACTER = '_';

        // [DEC-MLT-002]
        void addVoices(std::vector<MultiSetting>& settings, std::string_view name, int place, EnumPages page,
                       int minValue, int maxValue)
        {
            for (int voice = 1; voice <= XpanderMultiPatch::VOICE_COUNT; ++voice)
            {
                const int buttonId = page == EnumPages::UNKNOWN ? voice : FIRST_BUTTON_ID + voice - 1;
                settings.push_back({voiceSetting(voice, name), place + voice - 1, page, 0, buttonId, minValue, maxValue});
            }
        }

        // [DEC-MLT-002]
        void addVibrato(std::vector<MultiSetting>& settings)
        {
            using enum EnumPages;
            constexpr int SECOND_PAGE = 1;
            settings.push_back({"MULTI_VIB_SPEED", VIBRATO_PLACE, VIB, 0, FIRST_BUTTON_ID, 0, LEVEL_MAX});
            settings.push_back({"MULTI_VIB_LAG", VIBRATO_PLACE + 1, VIB, SECOND_PAGE, LAG_BUTTON_ID, 0, 1});
            settings.push_back({"MULTI_VIB_WAVE", VIBRATO_PLACE + 2, VIB, 0, FIRST_BUTTON_ID + 1, 0, WAVE_MAX});
            settings.push_back({"MULTI_VIB_AMP", VIBRATO_PLACE + 3, VIB, 0, FIRST_BUTTON_ID + 5, 0, LEVEL_MAX});
            settings.push_back({"MULTI_VIB_SPEED_SOURCE", VIBRATO_PLACE + 4, VIB, SECOND_PAGE, FIRST_BUTTON_ID + 1, 0, VIBRATO_SOURCE_MAX});
            settings.push_back({"MULTI_VIB_AMP_SOURCE", VIBRATO_PLACE + 5, VIB, SECOND_PAGE, FIRST_BUTTON_ID + 4, 0, VIBRATO_SOURCE_MAX});
            settings.push_back({"MULTI_VIB_SPEED_AMOUNT", VIBRATO_PLACE + 6, VIB, SECOND_PAGE, FIRST_BUTTON_ID + 2, 0, LEVEL_MAX});
            settings.push_back({"MULTI_VIB_AMP_AMOUNT", VIBRATO_PLACE + 7, VIB, SECOND_PAGE, FIRST_BUTTON_ID + 5, 0, LEVEL_MAX});
        }

        // [DEC-MLT-002]
        void addZones(std::vector<MultiSetting>& settings)
        {
            using enum EnumPages;
            for (int zone = 1; zone <= XpanderMultiPatch::ZONE_COUNT; ++zone)
            {
                const int index = zone - 1;
                const int buttonId = FIRST_BUTTON_ID + CONTROLS_PER_ZONE * index;
                const int limitsPlace = LIMITS_PLACE + CONTROLS_PER_ZONE * index;
                settings.push_back({zoneSetting(zone, "INPUT"), INPUT_PLACE + index, ZONE_INPUT_XP, 0, buttonId, 0, INPUT_MAX});
                settings.push_back({zoneSetting(zone, "LOW"), limitsPlace, ZONE_LIMITS_XP, 0, buttonId, 0, NOTE_MAX});
                settings.push_back({zoneSetting(zone, "HIGH"), limitsPlace + 1, ZONE_LIMITS_XP, 0, buttonId + 1, 0, NOTE_MAX});
                settings.push_back({zoneSetting(zone, "MODE"), MODE_PLACE + index, ZONE_MODE_XP, 0, buttonId, 0, MODE_MAX});
            }
        }

        // [DEC-MLT-002]
        std::vector<MultiSetting> makeSettings()
        {
            using enum EnumPages;
            std::vector<MultiSetting> settings;
            addVoices(settings, "TRANSPOSE", TRANSPOSE_PLACE, TRANSPOSE, TRANSPOSE_MIN, TRANSPOSE_MAX);
            addVoices(settings, "VOLUME", VOLUME_PLACE, VOLUME, 0, LEVEL_MAX);
            addVoices(settings, "PAN", PAN_PLACE, PAN, 0, PAN_MAX);
            addVibrato(settings);
            addVoices(settings, "SOURCE", SOURCE_PLACE, VASSIGN_CVMIDI, 0, SOURCE_MAX);
            addZones(settings);
            addVoices(settings, "PATCH", PATCH_PLACE, UNKNOWN, 0, constants::SINGLE_TONES_MAX_COUNT - 1);
            std::ranges::sort(settings, {}, &MultiSetting::place);
            return settings;
        }

        // [RQ-MLT-010]
        std::unique_ptr<XpanderParameter> makeParameter(const MultiSetting& setting)
        {
            if (setting.page == EnumPages::UNKNOWN)
            {
                return std::make_unique<XpanderVoicePatchParameter>(setting.name, setting.buttonId, setting.minValue,
                                                                    setting.maxValue);
            }
            const auto message = common::midi::MidiMessage::sysEx(std::vector<std::uint8_t>{
                0xF0, 0x10, 0x02, 0x0A, 0x00, static_cast<std::uint8_t>(setting.buttonId), 0x00, 0x00, 0x00, 0x00, 0x00,
                END_OF_SYSEX});
            const int page = xpl::util::toUnderlying(setting.page);
            if (setting.minValue < 0)
            {
                return std::make_unique<XpanderSignedParameter>(setting.name, page, setting.subPage, setting.minValue,
                                                                setting.maxValue, 1, message, 0);
            }
            return std::make_unique<XpanderParameter>(setting.name, page, setting.subPage, setting.minValue,
                                                      setting.maxValue, 1, message, 0);
        }

        // A setting that can be negative is a signed number of 8 bits. [FACT-MSR-040]
        int toValue(const MultiSetting& setting, std::uint8_t byte)
        {
            return setting.minValue < 0 ? static_cast<std::int8_t>(byte) : byte;
        }

        // [RQ-MLT-014]
        std::size_t indexOf(const std::string& settingName)
        {
            const auto& settings = XpanderMultiPatch::settings();
            const auto found = std::ranges::find(settings, settingName, &MultiSetting::name);
            if (found == settings.end())
            {
                throw std::out_of_range("unknown multi patch setting: " + settingName);
            }
            return static_cast<std::size_t>(std::distance(settings.begin(), found));
        }
    }

    // [RQ-MLT-004]
    std::string voiceSetting(int voice, std::string_view setting)
    {
        return "MULTI_V" + std::to_string(voice) + "_" + std::string(setting);
    }

    // [RQ-MLT-006]
    std::string zoneSetting(int zone, std::string_view setting)
    {
        return "MULTI_ZONE" + std::to_string(zone) + "_" + std::string(setting);
    }

    // [DEC-MLT-002]
    const std::vector<MultiSetting>& XpanderMultiPatch::settings()
    {
        static const std::vector<MultiSetting> table = makeSettings();
        return table;
    }

    // [RQ-MLT-014]
    XpanderMultiPatch::XpanderMultiPatch()
    {
        for (const auto& setting : settings())
        {
            auto parameter = makeParameter(setting);
            parameter->setValueUnchanged(0);
            _parameters.push_back(parameter.get());
            _parameterMap.add(std::move(parameter));
        }
        for (int voice = 1; voice <= VOICE_COUNT; ++voice)
        {
            setValueUnchanged(voiceSetting(voice, "VOLUME"), LEVEL_MAX);
            setValueUnchanged(voiceSetting(voice, "PAN"), PAN_MAX / 2); // MID
        }
        for (int zone = 1; zone <= ZONE_COUNT; ++zone)
        {
            setValueUnchanged(zoneSetting(zone, "HIGH"), NOTE_MAX);
        }
        setName("");
    }

    // [RQ-MLT-014, DEC-MLT-003]
    void XpanderMultiPatch::fromByteArray(std::span<const std::uint8_t> dump)
    {
        if (dump.size() != DUMP_SIZE || !std::ranges::equal(dump.first(INTRO.size()), INTRO)
            || dump[INTRO.size()] >= constants::MULTI_PATCHES_MAX_COUNT || dump.back() != END_OF_SYSEX)
        {
            throw ToneException("This is not a multi patch of the Xpander.");
        }
        const std::lock_guard lock(_mutex);
        PacketizedBinaryReader reader(dump.subspan(DATA_INDEX));
        for (auto& byte : _bytes)
        {
            byte = reader.readByte();
        }
        for (std::size_t i = 0; i < _parameters.size(); ++i)
        {
            const auto& setting = settings()[i];
            const int value = toValue(setting, _bytes[i]);
            _isOutOfRange[i] = value < setting.minValue || value > setting.maxValue;
            _parameters[i]->setValueUnchanged(value); // brought back within its limits
        }
    }

    // [RQ-MLT-014, DEC-MLT-003]
    std::vector<std::uint8_t> XpanderMultiPatch::toByteArray(int programNumber) const
    {
        std::vector<std::uint8_t> dump(INTRO.begin(), INTRO.end());
        dump.reserve(DUMP_SIZE);
        dump.push_back(static_cast<std::uint8_t>(programNumber));
        PacketizedBinaryWriter writer(dump);
        {
            const std::lock_guard lock(_mutex);
            writer.writeBytes(_bytes);
        }
        dump.push_back(END_OF_SYSEX);
        return dump;
    }

    // [RQ-MLT-004, RQ-MLT-006, RQ-MLT-008]
    int XpanderMultiPatch::value(const std::string& settingName) const
    {
        return _parameters[indexOf(settingName)]->value();
    }

    // [RQ-MLT-010]
    void XpanderMultiPatch::setValue(const std::string& settingName, int value)
    {
        change(settingName, value, true);
    }

    // [RQ-MLT-011]
    void XpanderMultiPatch::setValueUnchanged(const std::string& settingName, int value)
    {
        change(settingName, value, false);
    }

    // As on the panel, a limit that passes the other one takes it along: the
    // settings are in the order of the dump, low then high for each zone.
    // [RQ-MLT-006, FACT-MSR-077]
    void XpanderMultiPatch::change(const std::string& settingName, int value, bool isToSend)
    {
        const auto index = indexOf(settingName);
        const std::lock_guard lock(_mutex);
        store(index, value, isToSend);

        const int place = settings()[index].place;
        if (place < LIMITS_PLACE || place >= MODE_PLACE)
        {
            return;
        }
        const bool isLow = (place - LIMITS_PLACE) % CONTROLS_PER_ZONE == 0;
        const auto low = isLow ? index : index - 1;
        if (_parameters[low]->value() > _parameters[low + 1]->value())
        {
            store(isLow ? low + 1 : low, _parameters[index]->value(), isToSend);
        }
    }

    // The byte follows the parameter, whose limits apply. A value out of range is
    // replaced even by the limit that stood for it: the parameter does not see a
    // change then, and has to be told. [RQ-MLT-014, DEC-MLT-003]
    // Called with the lock held.
    void XpanderMultiPatch::store(std::size_t index, int value, bool isToSend)
    {
        auto& parameter = *_parameters[index];
        if (isToSend)
        {
            parameter.setValue(value);
            if (_isOutOfRange[index])
            {
                parameter.setChanged(true);
            }
        }
        else
        {
            parameter.setValueUnchanged(value);
        }
        _isOutOfRange[index] = false;
        _bytes[index] = static_cast<std::uint8_t>(parameter.value());
    }

    // [RQ-MLT-014]
    bool XpanderMultiPatch::isValid(const std::string& settingName) const
    {
        const auto index = indexOf(settingName);
        const std::lock_guard lock(_mutex);
        return !_isOutOfRange[index];
    }

    // [RQ-MLT-009]
    std::string XpanderMultiPatch::name() const
    {
        const std::lock_guard lock(_mutex);
        return {_bytes.begin() + NAME_PLACE, _bytes.end()};
    }

    // [RQ-MLT-009]
    void XpanderMultiPatch::setName(std::string_view name)
    {
        const std::lock_guard lock(_mutex);
        for (std::size_t i = 0; i < constants::TONE_NAME_LENGTH; ++i)
        {
            char character = i < name.size() ? name[i] : constants::TONE_NAME_PADDING_CHAR;
            if (character >= 'a' && character <= 'z')
            {
                character = static_cast<char>(character - 'a' + 'A');
            }
            const bool isKnown = character >= FIRST_CHARACTER && character <= LAST_CHARACTER;
            _bytes[NAME_PLACE + i] =
                static_cast<std::uint8_t>(isKnown ? character : constants::TONE_NAME_PADDING_CHAR);
        }
    }
}