#include <catch2/catch_test_macros.hpp>

#include "common/midi/SerializedOutputPort.hpp"

#include <atomic>
#include <thread>

// One message at a time on an output without protection of its own.
// [RQ-VST-033, ADR-VST-002 (DEC-VST-019)]

using namespace common::midi;

SCENARIO("Two threads send whole messages on one output", "[RQ-VST-033]")
{
    GIVEN("an output that notices a message sent during another")
    {
        struct Watch
        {
            std::atomic<int> sending{0};
            std::atomic<int> mixed{0};
            std::atomic<int> sent{0};
        } watch;
        struct Output final : MidiOutputPort
        {
            explicit Output(Watch& shared) : watch(shared) {}
            [[nodiscard]] std::string deviceName() const override { return "Synth"; }
            void send(const MidiMessage&) override
            {
                if (watch.sending.fetch_add(1) != 0)
                {
                    ++watch.mixed;
                }
                std::this_thread::yield();
                --watch.sending;
                ++watch.sent;
            }
            Watch& watch;
        };
        SerializedOutputPort port(std::make_unique<Output>(watch));
        CHECK(port.deviceName() == "Synth");

        WHEN("each sends 1000 messages")
        {
            constexpr int COUNT = 1000;
            const auto sendAll = [&port](const MidiMessage& message)
            {
                for (int i = 0; i < COUNT; ++i)
                {
                    port.send(message);
                }
            };
            {
                const std::jthread notes(sendAll, MidiMessage::channelMessage(ChannelCommand::NoteOn, 0, 60, 100));
                const std::jthread sysex(sendAll, MidiMessage::sysEx(std::vector<std::uint8_t>{0xF0, 0x10, 0xF7}));
            }
            THEN("all are sent and none during another")
            {
                CHECK(watch.sent == 2 * COUNT);
                CHECK(watch.mixed == 0);
            }
        }
    }
}
