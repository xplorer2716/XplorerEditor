#include <catch2/catch_test_macros.hpp>

#include "xplorer/app/Session.hpp"

#include "common/midi/MockMidiBackend.hpp"

#include <functional>
#include <utility>
#include <vector>

// The session outlives the window that shows it. [RQ-VST-003, ADR-VST-001 (DEC-VST-001)]

using namespace xplorer;
using common::midi::MockMidiBackend;

namespace
{
    constexpr auto SYNTH_IN = "Synth In";
    constexpr auto SYNTH_OUT = "Synth Out";

    /// Keeps the posted events until the test delivers them, as a message loop does.
    class PendingDispatcher final : public midiapp::controller::EventDispatcher
    {
    public:
        void post(std::function<void()> action) override { _actions.push_back(std::move(action)); }
        void deliver()
        {
            for (const auto& action : std::exchange(_actions, {}))
            {
                action();
            }
        }
        [[nodiscard]] bool isEmpty() const { return _actions.empty(); }

    private:
        std::vector<std::function<void()>> _actions;
    };

    struct CountingWindow final : app::SessionListener
    {
        void onParameterChanged(const std::string&, int) override { ++parameters; }
        void onFullToneChanged() override { ++tones; }
        void onPageChanged(const controller::PageChangeEvent&) override {}
        void onModulationEntryChanged(const controller::ModulationEntryChangeEvent&) override {}
        void onAllDataDumpProgression(const controller::AllDataDumpProgressionEvent&) override {}
        void onMidiActivity(controller::EnumMidiDevice) override {}
        void onBusyChanged(bool) override {}
        void onNotice(const std::string&) override {}
        void onSendingProgress(int, int) override {}
        void onProjectSoundDiffers(int) override {}
        int parameters = 0;
        int tones = 0;
    };

    struct Fixture
    {
        Fixture()
        {
            auto ports = std::make_unique<MockMidiBackend>();
            backend = ports.get();
            backend->addInputDevice(SYNTH_IN);
            backend->addOutputDevice(SYNTH_OUT);
            auto service = std::make_unique<settings::InMemorySettingsService>();
            auto chosen = service->allUsersSettings();
            chosen.midiConfig.synthInputDeviceName = SYNTH_IN;
            chosen.midiConfig.synthOutputDeviceName = SYNTH_OUT;
            chosen.midiConfig.smartAllNotesOff = true;
            service->saveSettings(chosen);
            session = std::make_unique<app::Session>(std::move(ports), std::move(service), dispatcher, "TEST");
        }

        std::shared_ptr<PendingDispatcher> dispatcher = std::make_shared<PendingDispatcher>();
        MockMidiBackend* backend = nullptr;
        std::unique_ptr<app::Session> session;
    };
}

SCENARIO("A session keeps its ports when its window goes", "[RQ-VST-003]")
{
    GIVEN("a started session shown by a window")
    {
        Fixture f;
        CountingWindow window;
        f.session->setListener(&window);
        CHECK(f.backend->openOutputPortCount(SYNTH_OUT) == 0);
        f.session->start();
        REQUIRE(f.backend->openOutputPortCount(SYNTH_OUT) == 1);
        REQUIRE(f.backend->openInputPortCount(SYNTH_IN) == 1);

        WHEN("the window goes and another one comes")
        {
            f.session->controller().setParameter("VCF_FREQ", 42);
            f.session->setListener(nullptr);
            CountingWindow second;
            f.session->setListener(&second);

            THEN("the ports stayed open, the controller runs and the sound is the same")
            {
                CHECK(f.backend->openOutputPortCount(SYNTH_OUT) == 1);
                CHECK(f.backend->openInputPortCount(SYNTH_IN) == 1);
                CHECK(f.session->controller().isRunning());
                CHECK(f.session->controller().getParameter("VCF_FREQ")->value() == 42);
            }
            f.session->setListener(nullptr);
        }

        WHEN("it stops twice")
        {
            f.backend->clearSentMessages();
            f.session->stop();
            const auto afterFirst = f.backend->sentMessages(SYNTH_OUT).size();
            f.session->stop();

            THEN("the notes are ended once")
            {
                CHECK(afterFirst > 0);
                CHECK(f.backend->sentMessages(SYNTH_OUT).size() == afterFirst);
            }
        }
    }
}

SCENARIO("An event posted before the window goes finds nobody", "[RQ-VST-003]")
{
    GIVEN("a session with an event waiting for its window")
    {
        Fixture f;
        CountingWindow window;
        f.session->setListener(&window);
        f.session->start();
        f.dispatcher->deliver();
        f.session->controller().randomizeTone({});
        REQUIRE_FALSE(f.dispatcher->isEmpty());
        const int tonesBefore = window.tones;

        WHEN("the window is still there")
        {
            f.dispatcher->deliver();
            THEN("it is informed") { CHECK(window.tones == tonesBefore + 1); }
        }
        WHEN("the window has gone")
        {
            f.session->setListener(nullptr);
            f.dispatcher->deliver();
            THEN("it is not called") { CHECK(window.tones == tonesBefore); }
        }
        WHEN("the whole session has gone")
        {
            f.session.reset();
            f.dispatcher->deliver();
            THEN("it is not called") { CHECK(window.tones == tonesBefore); }
        }
    }
}
