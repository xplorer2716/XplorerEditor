#include <catch2/catch_test_macros.hpp>

#include "../support/MessageLoop.hpp"
#include "PluginWindow.hpp"
#include "Processor.hpp"

#include <algorithm>
#include <chrono>
#include <map>
#include <mutex>

#if JUCE_MAC
#include <CoreFoundation/CoreFoundation.h>

namespace juce
{
    extern void initialiseNSApplication(); // as juce_ApplicationBase.cpp declares it
}
#endif

// A project and the synth agree when it opens, and nothing is overwritten
// without an answer. [RQ-VST-011, ADR-VST-001 (DEC-VST-015)]

using namespace xplorer;
using Bytes = std::vector<std::uint8_t>;
using Clock = std::chrono::steady_clock;

namespace
{
    constexpr auto SYNTH = "Synth";
    constexpr int PROGRAM = 41;
    constexpr int PROJECT_CUTOFF = 42;
    constexpr int SYNTH_CUTOFF = 77;
    constexpr std::size_t PATCH_LENGTH = 399;
    constexpr std::size_t PROGRAM_INDEX = 5;

    /// Programs of a synth: it answers a request, and a patch received
    /// overwrites a program, as seen on the real one.
    class AnsweringSynth final : public common::midi::MidiBackend
    {
    public:
        std::map<int, Bytes> programs;
        bool isAnswering = true;
        std::size_t answerLength = PATCH_LENGTH; ///< shorter: the answer is truncated

        [[nodiscard]] std::vector<std::string> inputDeviceNames() const override { return {SYNTH}; }
        [[nodiscard]] std::vector<std::string> outputDeviceNames() const override { return {SYNTH}; }
        [[nodiscard]] std::unique_ptr<common::midi::MidiInputPort> openInput(const std::string& name) override
        {
            return name == SYNTH ? std::make_unique<Input>(*this) : nullptr;
        }
        [[nodiscard]] std::unique_ptr<common::midi::MidiOutputPort> openOutput(const std::string& name) override
        {
            return name == SYNTH ? std::make_unique<Output>(*this) : nullptr;
        }
        [[nodiscard]] int countSent(const std::function<bool(const Bytes&)>& isWanted) const
        {
            const std::lock_guard lock(_mutex);
            return static_cast<int>(std::ranges::count_if(_sent, isWanted));
        }
        /// Sends a program, asked for or not.
        void answer(int program)
        {
            auto bytes = programs.at(program);
            bytes.resize(answerLength);
            bytes.back() = 0xF7;
            _input->_callbacks.onSysExMessage(common::midi::MidiMessage::sysEx(bytes));
        }
        [[nodiscard]] int requests() const
        {
            return countSent([](const Bytes& b) { return b.size() == 7 && b[3] == 0x00; });
        }
        [[nodiscard]] int patches() const
        {
            return countSent([](const Bytes& b) { return b.size() == PATCH_LENGTH; });
        }
        [[nodiscard]] int programChanges() const
        {
            return countSent([](const Bytes& b) { return (b.front() & 0xF0) == 0xC0; });
        }

    private:
        struct Input final : common::midi::MidiInputPort
        {
            explicit Input(AnsweringSynth& synth) : _synth(synth) { _synth._input = this; }
            ~Input() override { _synth._input = nullptr; }
            [[nodiscard]] std::string deviceName() const override { return SYNTH; }
            void setCallbacks(common::midi::MidiInputCallbacks callbacks) override { _callbacks = std::move(callbacks); }
            void start() override { _isStarted = true; }
            void stop() override { _isStarted = false; }
            [[nodiscard]] bool isStarted() const override { return _isStarted; }
            AnsweringSynth& _synth;
            common::midi::MidiInputCallbacks _callbacks;
            bool _isStarted = false;
        };
        struct Output final : common::midi::MidiOutputPort
        {
            explicit Output(AnsweringSynth& synth) : _synth(synth) {}
            [[nodiscard]] std::string deviceName() const override { return SYNTH; }
            void send(const common::midi::MidiMessage& message) override { _synth.receive(message.toBytes()); }
            AnsweringSynth& _synth;
        };
        void receive(const Bytes& bytes)
        {
            {
                const std::lock_guard lock(_mutex);
                _sent.push_back(bytes);
            }
            if (bytes.size() == PATCH_LENGTH)
            {
                programs[bytes[PROGRAM_INDEX]] = bytes;
            }
            else if (bytes.size() == 7 && bytes[3] == 0x00 && isAnswering && _input != nullptr)
            {
                answer(bytes[PROGRAM_INDEX]);
            }
        }

