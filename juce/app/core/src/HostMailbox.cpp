// [RQ-VST-023, RQ-VST-024, ADR-VST-001 (DEC-VST-006)]
#include "xplorer/app/HostMailbox.hpp"

namespace xplorer::app
{
    // The value first: a reader that sees the flag then sees this value, or a
    // later one. [RQ-VST-023]
    void HostMailbox::put(std::size_t index, int value) noexcept
    {
        _slots[index].value.store(value, std::memory_order_relaxed);
        _slots[index].isChanged.store(true, std::memory_order_release);
    }

    // The flag is lowered before the value is read, so a value put meanwhile is
    // taken now or at the next call, never lost. [RQ-VST-024]
    void HostMailbox::takeAll(const std::function<bool(std::size_t index, int value)>& take)
    {
        for (std::size_t index = 0; index < _slots.size(); ++index)
        {
            auto& slot = _slots[index];
            if (slot.isChanged.exchange(false, std::memory_order_acquire)
                && !take(index, slot.value.load(std::memory_order_relaxed)))
            {
                slot.isChanged.store(true, std::memory_order_release);
            }
        }
    }
}
