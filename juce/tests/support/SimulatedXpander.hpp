#pragma once

// The part of the Xpander that the editor cannot read back: its modulation
// matrix. The instrument numbers the sources of a destination itself and
// renumbers them after a deletion, so a command that is lost or out of order
// shows as a difference with the image of the editor. [RQ-VST-028]

#include "xplorer/controller/XpanderController.hpp"
#include "xpl/util/EnumUtils.hpp"

#include <array>
#include <cstdint>
#include <cstdlib>
#include <map>
#include <span>
#include <utility>
#include <vector>

namespace xplorer::testing
{
    class SimulatedXpander
    {
    public:
        struct Source
        {
            int source = 0;
            int sign = 0;
            int magnitude = 0;
            int quantize = 0;
            bool operator==(const Source&) const = default;
        };
        using Page = std::pair<int, int>;
        using Matrix = std::map<Page, std::vector<Source>>;

        void receive(std::span<const std::uint8_t> bytes)
        {
            constexpr std::size_t COMMAND = 3;
            constexpr std::uint8_t PAGE_SELECT = 0x0B;
            constexpr std::uint8_t MODULATION_EDIT = 0x0F;
            constexpr std::size_t PAGE_SELECT_LENGTH = 7;
            constexpr std::size_t MODULATION_EDIT_LENGTH = 12;
            constexpr std::size_t PATCH_DUMP_LENGTH = 399;
            if (bytes.size() == PAGE_SELECT_LENGTH && bytes[COMMAND] == PAGE_SELECT)
            {
                _page = {bytes[4], bytes[5]};
            }
            else if (bytes.size() == MODULATION_EDIT_LENGTH && bytes[COMMAND] == MODULATION_EDIT)
            {
                edit(static_cast<model::EnumModulationEditCommands>(bytes[7]), bytes[5], bytes[9]);
            }
            else if (bytes.size() == PATCH_DUMP_LENGTH)
            {
                model::XpanderTone tone; // numbers the sources in the order of the patch
                tone.fromByteArray(bytes);
                _matrix = imageOf(tone.modulationMatrix());
            }
        }

        /// The matrix, without the destinations that have no source.
        [[nodiscard]] Matrix matrix() const
        {
            Matrix found = _matrix;
            std::erase_if(found, [](const auto& each) { return each.second.empty(); });
            return found;
        }
        [[nodiscard]] int commandsWithoutSource() const { return _commandsWithoutSource; }

        /// What the editor believes the matrix to be, in the same form.
        [[nodiscard]] static Matrix imageOf(const controller::XpanderController& editor)
        {
            Entries entries;
            for (std::size_t row = 0; row < entries.size(); ++row)
            {
                entries[row] = editor.getModulationEntryByNumber(static_cast<int>(row) + 1);
            }
            return imageOf(entries);
        }

    private:
        using Entries = std::array<model::ModulationMatrixEntry, model::constants::MODENTRIES_COUNT>;

        [[nodiscard]] static Matrix imageOf(const Entries& entries)
        {
            std::map<Page, std::map<int, Source>> byNumber;
            for (const auto& entry : entries)
            {
                if (entry.idSource != model::ModulationMatrixEntry::UNDEFINED_ID_SOURCE)
                {
                    const auto& page = model::PAGE_SUBPAGE_FOR_MODULATION_DESTINATION[
                        static_cast<std::size_t>(xpl::util::toUnderlying(entry.destination))];
                    byNumber[{xpl::util::toUnderlying(page.page), page.subPage}][entry.idSource] = {
                        xpl::util::toUnderlying(entry.source), entry.amount() < 0 ? 1 : 0,
                        std::abs(entry.amount()), entry.quantize()};
                }
            }
            Matrix image;
            for (const auto& [page, sources] : byNumber)
            {
                for (const auto& [number, source] : sources)
                {
                    image[page].push_back(source);
                }
            }
            return image;
        }

        void edit(model::EnumModulationEditCommands command, std::size_t number, int value)
        {
            using enum model::EnumModulationEditCommands;
            auto& sources = _matrix[_page];
            if (command == ADDSOURCE && sources.size() < model::constants::MAX_MODULATION_SOURCE)
            {
                sources.push_back({value, 0, 0, 0});
                return;
            }
            if (command == ADDSOURCE || number >= sources.size())
            {
                ++_commandsWithoutSource;
                return;
            }
            auto& target = sources[number];
            switch (command)
            {
                case DELETESOURCE: sources.erase(sources.begin() + static_cast<std::ptrdiff_t>(number)); break;
                case CHANGESOURCE: target.source = value; break;
                case SETUNSIGNEDVALUE: target.magnitude = value; break;
                case SETQUANTIZE: target.quantize = value; break;
                case SETSIGN: target.sign = value; break;
                default: break;
            }
        }

        Page _page{};
        Matrix _matrix;
        int _commandsWithoutSource = 0;
    };
}