        mutable std::mutex _mutex;
        std::vector<Bytes> _sent;
        Input* _input = nullptr;
    };

    Bytes patchWith(int cutoff)
    {
        model::XpanderTone tone;
        tone.parameterMap().at("VCF_FREQ").setValue(cutoff);
        tone.setEditingProgramNumber(PROGRAM);
        return tone.toByteArray();
    }

    struct Fixture
    {
        explicit Fixture(int cutoffOnSynth)
        {
            auto ports = std::make_unique<AnsweringSynth>();
            synth = ports.get();
            synth->programs[PROGRAM] = patchWith(cutoffOnSynth);
            processor = std::make_unique<app::Processor>(
                std::make_unique<app::Session>(std::move(ports), std::make_unique<settings::InMemorySettingsService>(),
                                               loop, "TEST", app::Product::Plugin));
        }
        /// As the host does with the project.
        void open(int cutoff, const std::string& input = SYNTH, const std::string& output = SYNTH)
        {
            app::ProjectState state;
            state.patch = patchWith(cutoff);
            state.programNumber = PROGRAM;
            state.midi = settings::defaultAllUsersSettings().midiConfig;
            state.midi.synthOutputDeviceName = output;
            state.midi.synthInputDeviceName = input;
            const auto text = app::toText(state);
            processor->setStateInformation(text.toRawUTF8(), static_cast<int>(text.getNumBytesAsUTF8()));
            loop->deliverUntilIdle(processor->session());
        }
        [[nodiscard]] int cutoff() const
        {
            return processor->session().controller().getParameter("VCF_FREQ")->value();
        }

        const juce::ScopedJuceInitialiser_GUI juceInit;
        std::shared_ptr<testing::MessageLoop> loop = std::make_shared<testing::MessageLoop>();
        AnsweringSynth* synth = nullptr;
        std::unique_ptr<app::Processor> processor;
    };

    /// What a failure of the CI on another system needs.
    std::string describeWindows()
    {
        std::string text = "foreground " + std::to_string(juce::Process::isForegroundProcess()) + ", modal "
                           + std::to_string(juce::ModalComponentManager::getInstance()->getNumModalComponents());
        for (int i = 0; i < juce::TopLevelWindow::getNumTopLevelWindows(); ++i)
        {
            const auto* window = juce::TopLevelWindow::getTopLevelWindow(i);
            const auto* peer = window->getPeer();
            text += "; \"" + window->getName().toStdString() + "\" visible " + std::to_string(window->isVisible())
                    + " showing " + std::to_string(window->isShowing()) + " peer " + std::to_string(peer != nullptr)
                    + " minimised " + std::to_string(peer != nullptr && peer->isMinimised()) + " modal "
                    + std::to_string(window->isCurrentlyModal(false));
        }
        return text;
    }

    /// The user: waits for the question, clicks, then lets the answer act.
    class Clicker final : juce::Timer
    {
    public:
        explicit Clicker(juce::String button) : _button(std::move(button)) { startTimer(PERIOD_MILLISECONDS); }
        juce::String title;
        int buttonCount = 0;
        std::string history;

        /// On macOS the loop of JUCE returns at once here: it is that of the
        /// application object, which a host has and a test program has not. The
        /// loop of the system, which gives JUCE its messages, is run instead.
        /// [RQ-VST-011]
        void act()
        {
#if JUCE_MAC
            constexpr CFTimeInterval LONGEST_TURN_SECONDS = 0.05;
            constexpr Boolean ONE_SOURCE = true;
            juce::initialiseNSApplication();
            while (!_isDone)
            {
                CFRunLoopRunInMode(kCFRunLoopDefaultMode, LONGEST_TURN_SECONDS, ONE_SOURCE);
            }
#else
            juce::MessageManager::getInstance()->runDispatchLoop();
#endif
        }

    private:
        static constexpr int PERIOD_MILLISECONDS = 50;
        static constexpr int LONGEST_WAIT_MILLISECONDS = 5000;
        static constexpr int ANSWERED_AFTER_MILLISECONDS = 600;

