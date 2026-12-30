#include <catch2/catch_test_macros.hpp>

#include "xplorer/app/Session.hpp"

#include "../support/SimulatedXpander.hpp"
#include "common/midi/MockMidiBackend.hpp"

#include <chrono>
#include <mutex>
#include <thread>
#include <utility>

// The commands that wait for the synth leave the thread of the host free, and
// send what the application sends. [RQ-VST-012, RQ-VST-025, ADR-VST-001 (DEC-VST-009)]

using namespace xplorer;
using namespace std::chrono_literals;
using Clock = std::chrono::steady_clock;

namespace
{
    constexpr auto SYNTH_OUT = "Synth Out";

    /// A message loop: posted from any thread, delivered on that of the test.
    class MessageLoop final : public midiapp::controller::EventDispatcher
    {
    public:
        void post(std::function<void()> action) override
        {
            const std::lock_guard lock(_mutex);
            _actions.push_back(std::move(action));
        }
        void deliver()
        {
            std::vector<std::function<void()>> actions;
            {
                const std::lock_guard lock(_mutex);
                actions = std::exchange(_actions, {});
            }
            for (const auto& action : actions)
            {
                action();
            }
        }
        void deliverUntilIdle(const app::Session& session)
        {
            constexpr int ATTEMPTS = 10000;
            for (int i = 0; i < ATTEMPTS && session.isBusy(); ++i)
            {
                deliver();
                std::this_thread::sleep_for(1ms);
            }
            deliver();
        }

    private:
        std::mutex _mutex;
        std::vector<std::function<void()>> _actions;
    };

    struct Fixture
    {
        explicit Fixture(app::Product product)
        {
            auto ports = std::make_unique<common::midi::MockMidiBackend>();
            backend = ports.get();
            backend->addOutputDevice(SYNTH_OUT);
            auto service = std::make_unique<settings::InMemorySettingsService>();
            auto chosen = service->allUsersSettings();
            chosen.midiConfig.synthOutputDeviceName = SYNTH_OUT;
            chosen.midiConfig.smartAllNotesOff = false;
            chosen.midiConfig.sysexTransmitDelay = 1;
            service->saveSettings(chosen);
            session = std::make_unique<app::Session>(std::move(ports), std::move(service), loop, "TEST", product);
            session->start();
        }
        [[nodiscard]] std::vector<std::vector<std::uint8_t>> sent() const
        {
            std::vector<std::vector<std::uint8_t>> all;
            for (const auto& message : backend->sentMessages(SYNTH_OUT))
            {
                const auto bytes = message.bytes();
                all.emplace_back(bytes.begin(), bytes.end());
            }
            return all;
        }

        /// Until the queue has been sent, however slow the computer.
        void waitUntilSilent() const
        {
            constexpr auto SILENCE = 400ms;
            for (auto before = sent().size();; before = sent().size())
            {
                std::this_thread::sleep_for(SILENCE);
                if (sent().size() == before)
                {
                    return;
                }
            }
        }

        std::shared_ptr<MessageLoop> loop = std::make_shared<MessageLoop>();
        common::midi::MockMidiBackend* backend = nullptr;
        std::unique_ptr<app::Session> session;
    };

    /// The commands of the window that wait for the synth.
    std::vector<std::function<void(controller::XpanderController&)>> commands()
    {
        using controller::XpanderController;
        return {[](XpanderController& c) { c.increaseCurrentProgramNumber(); },
                [](XpanderController& c) { c.sendProgramChangeAndGetSinglePatchFromSynth(7); },
                [](XpanderController& c) { c.randomizeTone({.excludedParameters = {}, .humanizeRatio = {}, .seed = 3U}); },
                [](XpanderController& c) { c.setToneName("ORDER"); },
                [](XpanderController& c) { c.storeSinglePatchToSynth(9); },
                [](XpanderController& c) { c.decreaseCurrentProgramNumber(); }};
    }
}

SCENARIO("The commands of a plugin return at once and send the messages of the application", "[RQ-VST-025]")
{
    GIVEN("the application and the plugin")
    {
        Fixture application(app::Product::Application);
        Fixture plugin(app::Product::Plugin);
        application.backend->clearSentMessages();

        WHEN("both run the same commands")
        {
            constexpr auto LIMIT = 50ms;
            bool isEachFast = true;
            for (const auto& command : commands())
            {
                application.session->run([&] { command(application.session->controller()); });
                const auto before = Clock::now();
                plugin.session->run([&plugin, command] { command(plugin.session->controller()); });
                isEachFast = isEachFast && Clock::now() - before < LIMIT;
            }
            CHECK(plugin.session->isBusy());
            CHECK_FALSE(application.session->isBusy());
            plugin.loop->deliverUntilIdle(*plugin.session);

            THEN("no call of the plugin waits and the messages are the same, in the same order")
            {
                CHECK(isEachFast);
                CHECK(plugin.sent() == application.sent());
            }
        }
    }
}

SCENARIO("A plugin starts without a word to the synth", "[RQ-VST-012]")
{
    GIVEN("a plugin whose output is open")
    {
        const Fixture plugin(app::Product::Plugin);
        WHEN("it has started")
        {
            std::this_thread::sleep_for(100ms);
            THEN("nothing was sent") { CHECK(plugin.sent().empty()); }
        }
    }
}

SCENARIO("Matrix edits between commands keep the synth and its image equal", "[RQ-VST-025][RQ-VST-028]")
{
    GIVEN("a plugin")
    {
        Fixture plugin(app::Product::Plugin);
        auto& editor = plugin.session->controller();

        WHEN("edits follow each command as soon as the session is idle")
        {
            for (const auto& command : {commands()[2], commands()[3], commands()[2]})
            {
                plugin.session->run([&] { command(editor); });
                plugin.loop->deliverUntilIdle(*plugin.session);
                editor.changeModulationSource(27, 0, 0, static_cast<int>(editor.getModulationEntryByNumber(4).destination), 4);
                editor.changeModulationSource(5, -12, 1, static_cast<int>(editor.getModulationEntryByNumber(4).destination), 4);
                editor.changeModulationSourceAmount(static_cast<int>(editor.getModulationEntryByNumber(6).source), 33,
                                                    static_cast<int>(editor.getModulationEntryByNumber(6).destination), 6);
                plugin.waitUntilSilent();
            }

            THEN("both matrices are equal")
            {
                testing::SimulatedXpander synth;
                for (const auto& bytes : plugin.sent())
                {
                    synth.receive(bytes);
                }
                CHECK(synth.commandsWithoutSource() == 0);
                CHECK((synth.matrix() == testing::SimulatedXpander::imageOf(editor)));
            }
        }
    }
}

SCENARIO("A failed command gives its reason, and its session can go meanwhile", "[RQ-VST-025]")
{
    GIVEN("a plugin")
    {
        Fixture plugin(app::Product::Plugin);
        std::string reason;
        const auto fail = [] { throw std::runtime_error("no such file"); };

        WHEN("a command fails")
        {
            plugin.session->run(fail, [&](const std::string& text) { reason = text; });
            bool isIdleSeen = false;
            plugin.session->whenIdle([&] { isIdleSeen = true; });
            plugin.loop->deliverUntilIdle(*plugin.session);
            THEN("the reason is given and the session is idle")
            {
                CHECK(reason == "no such file");
                CHECK(isIdleSeen);
            }
        }
        WHEN("the session goes before the answer")
        {
            plugin.session->run(fail, [&](const std::string& text) { reason = text; });
            plugin.session.reset();
            plugin.loop->deliver();
            THEN("nobody is told") { CHECK(reason.empty()); }
        }
    }
}
