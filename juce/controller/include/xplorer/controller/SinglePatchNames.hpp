#pragma once

// The names of the single patches of the Xpander, for a multi patch holds their
// numbers only. Read one at a time, while nothing else is sent.
// [RQ-MLT-005, ADR-MLT-001 (DEC-MLT-010)]

#include "xplorer/model/XpanderConstants.hpp"

#include <array>
#include <chrono>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace xplorer::controller
{
    /// Thread safe: read by the window, filled by the input, asked by the sending
    /// thread.
    class SinglePatchNames
    {
    public:
        using Clock = std::chrono::steady_clock;

        /// Without the spaces at its end; none while it is not known.
        [[nodiscard]] std::optional<std::string> name(int number) const;
        /// From any dump of a stored patch, sent or received. True if it is new.
        bool learn(int number, std::string_view name);
        /// The patch was written by something that does not tell its name.
        void forget(int number);

        /// The next name to ask, or none: all known, an answer expected, or a synth
        /// that does not answer. The name is then expected.
        /// @param first the numbers of the patch shown, before the others
        [[nodiscard]] std::optional<int> askNext(const std::vector<int>& first, Clock::time_point now);
        /// Asks again a synth that did not answer.
        void tryAgain();
        /// True for the answer to a name asked, even late: it must not replace the
        /// edited patch.
        [[nodiscard]] bool isAsked(int number, Clock::time_point now) const;
        /// This patch is now asked for itself.
        void giveUp(int number);

    private:
        static constexpr std::size_t COUNT = model::constants::SINGLE_TONES_MAX_COUNT;
        struct Asked
        {
            int number = 0;
            Clock::time_point since;
        };

        mutable std::mutex _mutex;
        std::array<std::optional<std::string>, COUNT> _names;
        std::optional<Asked> _asked;
        int _silences = 0; ///< answers that did not come, in a row
    };
}
