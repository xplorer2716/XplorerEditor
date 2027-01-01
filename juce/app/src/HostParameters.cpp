// [RQ-VST-004..008, ADR-VST-001 (DEC-VST-004..007)]
#include "HostParameters.hpp"

#include "xpl/util/EnumUtils.hpp"

#include <algorithm>
#include <memory>
#include <utility>

namespace xplorer::app
{
    namespace
    {
        // Version of the plugin in which these parameters came. Only the Audio
        // Unit format reads it, but it cannot be corrected afterwards.
        constexpr int FIRST_VERSION = 1;
        constexpr int REPORTS_PER_SECOND = 30;
        /// Time during which the host can give back a value it was given.
        constexpr juce::uint32 ECHO_MILLISECONDS = 1000;
        /// A movement ends when its value has not changed for this time.
        constexpr juce::uint32 GESTURE_END_MILLISECONDS = 400;

        /// The present thread is giving a value to the host, which is then not a
        /// change made by the host. [RQ-VST-007]
        bool& isGiving()
        {
            static thread_local bool isGivingNow = false;
            return isGivingNow;
        }

        /// Told of a new value, on the thread of the host. [RQ-VST-023]
        using Moved = std::function<void(int)>;

        juce::ParameterID identifierOf(const HostParameterDescription& description)
        {
            return {juce::String(description.identifier), FIRST_VERSION};
        }

        /// [RQ-VST-004]
        class NumberParameter final : public juce::AudioParameterInt
        {
        public:
            NumberParameter(const HostParameterDescription& description, Moved moved)
                : AudioParameterInt(identifierOf(description), juce::String(description.name), description.minimum,
                                    description.maximum, description.initial),
                  _moved(std::move(moved))
            {
            }

        private:
            void valueChanged(int value) override { _moved(value); }
            const Moved _moved;
        };

        /// [RQ-VST-004]
        class LabelledParameter final : public juce::AudioParameterChoice
        {
        public:
            LabelledParameter(const HostParameterDescription& description, const juce::StringArray& labels, Moved moved)
                : AudioParameterChoice(identifierOf(description), juce::String(description.name), labels,
                                       description.initial),
                  _moved(std::move(moved))
            {
            }

        private:
            void valueChanged(int value) override { _moved(value); }
            const Moved _moved;
        };

        /// [RQ-VST-004]
        std::unique_ptr<juce::RangedAudioParameter> makeHosted(const HostParameterDescription& description, Moved moved)
        {
            if (description.labels.empty())
            {
                return std::make_unique<NumberParameter>(description, std::move(moved));
            }
            juce::StringArray labels;
            for (const auto& label : description.labels)
            {
                labels.add(juce::String(label));
            }
            return std::make_unique<LabelledParameter>(description, labels, std::move(moved));
        }
    }

    // [RQ-VST-004, RQ-VST-023]
    HostParameters::HostParameters(juce::AudioProcessor& processor, controller::XpanderController& controller,
                                   std::function<void()> whenModified)
        : _controller(controller), _whenModified(std::move(whenModified)), _slots(_descriptions.size())
    {
        for (std::size_t index = 0; index < _slots.size(); ++index)
        {
            auto hosted = makeHosted(_descriptions[index],
                                     [this, index](int value)
                                     {
                                         if (!isGiving())
                                         {
                                             _mailbox.put(index, value);
                                         }
                                     });
            _slots[index].hosted = hosted.get();
            _slots[index].parameter = _controller.getParameter(_descriptions[index].identifier);
            _slots[index].value = _descriptions[index].initial;
            processor.addParameter(hosted.release());
        }
        startTimerHz(REPORTS_PER_SECOND);
    }

    // [RQ-VST-007]
    HostParameters::~HostParameters()
    {
        stopTimer();
    }

    // The lock is held while the model changes, so that a report never sees a
    // value of the host as a change of the user. [RQ-VST-004, RQ-VST-024]
    void HostParameters::applyHostChanges()
    {
        _mailbox.takeAll(
            [this](std::size_t index, int value)
            {
                const std::lock_guard lock(_mutex);
                auto& slot = _slots[index];
                if (takeEcho(slot, value))
                {
                    return true;
                }
                const auto& description = _descriptions[index];
                const bool isApplied = description.matrixLine > 0
                                           ? _controller.automateModulationAmount(description.matrixLine, value)
                                           : _controller.automateParameter(description.identifier, value);
                if (isApplied)
                {
                    slot.value = value;
                }
                return isApplied;
            });
    }

