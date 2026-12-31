#pragma once

// The parameters as the host sees them, and the exchange of their values with
// the model in both directions. Adapted from HostParameters of SuperJX, same
// owner and licence. [RQ-VST-004..008, ADR-VST-001 (DEC-VST-004..007)]

#include "xplorer/app/HostMailbox.hpp"
#include "xplorer/app/HostParameterList.hpp"
#include "xplorer/controller/XpanderController.hpp"

#include <juce_audio_processors/juce_audio_processors.h>

#include <array>
#include <deque>
#include <functional>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

namespace xplorer::app
{
    class HostParameters final : private juce::Timer
    {
    public:
        /// Adds the parameters to `processor`. `whenModified` is called for a
        /// change of the sound that no host parameter tells.
        HostParameters(juce::AudioProcessor& processor, controller::XpanderController& controller,
                       std::function<void()> whenModified);
        ~HostParameters() override;

        [[nodiscard]] juce::RangedAudioParameter& hosted(std::size_t index) { return *_slots[index].hosted; }
        [[nodiscard]] const std::vector<HostParameterDescription>& descriptions() const { return _descriptions; }

        /// Puts the changes of the host in the model, thus in the transmit
        /// queue. On the sending thread, at each tick. [RQ-VST-024]
        void applyHostChanges();
        /// Gives the host what the user or the synth has changed since the last
        /// call. On the message thread. [RQ-VST-007]
        void reportModelChanges();

        /// Takes the whole model as known by the host, which reads the values
        /// itself after it has given a project back. [RQ-VST-009]
        void adoptModel();

        /// How many values given to the host can still come back. [RQ-VST-034]
        [[nodiscard]] std::size_t keptValues(std::size_t index)
        {
            const std::lock_guard lock(_mutex);
            return _slots[index].given.size();
        }

    private:
        /// A value given to the host, which can bring it back a little later.
        struct Given
        {
            int value = 0;
            juce::uint32 at = 0;
        };
        struct Slot
        {
            juce::RangedAudioParameter* hosted = nullptr; // owned by the processor
            const midiapp::model::AbstractParameter* parameter = nullptr;
            int value = 0; ///< the last one that both sides know
            std::deque<Given> given;
            juce::uint32 movedAt = 0;
            bool isInGesture = false; ///< message thread only
        };
        /// What a project holds besides the parameters. [RQ-VST-007]
        struct Structure
        {
            struct Line
            {
                int source = 0;
                int destination = 0;
                int quantize = 0;
                bool operator==(const Line&) const = default;
            };
            std::string name;
            int program = 0;
            std::array<Line, model::constants::MODENTRIES_COUNT> lines{};
            bool operator==(const Structure&) const = default;
        };

        void timerCallback() override { reportModelChanges(); }
        [[nodiscard]] int modelValue(std::size_t index) const;
        [[nodiscard]] Structure structure() const;
        [[nodiscard]] static bool takeEcho(Slot& slot, int value);
        static void forgetOldValues(Slot& slot, juce::uint32 now);
        void give(Slot& slot, int value, juce::uint32 now);

        controller::XpanderController& _controller;
        std::function<void()> _whenModified;
        const std::vector<HostParameterDescription> _descriptions = hostParameterList();
        HostMailbox _mailbox{_descriptions.size()};
        std::mutex _mutex; // protects the slots; never taken by the audio thread
        std::vector<Slot> _slots;
        std::optional<Structure> _structure;
    };
}