        void timerCallback() override
        {
            _waited += PERIOD_MILLISECONDS;
            if (_isLeaving)
            {
                stopTimer();
                _isDone = true;
#if !JUCE_MAC
                juce::MessageManager::getInstance()->stopDispatchLoop();
#endif
                return;
            }
            if (const auto windows = describeWindows(); windows != _lastWindows)
            {
                _lastWindows = windows;
                history += "\n" + std::to_string(_waited) + " ms: " + windows;
            }
            auto* modal = juce::ModalComponentManager::getInstance()->getModalComponent(0);
            auto* question = dynamic_cast<juce::AlertWindow*>(modal);
            if (question != nullptr)
            {
                title = question->getName();
                buttonCount = question->getNumButtons();
                question->triggerButtonClick(_button);
            }
            if (question != nullptr || _waited >= LONGEST_WAIT_MILLISECONDS)
            {
                _isLeaving = true;
                startTimer(ANSWERED_AFTER_MILLISECONDS);
            }
        }
        const juce::String _button;
        std::string _lastWindows;
        int _waited = 0;
        bool _isLeaving = false;
        bool _isDone = false;
    };

    struct Window final : app::SessionListener
    {
        void onParameterChanged(const std::string&, int) override {}
        void onFullToneChanged() override {}
        void onPageChanged(const controller::PageChangeEvent&) override {}
        void onModulationEntryChanged(const controller::ModulationEntryChangeEvent&) override {}
        void onAllDataDumpProgression(const controller::AllDataDumpProgressionEvent&) override {}
        void onMidiActivity(controller::EnumMidiDevice) override {}
        void onBusyChanged(bool) override {}
        void onNotice(const std::string& text) override
        {
            ++notices;
            notice = text;
        }
        void onSendingProgress(int, int) override {}
        void onProjectSoundDiffers(int programNumber) override
        {
            ++questions;
            program = programNumber;
        }
        std::string notice;
        int notices = 0;
        int questions = 0;
        int program = -1;
    };
}

SCENARIO("A project that agrees with the synth asks nothing", "[RQ-VST-011]")
{
    GIVEN("a synth whose program is that of the project")
    {
        Fixture f(PROJECT_CUTOFF);
        Window window;
        f.processor->session().setListener(&window);
        WHEN("the project is opened")
        {
            f.open(PROJECT_CUTOFF);
            THEN("the program is selected and read once, and nothing is written nor asked")
            {
                CHECK(f.synth->programChanges() == 1);
                CHECK(f.synth->requests() == 1);
                CHECK(f.synth->patches() == 0);
                CHECK(window.questions == 0);
                CHECK(window.notice.empty());
                CHECK(f.cutoff() == PROJECT_CUTOFF);
            }
        }
        f.processor->session().setListener(nullptr);
    }
}

SCENARIO("A project that differs from the synth is kept, and the user asked", "[RQ-VST-011]")
{
    GIVEN("a synth whose program has changed, and a project opened without a window")
    {
        Fixture f(SYNTH_CUTOFF);
        auto& session = f.processor->session();
        f.open(PROJECT_CUTOFF);
        CHECK(f.cutoff() == PROJECT_CUTOFF);
        CHECK(f.synth->patches() == 0);
        Window window;
        session.setListener(&window);
        REQUIRE(window.questions == 1);
        CHECK(window.program == PROGRAM);

        WHEN("the user takes the sound of the synth")
        {
            session.useSynthSound();
            f.loop->deliverUntilIdle(session);
            THEN("the editor has it and no patch is sent")
            {
                CHECK(f.cutoff() == SYNTH_CUTOFF);
                CHECK(session.controller().currentProgramNumber() == PROGRAM);
                CHECK(f.synth->patches() == 0);
            }
        }
        WHEN("the user sends the sound of the project")
        {
            session.sendProjectSound();
            f.loop->deliverUntilIdle(session);
            THEN("the program of the synth has it")
            {
                CHECK(f.synth->patches() == 1);
                CHECK(f.synth->programs[PROGRAM] == patchWith(PROJECT_CUTOFF));
                CHECK(f.cutoff() == PROJECT_CUTOFF);
            }
        }
        WHEN("the user answers later, and the window is opened again")
        {
            session.forgetDifference();
            session.setListener(nullptr);
            session.setListener(&window);
            session.sendProjectSound(); // no question is open: must do nothing
            f.loop->deliverUntilIdle(session);
            THEN("the question does not come back and nothing is sent")
            {
                CHECK(window.questions == 1);
                CHECK(f.synth->patches() == 0);
                CHECK(f.cutoff() == PROJECT_CUTOFF);
            }
        }
        session.setListener(nullptr);
    }
}

