#include <catch2/catch_test_macros.hpp>

#include "PluginFixture.hpp"

#include "PluginWindow.hpp"

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <thread>

// A state that comes while the plugin is working.
// [RQ-VST-029, RQ-VST-030, ADR-VST-002 (DEC-VST-016, DEC-VST-017)]

using namespace xplorer;

namespace
{
    constexpr auto FIRST = "First";
    constexpr auto SECOND = "Second";
    constexpr int CUTOFF = 42;
    constexpr int PROGRAM = 17;

    /// Outputs on which a message takes a long time, as on a cable.
    class SlowBackend final : public common::midi::MidiBackend
    {
    public:
        struct Watch
        {
            std::atomic<bool> isSending{false};
            std::atomic<bool> wasClosedWhileSending{false};
        };
        std::shared_ptr<Watch> watch = std::make_shared<Watch>();

        [[nodiscard]] std::vector<std::string> inputDeviceNames() const override { return {}; }
        [[nodiscard]] std::vector<std::string> outputDeviceNames() const override { return {FIRST, SECOND}; }
        [[nodiscard]] std::unique_ptr<common::midi::MidiInputPort> openInput(const std::string&) override
        {
            return nullptr;
        }
        [[nodiscard]] std::unique_ptr<common::midi::MidiOutputPort> openOutput(const std::string& name) override
        {
            return name.empty() ? nullptr : std::make_unique<Output>(watch, name);
        }

    private:
        struct Output final : common::midi::MidiOutputPort
        {
            Output(std::shared_ptr<Watch> shared, std::string itsName) : watch(std::move(shared)), name(std::move(itsName))
            {
            }
            ~Output() override
            {
                if (watch->isSending)
                {
                    watch->wasClosedWhileSending = true;
                }
            }
            [[nodiscard]] std::string deviceName() const override { return name; }
            void send(const common::midi::MidiMessage&) override
            {
                const auto kept = watch; // the port may go meanwhile, which is the fault looked for
                kept->isSending = true;
                std::this_thread::sleep_for(std::chrono::milliseconds(200));
                kept->isSending = false;
            }
            std::shared_ptr<Watch> watch;
            std::string name;
        };
    };

    struct Fixture
    {
        Fixture()
        {
            auto ports = std::make_unique<SlowBackend>();
            watch = ports->watch;
            auto service = std::make_unique<settings::InMemorySettingsService>();
            auto chosen = service->allUsersSettings();
            chosen.midiConfig.synthOutputDeviceName = FIRST;
            chosen.midiConfig.sysexTransmitDelay = 1;
            chosen.midiConfig.smartAllNotesOff = false;
            service->saveSettings(chosen);
            processor = std::make_unique<app::Processor>(std::make_unique<app::Session>(
                std::move(ports), std::move(service), loop, "TEST", app::Product::Plugin));
        }
        [[nodiscard]] const settings::AllUsersSettings::MidiConfiguration& midi() const
        {
            return processor->session().settingsService().allUsersSettings().midiConfig;
        }

        const juce::ScopedJuceInitialiser_GUI juceInit;
        std::shared_ptr<testing::MessageLoop> loop = std::make_shared<testing::MessageLoop>();
        std::shared_ptr<SlowBackend::Watch> watch;
        std::unique_ptr<app::Processor> processor;
    };

    app::ProjectState stateWith(int cutoff)
    {
        model::XpanderTone tone;
        tone.parameterMap().at("VCF_FREQ").setValue(cutoff);
        tone.setEditingProgramNumber(PROGRAM);
        app::ProjectState state;
        state.patch = tone.toByteArray();
        state.programNumber = PROGRAM;
        state.midi = settings::defaultAllUsersSettings().midiConfig;
        state.midi.synthOutputDeviceName = SECOND;
        return state;
    }

    void give(app::Processor& processor, const app::ProjectState& state)
    {
        const auto text = app::toText(state);
        processor.setStateInformation(text.toRawUTF8(), static_cast<int>(text.getNumBytesAsUTF8()));
    }

    app::ProjectState saved(app::Processor& processor)
    {
        juce::MemoryBlock data;
        processor.getStateInformation(data);
        std::string fault;
        const auto state = app::readProjectState(data.toString(), fault);
        REQUIRE(state.has_value());
        return *state;
    }

