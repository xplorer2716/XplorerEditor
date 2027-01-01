#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators_range.hpp>

#include "xplorer/app/HostMailbox.hpp"
#include "xplorer/controller/XpanderController.hpp"

#include "../support/SimulatedXpander.hpp"
#include "common/midi/MidiPorts.hpp"

#include <atomic>
#include <chrono>
#include <mutex>
#include <random>
#include <thread>

// Host automation goes through the transmit queue without disturbing it.
// [RQ-VST-008, RQ-VST-024, RQ-VST-028, ADR-VST-001 (DEC-VST-005, DEC-VST-007)]

using namespace xplorer;
using namespace std::chrono_literals;
using Clock = std::chrono::steady_clock;

namespace
{
    constexpr auto SYNTH_OUT = "Synth Out";
    constexpr std::size_t CUTOFF_SLOT = 0;
    constexpr std::size_t FIRST_AMOUNT_SLOT = 1;
    constexpr int AUTOMATED_AMOUNTS = 3;
    constexpr unsigned SEEDS = 4;
    constexpr std::size_t VALUE_INDEX = 9;
    constexpr std::uint8_t PARAMETER_EDIT = 0x0A;
    constexpr int NO_SOURCE = static_cast<int>(model::EnumModulationSourcesModMatrix::NONE);

    struct Sent
    {
        Clock::time_point when;
        std::vector<std::uint8_t> bytes;
    };

    /// One output that dates what it receives.
    class DatingBackend final : public common::midi::MidiBackend
    {
    public:
        [[nodiscard]] std::vector<std::string> inputDeviceNames() const override { return {}; }
        [[nodiscard]] std::vector<std::string> outputDeviceNames() const override { return {SYNTH_OUT}; }
        [[nodiscard]] std::unique_ptr<common::midi::MidiInputPort> openInput(const std::string&) override
        {
            return nullptr;
        }
        [[nodiscard]] std::unique_ptr<common::midi::MidiOutputPort> openOutput(const std::string&) override
        {
            return std::make_unique<Port>(*this);
        }
        [[nodiscard]] std::vector<Sent> sent() const
        {
            const std::lock_guard lock(_mutex);
            return _sent;
        }
        void clear()
        {
            const std::lock_guard lock(_mutex);
            _sent.clear();
        }

    private:
        class Port final : public common::midi::MidiOutputPort
        {
        public:
            explicit Port(DatingBackend& owner) : _owner(owner) {}
            [[nodiscard]] std::string deviceName() const override { return SYNTH_OUT; }
            void send(const common::midi::MidiMessage& message) override
            {
                const auto bytes = message.bytes();
                const std::lock_guard lock(_owner._mutex);
                _owner._sent.push_back({Clock::now(), {bytes.begin(), bytes.end()}});
            }

        private:
            DatingBackend& _owner;
        };
        mutable std::mutex _mutex;
        std::vector<Sent> _sent;
    };

    struct Fixture
    {
        explicit Fixture(int delayMilliseconds)
        {
            auto chosen = settingsService.allUsersSettings();
            chosen.midiConfig.smartAllNotesOff = false;
            settingsService.saveSettings(chosen);
            controller.setParameterTransmitDelay(delayMilliseconds);
            REQUIRE(controller.setSynthOutputDevice(SYNTH_OUT));
            controller.setTickHandler(
                [this]
                {
                    mailbox.takeAll(
                        [this](std::size_t slot, int value)
                        {
                            return slot == CUTOFF_SLOT
                                       ? controller.automateParameter("VCF_FREQ", value)
                                       : controller.automateModulationAmount(static_cast<int>(slot), value);
                        });
                });
            controller.start();
            backend.clear();
        }
        ~Fixture() { controller.stop(); }

        /// Until nothing has been sent for a while.
        void waitUntilSilent() const
        {
            constexpr auto SILENCE = 300ms;
            for (auto before = backend.sent().size();; before = backend.sent().size())
            {
                std::this_thread::sleep_for(SILENCE);
                if (backend.sent().size() == before)
                {
                    return;
                }
            }
        }
        [[nodiscard]] std::vector<int> cutoffsSent() const
        {
            std::vector<int> values;
            for (const auto& each : backend.sent())
            {
                if (each.bytes.size() > VALUE_INDEX && each.bytes[3] == PARAMETER_EDIT)
                {
                    values.push_back(each.bytes[VALUE_INDEX]);
                }
            }
            return values;
        }

        DatingBackend backend;
        settings::InMemorySettingsService settingsService;
        app::HostMailbox mailbox{FIRST_AMOUNT_SLOT + AUTOMATED_AMOUNTS};
        controller::XpanderController controller{backend, settingsService, nullptr, "TEST"};
    };