SCENARIO("A later state of the host reaches the editor only", "[RQ-VST-011]")
{
    GIVEN("an open project")
    {
        Fixture f(PROJECT_CUTOFF);
        f.open(PROJECT_CUTOFF);
        const int requests = f.synth->requests();
        const int programChanges = f.synth->programChanges();
        WHEN("the host gives another state")
        {
            f.open(SYNTH_CUTOFF);
            THEN("the editor follows, and the synth is neither read nor written")
            {
                CHECK(f.cutoff() == SYNTH_CUTOFF);
                CHECK(f.synth->requests() == requests);
                CHECK(f.synth->programChanges() == programChanges);
                CHECK(f.synth->patches() == 0);
            }
        }
    }
}

SCENARIO("A synth that does not answer does not hold the plugin", "[RQ-VST-011]")
{
    GIVEN("a silent synth")
    {
        Fixture f(SYNTH_CUTOFF);
        f.synth->isAnswering = false;
        Window window;
        f.processor->session().setListener(&window);
        WHEN("the project is opened")
        {
            const auto start = Clock::now();
            f.open(PROJECT_CUTOFF);
            const auto time = Clock::now() - start;
            THEN("the user is told after 2 s and the sound is that of the project")
            {
                CHECK((time > std::chrono::seconds(2) && time < std::chrono::seconds(4)));
                CHECK(window.notice.starts_with("The synthesizer did not answer"));
                CHECK(window.questions == 0);
                CHECK(f.cutoff() == PROJECT_CUTOFF);
                CHECK_FALSE(f.processor->session().isBusy());
            }
        }
        f.processor->session().setListener(nullptr);
    }
    GIVEN("a project without the input of the synth")
    {
        Fixture f(SYNTH_CUTOFF);
        WHEN("it is opened")
        {
            f.open(PROJECT_CUTOFF, "");
            THEN("nothing is sent") { CHECK(f.synth->countSent([](const Bytes&) { return true; }) == 0); }
        }
    }
}

SCENARIO("Each button of the question does what it says", "[RQ-VST-011]")
{
    struct Expected
    {
        const char* button;
        int cutoff;
        int patches;
    };
    for (const auto& expected : {Expected{"Use the synthesizer's", SYNTH_CUTOFF, 0},
                                 Expected{"Send the project's", PROJECT_CUTOFF, 1}, Expected{"Later", PROJECT_CUTOFF, 0}})
    {
        GIVEN(std::string("a project that differs from the synth, and the button ") + expected.button)
        {
            Fixture f(SYNTH_CUTOFF);
            f.open(PROJECT_CUTOFF);
            const auto window = std::unique_ptr<juce::AudioProcessorEditor>(f.processor->createEditor());

            WHEN("the window of the plugin has opened and the button is clicked")
            {
                Clicker user(expected.button);
                user.act();
                f.loop->deliverUntilIdle(f.processor->session());

                THEN("the editor and the synth hold what the user chose")
                {
                    INFO(user.history);
                    CHECK(user.title == "Project sound");
                    CHECK(user.buttonCount == 3);
                    CHECK(f.cutoff() == expected.cutoff);
                    CHECK(f.synth->patches() == expected.patches);
                    CHECK(juce::ModalComponentManager::getInstance()->getNumModalComponents() == 0);
                }
            }
        }
    }
}

