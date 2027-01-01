// [RQ-MLT-005, ADR-MLT-001 (DEC-MLT-010)]
#include "xplorer/controller/SinglePatchNames.hpp"

#include <algorithm>

namespace xplorer::controller
{
    namespace
    {
        constexpr std::chrono::milliseconds LONGEST_ANSWER{1000}; // a dump takes 130 ms
        constexpr std::chrono::seconds LATEST_ANSWER{10};
        constexpr int MOST_SILENCES = 3;

        bool isNumber(int number)
        {
            return number >= 0 && number < model::constants::SINGLE_TONES_MAX_COUNT;
        }
    }

    // [RQ-MLT-005]
    std::optional<std::string> SinglePatchNames::name(int number) const
    {
        const std::lock_guard lock(_mutex);
        return isNumber(number) ? _names[static_cast<std::size_t>(number)] : std::nullopt;
    }

    // [RQ-MLT-005]
    bool SinglePatchNames::learn(int number, std::string_view name)
    {
        const std::lock_guard lock(_mutex);
        if (_asked.has_value() && _asked->number == number)
        {
            _asked.reset();
            _silences = 0;
        }
        if (!isNumber(number))
        {
            return false;
        }
        const auto end = name.find_last_not_of(model::constants::TONE_NAME_PADDING_CHAR);
        const std::string shown(name.substr(0, end == std::string_view::npos ? 0 : end + 1));
        auto& known = _names[static_cast<std::size_t>(number)];
        const bool isNew = known != shown;
        known = shown;
        return isNew;
    }

    // [RQ-MLT-005]
    void SinglePatchNames::forget(int number)
    {
        const std::lock_guard lock(_mutex);
        if (isNumber(number))
        {
            _names[static_cast<std::size_t>(number)].reset();
        }
    }

    // [RQ-MLT-005, DEC-MLT-010]
    std::optional<int> SinglePatchNames::askNext(const std::vector<int>& first, Clock::time_point now)
    {
        const std::lock_guard lock(_mutex);
        if (_asked.has_value())
        {
            if (now - _asked->since < LONGEST_ANSWER)
            {
                return std::nullopt;
            }
            _asked.reset();
            ++_silences;
        }
        if (_silences >= MOST_SILENCES)
        {
            return std::nullopt;
        }
        const auto isUnknown = [this](int number)
        { return isNumber(number) && !_names[static_cast<std::size_t>(number)].has_value(); };
        std::optional<int> next;
        if (const auto shown = std::ranges::find_if(first, isUnknown); shown != first.end())
        {
            next = *shown;
        }
        for (int number = 0; !next.has_value() && number < static_cast<int>(COUNT); ++number)
        {
            if (isUnknown(number))
            {
                next = number;
            }
        }
        if (next.has_value())
        {
            _asked = Asked{*next, now};
        }
        return next;
    }

    // [RQ-MLT-005]
    void SinglePatchNames::tryAgain()
    {
        const std::lock_guard lock(_mutex);
        _silences = 0;
    }

    // [RQ-MLT-017, DEC-MLT-010]
    bool SinglePatchNames::isAsked(int number, Clock::time_point now) const
    {
        const std::lock_guard lock(_mutex);
        return _asked.has_value() && _asked->number == number && now - _asked->since < LATEST_ANSWER;
    }

    // [DEC-MLT-010]
    void SinglePatchNames::giveUp(int number)
    {
        const std::lock_guard lock(_mutex);
        if (_asked.has_value() && _asked->number == number)
        {
            _asked.reset();
        }
    }
}