    /// One random edit of the matrix, as the panel makes it.
    void editMatrix(controller::XpanderController& editor, std::mt19937& random)
    {
        const auto pick = [&random](int first, int last)
        { return std::uniform_int_distribution<int>(first, last)(random); };
        constexpr int LAST_DESTINATION = 3; // few of them, so that sources share one
        constexpr int LAST_SOURCE = 20;
        const int number = pick(1, model::constants::MODENTRIES_COUNT);
        const auto entry = editor.getModulationEntryByNumber(number);
        const int source = static_cast<int>(entry.source);
        const int destination = static_cast<int>(entry.destination);
        const int newDestination = pick(0, LAST_DESTINATION);
        switch (pick(0, 4))
        {
            case 0:
            case 1:
                if (source != NO_SOURCE || !editor.isMaxSourceCountForDestinationReached(entry.destination))
                {
                    editor.changeModulationSource(pick(0, 4) == 0 ? NO_SOURCE : pick(0, LAST_SOURCE), entry.amount(),
                                                  entry.quantize(), destination, number);
                }
                break;
            case 2:
                if (newDestination != destination
                    && !editor.isMaxSourceCountForDestinationReached(
                        static_cast<model::EnumModulationDestinations>(newDestination)))
                {
                    editor.changeModulationDestination(source, entry.amount(), entry.quantize(), destination,
                                                       newDestination, number);
                }
                break;
            case 3:
                editor.changeModulationSourceAmount(source, pick(-63, 63), destination, number);
                break;
            default:
                editor.changeModulationSourceQuantize(source, destination, pick(0, 1), number);
                break;
        }
    }
}

SCENARIO("The matrix of the synth equals its image after edits during automation", "[RQ-VST-028]")
{
    GIVEN("a host that automates the cutoff and matrix amounts")
    {
        constexpr int EDITS = 120;
        const auto seed = GENERATE(range(0U, SEEDS));
        CAPTURE(seed);
        Fixture f(0); // as fast as possible: only the order matters here
        std::atomic isPlaying{true};
        std::jthread host(
            [&]
            {
                for (int step = 0; isPlaying; ++step)
                {
                    f.mailbox.put(CUTOFF_SLOT, step % 127);
                    for (int line = 1; line <= AUTOMATED_AMOUNTS; ++line)
                    {
                        f.mailbox.put(static_cast<std::size_t>(line), (step * 3 + line * 11) % 127 - 63);
                    }
                    std::this_thread::sleep_for(1ms);
                }
            });

        WHEN("the user edits the matrix at random")
        {
            std::mt19937 random(seed);
            for (int edit = 0; edit < EDITS; ++edit)
            {
                editMatrix(f.controller, random);
                std::this_thread::sleep_for(1ms);
            }
            isPlaying = false;
            host.join();
            f.waitUntilSilent();

            THEN("the simulated synth holds the image of the editor")
            {
                testing::SimulatedXpander synth;
                for (const auto& each : f.backend.sent())
                {
                    synth.receive(each.bytes);
                }
                CHECK(synth.commandsWithoutSource() == 0);
                CHECK_FALSE(synth.matrix().empty());
                CHECK((synth.matrix() == testing::SimulatedXpander::imageOf(f.controller)));
            }
        }
        isPlaying = false;
    }
}

SCENARIO("An automated movement keeps its increments and the transmit delay", "[RQ-VST-024]")
{
    GIVEN("a transmit delay of 20 ms")
    {
        constexpr auto DELAY = 20ms;
        constexpr int ATTEMPTS = 2000;
        Fixture f(static_cast<int>(DELAY.count()));

        WHEN("the host moves the cutoff from 20 to 40, each value lasting longer than a tick")
        {
            std::vector<int> expected;
            for (int value = 20; value <= 40; ++value)
            {
                f.mailbox.put(CUTOFF_SLOT, value);
                expected.push_back(value);
                for (int i = 0; i < ATTEMPTS && f.cutoffsSent().size() < expected.size(); ++i)
                {
                    std::this_thread::sleep_for(1ms);
                }
            }

            THEN("the synth receives each increment, no closer than the delay")
            {
                CHECK(f.cutoffsSent() == expected);
                const auto sent = f.backend.sent();
                for (std::size_t i = 1; i < sent.size(); ++i)
                {
                    CHECK((sent[i].when - sent[i - 1].when >= DELAY - 1ms));
                }
            }
        }
    }
}

SCENARIO("A matrix line without a source ignores its automation", "[RQ-VST-008]")
{
    GIVEN("an empty matrix")
    {
        Fixture f(0);

        WHEN("the host changes the amount of line 1")
        {
            f.mailbox.put(FIRST_AMOUNT_SLOT, 30);
            f.waitUntilSilent();

            THEN("nothing is sent") { CHECK(f.backend.sent().empty()); }
        }
    }
}

SCENARIO("A refused value stays in the mailbox", "[RQ-VST-023][RQ-VST-024]")
{
    GIVEN("two values for one slot")
    {
        app::HostMailbox mailbox(2);
        mailbox.put(1, 5);
        mailbox.put(1, 6);

        WHEN("the first reading refuses it")
        {
            std::vector<int> seen;
            const auto reading = [&](bool isTaken)
            {
                mailbox.takeAll(
                    [&](std::size_t, int value)
                    {
                        seen.push_back(value);
                        return isTaken;
                    });
            };
            reading(false);
            reading(true);
            reading(true);

            THEN("the last value is given again, then no more") { CHECK(seen == std::vector{6, 6}); }
        }
    }
}
