#include <catch2/catch_test_macros.hpp>

#include "xplorer/app/HostPlaying.hpp"

#include <chrono>
#include <mutex>
#include <vector>

// [RQ-VST-016, RQ-VST-017, ADR-VST-001 (DEC-VST-006)]

using namespace xplorer::app;
using namespace std::chrono_literals;

namespace
{
    constexpr std::uint8_t NOTE_OFF = 0x80;
    constexpr std::uint8_t NOTE_ON = 0x90;
    constexpr std::uint8_t CONTROLLER = 0xB0;
    constexpr PlayedMessage FIRST{NOTE_ON, 60, 100};
    constexpr PlayedMessage SECOND{NOTE_ON, 64, 100};
    constexpr PlayedMessage PEDAL{CONTROLLER, 64, 127};

    struct Synth
    {
        void receive(const PlayedMessage& message)
        {
            const std::lock_guard lock(mutex);
            received.push_back(message);
        }
        std::vector<PlayedMessage> all()
        {
            const std::lock_guard lock(mutex);
            return received;
        }
        bool waitFor(std::size_t count)
        {
            constexpr int ATTEMPTS = 2000;
            for (int i = 0; i < ATTEMPTS && all().size() < count; ++i)
            {
                std::this_thread::sleep_for(1ms);
            }
            return all().size() == count;
        }
        std::mutex mutex;
        std::vector<PlayedMessage> received;
    };
}

SCENARIO("The playing of the host reaches the synth in order", "[RQ-VST-016]")
{
    GIVEN("a host that plays")
    {
        Synth synth;
        HostPlaying playing([&](const PlayedMessage& message) { synth.receive(message); });
        WHEN("it plays two notes and a pedal")
        {
            for (const auto& message : {FIRST, SECOND, PEDAL})
            {
                playing.put(message);
            }
            THEN("the synth gets them unchanged")
            {
                CHECK(synth.waitFor(3));
                CHECK((synth.all() == std::vector{FIRST, SECOND, PEDAL}));
            }
        }
    }
}

SCENARIO("The held notes end before the output changes or goes", "[RQ-VST-017]")
{
    GIVEN("one note held, one ended, and the pedal down")
    {
        Synth synth;
        auto playing = std::make_unique<HostPlaying>([&](const PlayedMessage& message) { synth.receive(message); });
        for (const auto& message : {FIRST, SECOND, PlayedMessage{NOTE_ON, 64, 0}, PEDAL})
        {
            playing->put(message);
        }
        const std::vector<PlayedMessage> expected{FIRST, SECOND, {NOTE_ON, 64, 0}, PEDAL, {NOTE_OFF, 60, 0}, {CONTROLLER, 64, 0}};

        WHEN("the output changes")
        {
            std::vector<PlayedMessage> atChange;
            playing->change([&] { atChange = synth.all(); });
            THEN("the note and the pedal were ended before") { CHECK((atChange == expected)); }
        }
        WHEN("the plugin goes")
        {
            CHECK(synth.waitFor(4));
            playing.reset();
            THEN("they are ended too") { CHECK((synth.all() == expected)); }
        }
    }
}

SCENARIO("A line that overflows leaves no note held", "[RQ-VST-017]")
{
    GIVEN("a synth that cannot follow")
    {
        Synth synth;
        HostPlaying playing([&](const PlayedMessage& message) { synth.receive(message); });
        WHEN("more messages come than the line can hold")
        {
            playing.change(
                [&]
                {
                    for (std::size_t i = 0; i < HostPlaying::CAPACITY + 10; ++i)
                    {
                        playing.put(FIRST);
                    }
                });
            THEN("as many ends as notes are sent") { CHECK(synth.waitFor(HostPlaying::CAPACITY * 2)); }
        }
    }
}
