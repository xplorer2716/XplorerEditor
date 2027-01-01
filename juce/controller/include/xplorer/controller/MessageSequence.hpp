#pragma once

// Messages that leave together: nothing of the transmit queue comes between
// them. Rides the queue as one entry, like the full patch does.
// [RQ-MLT-010, RQ-MLT-022, ADR-MLT-001 (DEC-MLT-006)]

#include "midiapp/model/AbstractParameter.hpp"

#include <memory>
#include <utility>
#include <vector>

namespace xplorer::controller
{
    class MessageSequence final : public midiapp::model::AbstractParameter
    {
    public:
        struct Step
        {
            common::midi::MidiMessage message;
            int delayAfter = 0; ///< in ms, before the next message of any kind
        };

        /// @param steps at least one
        explicit MessageSequence(std::vector<Step> steps)
            : AbstractParameter("MessageSequence", 0, 1, 1, steps.front().message), _steps(std::move(steps))
        {
            initializeValue(0);
        }

        [[nodiscard]] const std::vector<Step>& steps() const { return _steps; }

        [[nodiscard]] std::unique_ptr<AbstractParameter> clone() const override
        {
            return std::unique_ptr<AbstractParameter>(new MessageSequence(*this));
        }

    private:
        MessageSequence(const MessageSequence& other) = default;

        void updateMessageFromValue() override {/* a sequence has no value */}

        std::vector<Step> _steps;
    };
}