SCENARIO("A truncated answer changes nothing", "[RQ-VST-032]")
{
    GIVEN("a synth whose answers are cut")
    {
        Fixture f(SYNTH_CUTOFF);
        f.synth->answerLength = 200;
        Window window;
        auto& session = f.processor->session();
        session.setListener(&window);

        WHEN("a project is opened")
        {
            REQUIRE_NOTHROW(f.open(PROJECT_CUTOFF));
            THEN("its sound stays and the user is told")
            {
                CHECK(f.cutoff() == PROJECT_CUTOFF);
                CHECK(window.questions == 0);
                CHECK(window.notices == 1);
                CHECK(window.notice.starts_with("The synthesizer did not answer"));
            }
        }
        WHEN("the user synchronizes")
        {
            f.synth->answerLength = PATCH_LENGTH;
            f.open(SYNTH_CUTOFF);
            window.notice.clear();
            f.synth->answerLength = 200;
            REQUIRE_NOTHROW(session.controller().sendProgramChangeAndGetSinglePatchFromSynth(PROGRAM));
            f.loop->deliver();
            THEN("the sound stays, the user is told and the plugin still sends")
            {
                CHECK(f.cutoff() == SYNTH_CUTOFF);
                CHECK(window.notice.starts_with("The synthesizer did not answer"));
                CHECK(session.controller().isRunning());
                CHECK(session.controller().acceptsEdits());
            }
        }
        session.setListener(nullptr);
    }
}

SCENARIO("A patch that cannot be written is told", "[RQ-VST-032]")
{
    GIVEN("a plugin and a folder that does not exist")
    {
        Fixture f(PROJECT_CUTOFF);
        Window window;
        auto& session = f.processor->session();
        session.setListener(&window);
        const auto folder = juce::File::getSpecialLocation(juce::File::tempDirectory)
                                .getNonexistentChildFile("xplorer-absent", "");
        WHEN("the user saves the patch there")
        {
            REQUIRE_NOTHROW(session.savePatch(folder.getChildFile("patch.syx").getFullPathName().toStdString()));
            THEN("the reason is given") { CHECK(window.notice.starts_with("The patch was not saved: ")); }
        }
        session.setListener(nullptr);
    }
    GIVEN("the application")
    {
        const juce::ScopedJuceInitialiser_GUI juceInit;
        app::Session session(std::make_unique<AnsweringSynth>(), std::make_unique<settings::InMemorySettingsService>(),
                             std::make_shared<testing::MessageLoop>(), "TEST");
        const auto folder = juce::File::getSpecialLocation(juce::File::tempDirectory)
                                .getNonexistentChildFile("xplorer-absent", "");
        THEN("the exception goes through, as before")
        {
            CHECK_THROWS(session.savePatch(folder.getChildFile("patch.syx").getFullPathName().toStdString()));
        }
    }
}

SCENARIO("An answer that comes too late is ignored", "[RQ-VST-035]")
{
    GIVEN("a project opened with a synth that did not answer")
    {
        Fixture f(SYNTH_CUTOFF);
        f.synth->isAnswering = false;
        f.open(PROJECT_CUTOFF);

        WHEN("the answer comes")
        {
            f.synth->answer(PROGRAM);
            f.loop->deliver();
            THEN("the sound of the project stays") { CHECK(f.cutoff() == PROJECT_CUTOFF); }
        }
        WHEN("the user synchronizes afterwards")
        {
            f.synth->isAnswering = true;
            f.processor->session().controller().sendProgramChangeAndGetSinglePatchFromSynth(PROGRAM);
            f.loop->deliver();
            THEN("the sound of the synth is loaded") { CHECK(f.cutoff() == SYNTH_CUTOFF); }
        }
    }
}

SCENARIO("A refused port is named, with an advice", "[RQ-VST-036]")
{
    constexpr auto ADVICE = "If the DAW uses this port, disable it in its MIDI settings.";
    GIVEN("a project whose input does not open")
    {
        Fixture f(SYNTH_CUTOFF);
        Window window;
        f.processor->session().setListener(&window);
        WHEN("it is opened")
        {
            f.open(PROJECT_CUTOFF, "Absent");
            THEN("the input is named and the sound kept")
            {
                CHECK(window.notice == std::string("MIDI input \"Absent\" is not available. Xplorer cannot read the synthesizer. ") + ADVICE);
                CHECK(f.cutoff() == PROJECT_CUTOFF);
            }
        }
        WHEN("its output does not open either")
        {
            f.open(PROJECT_CUTOFF, "Absent", "Gone");
            THEN("both are named")
            {
                CHECK(window.notice
                      == std::string("MIDI output \"Gone\" is not available. Nothing is sent to the synthesizer. ") + ADVICE
                             + "\nMIDI input \"Absent\" is not available. Xplorer cannot read the synthesizer. " + ADVICE);
            }
        }
        f.processor->session().setListener(nullptr);
    }
}