    juce::Button* findButton(juce::Component& parent, const juce::String& name)
    {
        for (auto* child : parent.getChildren())
        {
            if (auto* button = dynamic_cast<juce::Button*>(child); button != nullptr && button->getName() == name)
            {
                return button;
            }
            if (auto* found = findButton(*child, name))
            {
                return found;
            }
        }
        return nullptr;
    }

    int openDialogs()
    {
        int count = 0;
        for (int i = 0; i < juce::TopLevelWindow::getNumTopLevelWindows(); ++i)
        {
            count += dynamic_cast<juce::DialogWindow*>(juce::TopLevelWindow::getTopLevelWindow(i)) != nullptr ? 1 : 0;
        }
        return count;
    }

    /// Holds the commands of the session until it is released.
    struct Gate
    {
        void open()
        {
            {
                const std::lock_guard lock(mutex);
                isOpen = true;
            }
            opened.notify_all();
        }
        void wait()
        {
            std::unique_lock lock(mutex);
            opened.wait(lock, [this] { return isOpen; });
        }
        std::mutex mutex;
        std::condition_variable opened;
        bool isOpen = false;
    };
}

SCENARIO("No port closes while a message uses it", "[RQ-VST-029]")
{
    GIVEN("a SysEx being sent")
    {
        Fixture f;
        f.processor->session().controller().setParameter("VCF_FREQ", 1);
        for (int i = 0; i < 2000 && !f.watch->isSending; ++i)
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        REQUIRE(f.watch->isSending);

        WHEN("the host gives a state with another output")
        {
            give(*f.processor, stateWith(CUTOFF));
            THEN("the port closed after the message, and the plugin works with the state")
            {
                CHECK_FALSE(f.watch->wasClosedWhileSending);
                CHECK(f.midi().synthOutputDeviceName == SECOND);
                CHECK(f.processor->session().controller().getParameter("VCF_FREQ")->value() == CUTOFF);
                CHECK(f.processor->session().controller().isRunning());
            }
        }
    }
}

SCENARIO("A state closes the settings window without applying it", "[RQ-VST-029]")
{
    GIVEN("the settings window open")
    {
        Fixture f;
        const auto window = std::unique_ptr<juce::AudioProcessorEditor>(f.processor->createEditor());
        auto* button = findButton(*window, "btSettings");
        REQUIRE(button != nullptr);
        button->onClick();
        REQUIRE(openDialogs() == 1);

        WHEN("the host gives a state")
        {
            give(*f.processor, stateWith(CUTOFF));
            THEN("the window is closed and the output is that of the state")
            {
                CHECK(openDialogs() == 0);
                CHECK(f.midi().synthOutputDeviceName == SECOND);
                CHECK(f.processor->session().controller().isRunning());
            }
        }
    }
}

SCENARIO("A state that waits is the one saved", "[RQ-VST-030]")
{
    GIVEN("a plugin busy with a command, and a host that knows its parameters")
    {
        Fixture f;
        Gate gate;
        auto& session = f.processor->session();
        session.run([&gate] { gate.wait(); });

        WHEN("the host gives two states, saves, then the command ends")
        {
            give(*f.processor, stateWith(CUTOFF + 1));
            give(*f.processor, stateWith(CUTOFF));
            const auto meanwhile = saved(*f.processor);
            const int before = session.controller().getParameter("VCF_FREQ")->value();
            juce::AudioProcessorParameter* cutoff = nullptr;
            for (auto* parameter : f.processor->getParameters())
            {
                if (parameter->getName(100) == "VCF FREQ")
                {
                    cutoff = parameter;
                }
            }
            REQUIRE(cutoff != nullptr);
            struct Host final : juce::AudioProcessorParameter::Listener
            {
                void parameterValueChanged(int, float value) override { last = value; }
                void parameterGestureChanged(int, bool) override {}
                float last = -1.0F;
            } host;
            cutoff->addListener(&host);
            gate.open();
            f.loop->deliverUntilIdle(session);
            cutoff->removeListener(&host);

            THEN("the last state was saved, then applied, and the host told")
            {
                CHECK(before == 0);
                CHECK(meanwhile.patch == stateWith(CUTOFF).patch);
                CHECK(meanwhile.midi.synthOutputDeviceName == SECOND);
                CHECK(session.controller().getParameter("VCF_FREQ")->value() == CUTOFF);
                CHECK(cutoff->getText(host.last, 10).getIntValue() == CUTOFF);
                CHECK(saved(*f.processor).patch == stateWith(CUTOFF).patch);
            }
        }
        gate.open();
    }
}
