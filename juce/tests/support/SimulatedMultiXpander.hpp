#pragma once

// The multi mode of the Xpander, as it was measured: what its memory and its
// edited patch hold after the messages received.
// [RQ-MLT-010, RQ-MLT-012, FACT-MSR-044, FACT-MSR-045, FACT-MSR-063, FACT-MSR-065, FACT-MSR-074, FACT-MSR-075]

#include "xpl/util/EnumUtils.hpp"
#include "xplorer/model/XpanderMultiPatch.hpp"

#include <array>
#include <cstdint>
#include <map>
#include <set>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace xplorer::testing
{
    class SimulatedMultiXpander
    {
    public:
        using Bytes = std::vector<std::uint8_t>;

        explicit SimulatedMultiXpander(bool startsInMulti = false) : _isMulti(startsInMulti)
        {
            for (int i = 0; i < model::constants::MULTI_PATCHES_MAX_COUNT; ++i)
            {
                model::XpanderMultiPatch patch;
                patch.setName("M" + std::to_string(i));
                patch.setValue(model::voiceSetting(1, "PATCH"), i);
                _memory[i] = patch.toByteArray(i);
            }
            edited.fromByteArray(_memory[0]);
        }

        void receive(std::span<const std::uint8_t> message)
        {
            constexpr std::size_t COMMAND = 3;
            constexpr std::uint8_t PROGRAM_CHANGE = 0xC0;
            if ((message[0] & 0xF0U) == PROGRAM_CHANGE)
            {
                selectProgram(message[1]);
                return;
            }
            if (message[0] != 0xF0)
            {
                return;
            }
            switch (message[COMMAND])
            {
                case 0x00: requests.emplace_back(message[4], message[5]); break;
                case 0x01: receiveDump(message); break;
                case 0x07: writeSinglePatch = writeSinglePatch || _voice != 0 || !_isMulti; break;
                case 0x0A: edit(message); break;
                case 0x0B: _page = {message[4], message[5]}; break;
                case 0x0D: press(message[4] | message[5] << 7); break;
                default: break;
            }
        }

        [[nodiscard]] const Bytes& stored(int place) const { return _memory.at(place); }
        [[nodiscard]] bool isMulti() const { return _isMulti; }
        [[nodiscard]] bool isVoiceSelected() const { return _voice != 0; }
        [[nodiscard]] bool isComparing() const { return _isComparing; }

        model::XpanderMultiPatch edited;
        int number = 0;
        int refused = 0;              ///< patch changes while comparing
        int editsOutsideMulti = 0;    ///< edits of a multi page that reach another mode or a voice
        bool writeSinglePatch = false;
        std::set<int> written;
        std::vector<std::pair<int, int>> requests;

    private:
        void selectProgram(int program)
        {
            if (_isComparing)
            {
                ++refused;
            }
            else if (_isMulti && _voice != 0)
            {
                edited.setValue(model::voiceSetting(_voice, "PATCH"), program);
            }
            else if (_isMulti)
            {
                number = program;
                edited.fromByteArray(_memory.at(program));
            }
        }

        void receiveDump(std::span<const std::uint8_t> message)
        {
            if (message[4] == 0x01)
            {
                _memory[message[5]] = Bytes(message.begin(), message.end());
                written.insert(message[5]);
            }
        }

        void edit(std::span<const std::uint8_t> message)
        {
            for (const auto& setting : model::XpanderMultiPatch::settings())
            {
                if (_page == std::pair{xpl::util::toUnderlying(setting.page), setting.subPage}
                    && message[5] == setting.buttonId)
                {
                    editsOutsideMulti += _isMulti && _voice == 0 && !_isComparing ? 0 : 1;
                    const int byte = message[9] | message[10] << 7;
                    edited.setValue(setting.name, setting.minValue < 0 ? static_cast<std::int8_t>(byte) : byte);
                }
                else if (_page == std::pair{xpl::util::toUnderlying(setting.page), setting.subPage}
                         && message[5] == setting.buttonId + 0x10)
                {
                    const auto movement = static_cast<std::int8_t>(message[7] | message[8] << 7);
                    edited.setValue(setting.name, edited.value(setting.name) + movement);
                }
            }
        }

        void press(int buttons)
        {
            if (buttons == 1)
            {
                _isMulti = false;
                _voice = 0;
                _isComparing = false;
            }
            else if (buttons == 2)
            {
                const bool isThere = _isMulti && _voice == 0;
                _isComparing = isThere && !_isComparing && edited.toByteArray(number) != _memory.at(number);
                _isMulti = true;
                _voice = 0;
            }
            else if (_isMulti)
            {
                _voice = 1;
                while (buttons != 1 << (_voice + 1))
                {
                    ++_voice;
                }
            }
            _page = {-1, -1};
        }

        std::map<int, Bytes> _memory;
        std::pair<int, int> _page{-1, -1};
        bool _isMulti;
        int _voice = 0;
        bool _isComparing = false;
    };
}