    // [RQ-VST-034]
    void HostParameters::forgetOldValues(Slot& slot, juce::uint32 now)
    {
        std::erase_if(slot.given, [now](const Given& given) { return now - given.at > ECHO_MILLISECONDS; });
    }

    // The values given before the one that comes back will not come any more, and
    // none does once the host has given a value of its own. [RQ-VST-007, RQ-VST-034]
    bool HostParameters::takeEcho(Slot& slot, int value)
    {
        forgetOldValues(slot, juce::Time::getMillisecondCounter());
        const auto found = std::ranges::find(slot.given, value, &Given::value);
        if (found == slot.given.end())
        {
            slot.given.clear();
            return false;
        }
        slot.given.erase(slot.given.begin(), found + 1);
        return true;
    }

    // [RQ-VST-007, RQ-VST-008]
    int HostParameters::modelValue(std::size_t index) const
    {
        const int line = _descriptions[index].matrixLine;
        return line > 0 ? _controller.getModulationEntryByNumber(line).amount() : _slots[index].parameter->value();
    }

    // [RQ-VST-007]
    HostParameters::Structure HostParameters::structure() const
    {
        Structure found{_controller.toneName(), _controller.currentProgramNumber(), {}};
        for (std::size_t row = 0; row < found.lines.size(); ++row)
        {
            const auto& entry = _controller.getModulationEntryByNumber(static_cast<int>(row) + 1);
            found.lines[row] = {xpl::util::toUnderlying(entry.source), xpl::util::toUnderlying(entry.destination), entry.quantize()};
        }
        return found;
    }

    // Compared with the model rather than told by each edit: a knob, a page
    // pasted, a file and the synth all end there. A matrix line without a source
    // has no amount to tell. [RQ-VST-007]
    void HostParameters::reportModelChanges()
    {
        const auto now = juce::Time::getMillisecondCounter();
        std::vector<std::pair<std::size_t, int>> changes;
        {
            const std::lock_guard lock(_mutex);
            for (auto& slot : _slots)
            {
                forgetOldValues(slot, now);
            }
            if (!_controller.acceptsEdits())
            {
                return;
            }
            for (std::size_t index = 0; index < _slots.size(); ++index)
            {
                if (const int value = modelValue(index); value != _slots[index].value)
                {
                    const int line = _descriptions[index].matrixLine;
                    if (line == 0
                        || _controller.getModulationEntryByNumber(line).source
                               != model::EnumModulationSourcesModMatrix::NONE)
                    {
                        changes.emplace_back(index, value);
                    }
                }
            }
            if (!_controller.acceptsEdits())
            {
                return; // half a patch: read again at the next call
            }
            for (const auto& [index, value] : changes)
            {
                _slots[index].value = value;
                _slots[index].given.push_back({value, now});
            }
        }
        for (const auto& [index, value] : changes)
        {
            give(_slots[index], value, now);
        }
        for (auto& slot : _slots)
        {
            if (slot.isInGesture && now - slot.movedAt > GESTURE_END_MILLISECONDS)
            {
                slot.isInGesture = false;
                slot.hosted->endChangeGesture();
            }
        }
        if (auto present = structure(); _structure != present)
        {
            const bool isFirst = !_structure.has_value();
            _structure = std::move(present);
            if (!isFirst && _whenModified)
            {
                _whenModified();
            }
        }
    }

    // [RQ-VST-009]
    void HostParameters::adoptModel()
    {
        const juce::ScopedValueSetter<bool> giving(isGiving(), true);
        for (std::size_t index = 0; index < _slots.size(); ++index)
        {
            auto& slot = _slots[index];
            int value = 0;
            {
                const std::lock_guard lock(_mutex);
                value = modelValue(index);
                slot.value = value;
                slot.given.clear();
            }
            slot.hosted->setValue(slot.hosted->convertTo0to1(static_cast<float>(value)));
        }
        _structure = structure();
    }

    // One gesture for a whole movement, as a host records it. Without the lock:
    // the host is called. [RQ-VST-007]
    void HostParameters::give(Slot& slot, int value, juce::uint32 now)
    {
        if (!std::exchange(slot.isInGesture, true))
        {
            slot.hosted->beginChangeGesture();
        }
        slot.movedAt = now;
        const juce::ScopedValueSetter<bool> giving(isGiving(), true);
        slot.hosted->setValueNotifyingHost(slot.hosted->convertTo0to1(static_cast<float>(value)));
    }
}
