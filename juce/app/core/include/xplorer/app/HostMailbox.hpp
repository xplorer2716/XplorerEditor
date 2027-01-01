#pragma once

// Where the audio thread of a plugin host leaves the parameter values, for the
// sending thread to put them in the transmit queue at its next tick.
// [RQ-VST-023, RQ-VST-024, ADR-VST-001 (DEC-VST-006)]

#include <atomic>
#include <cstddef>
#include <functional>
#include <vector>

namespace xplorer::app
{
    class HostMailbox
    {
    public:
        explicit HostMailbox(std::size_t slotCount) : _slots(slotCount) {}

        /// Neither locks, allocates nor waits. A value not yet taken is
        /// replaced, as a knob does between two ticks.
        void put(std::size_t index, int value) noexcept;

        /// Gives each changed value to `take`, in the order of the slots. A
        /// value refused by `take` (false) stays for the next call.
        void takeAll(const std::function<bool(std::size_t index, int value)>& take);

    private:
        struct Slot
        {
            std::atomic<int> value{0};
            std::atomic<bool> isChanged{false};
        };
        static_assert(std::atomic<int>::is_always_lock_free && std::atomic<bool>::is_always_lock_free);

        std::vector<Slot> _slots;
    };
}
