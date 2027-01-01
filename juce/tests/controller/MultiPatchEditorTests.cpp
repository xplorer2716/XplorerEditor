#include <catch2/catch_test_macros.hpp>

#include "../support/SimulatedMultiXpander.hpp"
#include "common/midi/MockMidiBackend.hpp"
#include "xplorer/controller/XpanderController.hpp"

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <thread>

using namespace xplorer;
using controller::PanelState;
using model::voiceSetting;
using model::zoneSetting;
using testing::SimulatedMultiXpander;

namespace
{
    constexpr auto SYNTH_OUT = "Synth Out";
    constexpr auto SYNTH_IN = "Synth In";
    constexpr auto AUTOMATION_IN = "Keyboard";
    constexpr int DEFAULT_NUMBER = 12;

    /// A controller, its output given to a simulated Xpander.
    struct Fixture
    {
        explicit Fixture(bool startsInMulti = false) : xpander(startsInMulti)
        {
            backend.addOutputDevice(SYNTH_OUT);
            backend.addInputDevice(SYNTH_IN);
            backend.addInputDevice(AUTOMATION_IN);
            auto chosen = settingsService.allUsersSettings();
            chosen.midiConfig.smartAllNotesOff = false;
            chosen.midiConfig.defaultMultiPatchNumber = DEFAULT_NUMBER;
            chosen.midiConfig.multiEditDelay = 1;
            chosen.midiConfig.multiVoiceDelay = 1;
            chosen.midiConfig.multiModeDelay = 1;
            settingsService.saveSettings(chosen);
            controller.setParameterTransmitDelay(1);
            REQUIRE(controller.setSynthOutputDevice(SYNTH_OUT));
            REQUIRE(controller.setSynthInputDevice(SYNTH_IN));
            REQUIRE(controller.setAutomationInputDevice(AUTOMATION_IN));
            multi.setEnabled(true);
            for (int number = 0; number < model::constants::SINGLE_TONES_MAX_COUNT; ++number)
            {
                // No name is left to read: these scenarios count the messages.
                const_cast<controller::SinglePatchNames&>(controller.singlePatchNames()).learn(number, "KNOWN");
            }
            controller.setMultiModeChangeHandler([this] { ++modeChanges; });
            controller.setMultiPatchChangeHandler([this] { ++patchChanges; });
            controller.start();
        }
        ~Fixture() { controller.stop(); }
        Fixture(const Fixture&) = delete;
        Fixture& operator=(const Fixture&) = delete;

        /// Waits for what was asked, gives it to the Xpander, and its answers back.
        std::vector<common::midi::MidiMessage> deliver()
        {
            using namespace std::chrono_literals;
            constexpr auto ENOUGH_FOR_A_SCAN = 40ms;
            std::this_thread::sleep_for(ENOUGH_FOR_A_SCAN);
            for (int i = 0; i < 2000 && controller.isSendingMulti(); ++i)
            {
                std::this_thread::sleep_for(1ms);
            }
            REQUIRE_FALSE(controller.isSendingMulti());
            auto sent = backend.sentMessages(SYNTH_OUT);
            backend.clearSentMessages();
            for (const auto& message : sent)
            {
                xpander.receive(message.bytes());
            }
            if (isAnswering)
            {
                for (const auto& [kind, number] : xpander.requests)
                {
                    if (kind == 1)
                    {
                        backend.injectIncoming(SYNTH_IN, common::midi::MidiMessage::sysEx(xpander.stored(number)));
                    }
                }
            }
            asked = xpander.requests;
            xpander.requests.clear();
            return sent;
        }

        /// A gesture on the panel: the Xpander does it and tells it.
        void onPanel(const common::midi::MidiMessage& message)
        {
            xpander.receive(message.bytes());
            backend.injectIncoming(SYNTH_IN, message);
        }
        void onPanel(const std::vector<std::uint8_t>& sysEx) { onPanel(common::midi::MidiMessage::sysEx(sysEx)); }
        void selectOnPanel(int number)
        {
            onPanel(common::midi::MidiMessage::channelMessage(common::midi::ChannelCommand::ProgramChange, 0, number));
        }

        bool isAnswering = true;
        std::vector<std::pair<int, int>> asked; ///< by the last deliver()
        int modeChanges = 0;
        int patchChanges = 0;

        common::midi::MockMidiBackend backend;
        settings::InMemorySettingsService settingsService;
        controller::XpanderController controller{backend, settingsService, nullptr, "TEST"};
        controller::MultiPatchEditor& multi = controller.multi();
        SimulatedMultiXpander xpander;
    };
}

SCENARIO("The multi mode is entered from any mode of the Xpander", "[RQ-MLT-001][RQ-MLT-003][RQ-MLT-020][DEC-MLT-007]")
{
    for (const bool startsInMulti : {false, true})
    {
        GIVEN("an Xpander in " + std::string(startsInMulti ? "multi" : "single") + " mode, and a default number")
        {
            Fixture f(startsInMulti);
            f.deliver();

            WHEN("the multi mode is entered for the first time")
            {
                f.multi.enterMulti();
                f.deliver();

                THEN("the Xpander plays the default patch, without comparison, and it was asked")
                {
                    CHECK(f.xpander.isMulti());
                    CHECK_FALSE(f.xpander.isComparing());
                    CHECK(f.xpander.refused == 0);
                    CHECK(f.xpander.number == DEFAULT_NUMBER);
                    CHECK(f.multi.currentNumber() == DEFAULT_NUMBER);
                    REQUIRE_FALSE(f.asked.empty());
                    CHECK(f.asked.back() == std::pair{1, DEFAULT_NUMBER});
                    CHECK(f.multi.patch().toByteArray(DEFAULT_NUMBER) == f.xpander.stored(DEFAULT_NUMBER));
                    CHECK(f.patchChanges == 1);
                }

                AND_WHEN("it is entered again")
                {
                    f.multi.enterMulti();
                    THEN("nothing is sent") { CHECK(f.deliver().empty()); }
                }
            }
        }
    }
}

SCENARIO("The edits not stored survive a visit to the single mode", "[RQ-MLT-001][RQ-MLT-003][FACT-MSR-074]")
{
    GIVEN("a multi patch edited")
    {
        Fixture f;
        f.multi.enterMulti();
        f.deliver();
        f.multi.setValue(voiceSetting(2, "VOLUME"), 20);
        f.deliver();

        WHEN("the single mode is entered, then the multi mode")
        {
            f.multi.enterSingle();
            f.deliver();
            CHECK_FALSE(f.xpander.isMulti());
            f.multi.enterMulti();
            const auto sent = f.deliver();

            THEN("one message only was sent, and the edit is there")
            {
                CHECK(sent.size() == 1);
                CHECK(f.xpander.isMulti());
                CHECK_FALSE(f.xpander.isComparing());
                CHECK(f.xpander.edited.value(voiceSetting(2, "VOLUME")) == 20);
                CHECK(f.multi.isEdited());
            }
        }
    }
}

SCENARIO("Every setting reaches its place, without being stored", "[RQ-MLT-010][RQ-MLT-018][DEC-MLT-005]")
{
    GIVEN("a multi patch in multi mode")
    {
        Fixture f;
        f.multi.enterMulti();
        f.deliver();
        const auto before = f.xpander.stored(DEFAULT_NUMBER);

        WHEN("each of the 50 settings receives another value")
        {
            for (const auto& setting : model::XpanderMultiPatch::settings())
            {
                const int value = f.multi.patch().value(setting.name);
                f.multi.setValue(setting.name, value < setting.maxValue ? value + 1 : value - 1);
            }
            f.deliver();

            THEN("the Xpander plays the patch shown, and its memory did not change")
            {
                CHECK(f.xpander.edited.toByteArray(0) == [&] {
                    auto expected = f.multi.patch().toByteArray(0);
                    const auto name = f.xpander.edited.toByteArray(0); // the name is not sent live
                    constexpr std::size_t NAME_INDEX = 106;
                    std::copy(name.begin() + NAME_INDEX, name.end(), expected.begin() + NAME_INDEX);
                    return expected;
                }());
                CHECK(f.xpander.editsOutsideMulti == 0);
                CHECK_FALSE(f.xpander.isVoiceSelected());
                CHECK(f.xpander.written.empty());
                CHECK(f.xpander.stored(DEFAULT_NUMBER) == before);
                CHECK(f.multi.isEdited());
            }
        }
    }
}

SCENARIO("The single patch of a voice takes three messages that nothing separates", "[RQ-MLT-010][RQ-MLT-012][DEC-MLT-006]")
{
    GIVEN("a multi patch in multi mode")
    {
        Fixture f;
        f.multi.enterMulti();
        f.deliver();

        WHEN("volumes and the single patch of voice 6 change together")
        {
            for (int voice = 1; voice <= 6; ++voice)
            {
                f.multi.setValue(voiceSetting(voice, "VOLUME"), 10 + voice);
            }
            f.multi.setValue(voiceSetting(6, "PATCH"), 42);
            const auto sent = f.deliver();

            THEN("PATCH EDIT 6, program change 42 and MULTI follow each other (FACT-MSR-067)")
            {
                std::size_t button = 0;
                while (button < sent.size() && sent[button].toBytes() != std::vector<std::uint8_t>{0xF0, 0x10, 0x02, 0x0D, 0x00, 0x01, 0xF7})
                {
                    ++button;
                }
                REQUIRE(button + 2 < sent.size());
                CHECK(sent[button + 1].command() == common::midi::ChannelCommand::ProgramChange);
                CHECK(sent[button + 1].data1() == 42);
                CHECK(sent[button + 2].toBytes() == std::vector<std::uint8_t>{0xF0, 0x10, 0x02, 0x0D, 0x02, 0x00, 0xF7});
                CHECK(f.xpander.edited.value(voiceSetting(6, "PATCH")) == 42);
                CHECK(f.xpander.edited.value(voiceSetting(6, "VOLUME")) == 16);
            }
        }
    }
}

SCENARIO("A multi patch is stored whole, and nothing else is written", "[RQ-MLT-009][RQ-MLT-012][DEC-MLT-008]")
{
    GIVEN("a multi patch edited")
    {
        Fixture f;
        f.multi.enterMulti();
        f.deliver();
        f.multi.setValue(zoneSetting(2, "LOW"), 48);
        f.multi.setValue(voiceSetting(3, "PATCH"), 7);

        WHEN("it is stored in 40, the edits just made")
        {
            f.multi.store(40);
            f.deliver();

            THEN("patch 40 is the patch shown, is selected, and was asked again")
            {
                CHECK(f.xpander.stored(40) == f.multi.patch().toByteArray(40));
                CHECK(f.xpander.written == std::set{40});
                CHECK_FALSE(f.xpander.writeSinglePatch);
                CHECK(f.xpander.number == 40);
                CHECK(f.multi.currentNumber() == 40);
                CHECK(f.xpander.edited.toByteArray(40) == f.xpander.stored(40));
                CHECK(f.asked.back() == std::pair{1, 40});
                CHECK_FALSE(f.multi.isEdited());
            }
        }

        WHEN("it is renamed")
        {
            f.multi.rename("split");
            f.deliver();

            THEN("its own number holds the name and the edits")
            {
                CHECK(f.xpander.written == std::set{DEFAULT_NUMBER});
                CHECK(f.xpander.edited.name() == "SPLIT   ");
                CHECK(f.xpander.edited.value(voiceSetting(3, "PATCH")) == 7);
                CHECK_FALSE(f.multi.isEdited());
            }
        }
    }
}

SCENARIO("Another patch is selected without the edits of the former one", "[RQ-MLT-003]")
{
    GIVEN("an edit just made")
    {
        Fixture f;
        f.multi.enterMulti();
        f.deliver();
        f.multi.setValue(voiceSetting(1, "PAN"), 7);

        WHEN("patch 100 is asked, after 99")
        {
            f.multi.selectPatch(100);
            f.deliver();

            THEN("patch 0 is selected as it is stored")
            {
                CHECK(f.multi.currentNumber() == 0);
                CHECK(f.xpander.number == 0);
                CHECK(f.xpander.edited.toByteArray(0) == f.xpander.stored(0));
                CHECK_FALSE(f.multi.isEdited());
            }
        }
    }
}

SCENARIO("Edits made outside the multi mode wait for it", "[RQ-MLT-010][RQ-MLT-017]")
{
    GIVEN("an Xpander back in single mode")
    {
        Fixture f;
        f.multi.enterMulti();
        f.multi.enterSingle();
        f.deliver();

        WHEN("a multi setting and a single setting change")
        {
            f.multi.setValue(voiceSetting(1, "VOLUME"), 5);
            REQUIRE(f.controller.setParameter("VCF_FREQ", 42));
            const auto sent = f.deliver();

            THEN("only the single one is sent, after its page, as without multi mode")
            {
                REQUIRE(sent.size() == 2);
                CHECK(sent[0].toBytes() == std::vector<std::uint8_t>{0xF0, 0x10, 0x02, 0x0B, 0x22, 0x00, 0xF7});
                CHECK(sent[1][9] == 42);
            }

            AND_WHEN("the multi mode comes back")
            {
                f.multi.enterMulti();
                f.deliver();
                THEN("the multi setting is sent") { CHECK(f.xpander.edited.value(voiceSetting(1, "VOLUME")) == 5); }
            }
        }
    }
}

SCENARIO("An edit made just before a change of mode leaves before it", "[RQ-MLT-010][RQ-MLT-017][DEC-MLT-006]")
{
    const auto isModeButton = [](const common::midi::MidiMessage& message)
    { return message.size() == 7 && message[3] == 0x0D; };
    const auto isEdit = [](const common::midi::MidiMessage& message) { return message.size() == 12 && message[3] == 0x0A; };

    GIVEN("the single mode, a longer transmit delay")
    {
        Fixture f;
        f.multi.enterMulti();
        f.multi.enterSingle();
        f.deliver();
        f.controller.setParameterTransmitDelay(20);

        WHEN("a single setting changes and the multi mode is entered at once")
        {
            REQUIRE(f.controller.setParameter("VCF_FREQ", 42));
            f.multi.enterMulti();
            const auto sent = f.deliver();

            THEN("the setting is sent first")
            {
                const auto edit = std::ranges::find_if(sent, isEdit);
                const auto button = std::ranges::find_if(sent, isModeButton);
                REQUIRE(edit != sent.end());
                REQUIRE(button != sent.end());
                CHECK(edit < button);
            }
        }
    }

    GIVEN("the multi mode, a longer transmit delay")
    {
        Fixture f;
        f.multi.enterMulti();
        f.deliver();
        f.controller.setParameterTransmitDelay(20);

        WHEN("a multi setting changes, the single mode is entered and a single setting changes at once")
        {
            f.multi.setValue(voiceSetting(1, "VOLUME"), 5);
            f.multi.enterSingle();
            REQUIRE(f.controller.setParameter("VCF_FREQ", 42));
            std::this_thread::sleep_for(std::chrono::milliseconds(200));
            const auto sent = f.deliver();

            THEN("the order is the multi setting, SINGLE, the single setting")
            {
                const auto button = std::ranges::find_if(sent, isModeButton);
                REQUIRE(button != sent.end());
                CHECK(std::count_if(sent.begin(), button, isEdit) == 1);
                CHECK(std::count_if(button, sent.end(), isEdit) == 1);
                CHECK(f.xpander.edited.value(voiceSetting(1, "VOLUME")) == 5);
                CHECK(f.xpander.editsOutsideMulti == 0);
            }
        }
    }
}

SCENARIO("The delays of the settings are kept between the messages", "[RQ-MLT-022]")
{
    GIVEN("60 ms after a change of mode, 30 ms in a sequence")
    {
        Fixture f;
        f.deliver();
        auto chosen = f.settingsService.allUsersSettings();
        chosen.midiConfig.multiModeDelay = 60;
        chosen.midiConfig.multiVoiceDelay = 30;
        f.settingsService.saveSettings(chosen);

        WHEN("the multi mode is entered for the first time")
        {
            const auto start = std::chrono::steady_clock::now();
            f.multi.enterMulti();
            f.deliver();
            const auto elapsed = std::chrono::steady_clock::now() - start;

            THEN("SINGLE, MULTI and the program change take 60 ms each, the request 30 ms")
            {
                CHECK(elapsed >= std::chrono::milliseconds(210));
            }
        }
    }

    GIVEN("20 ms between the edits, more than the delay of the single mode")
    {
        Fixture f;
        f.multi.enterMulti();
        f.deliver();
        auto chosen = f.settingsService.allUsersSettings();
        chosen.midiConfig.multiEditDelay = 20;
        f.settingsService.saveSettings(chosen);

        WHEN("five settings of five pages change")
        {
            const auto start = std::chrono::steady_clock::now();
            f.multi.setValue(voiceSetting(1, "VOLUME"), 5);
            f.multi.setValue(voiceSetting(1, "PAN"), 5);
            f.multi.setValue(voiceSetting(1, "TRANSPOSE"), 5);
            f.multi.setValue(voiceSetting(1, "SOURCE"), 5);
            f.multi.setValue(zoneSetting(1, "MODE"), 5);
            const auto sent = f.deliver();
            const auto elapsed = std::chrono::steady_clock::now() - start;

            THEN("each of the ten messages takes 20 ms")
            {
                CHECK(sent.size() == 10);
                CHECK(elapsed >= std::chrono::milliseconds(190));
            }
        }
    }
}

SCENARIO("A stop waits for the end of what is being sent", "[RQ-MLT-012][DEC-MLT-006]")
{
    GIVEN("the single patch of a voice just changed")
    {
        Fixture f;
        f.multi.enterMulti();
        f.deliver();
        auto chosen = f.settingsService.allUsersSettings();
        chosen.midiConfig.multiVoiceDelay = 40;
        f.settingsService.saveSettings(chosen);
        f.multi.setValue(voiceSetting(1, "PATCH"), 42);
        std::this_thread::sleep_for(std::chrono::milliseconds(20));

        WHEN("the controller stops and starts again, as when the settings open")
        {
            f.controller.stop();
            f.controller.start();
            f.deliver();

            THEN("the voice has its patch and is not selected any more")
            {
                CHECK(f.xpander.edited.value(voiceSetting(1, "PATCH")) == 42);
                CHECK_FALSE(f.xpander.isVoiceSelected());
            }
        }
    }
}

SCENARIO("The state of the panel tells what leads to the multi patch", "[RQ-MLT-012][DEC-MLT-007]")
{
    GIVEN("the multi mode")
    {
        PanelState panel;
        CHECK(panel.buttonsToMultiPatch() == std::vector{PanelState::SINGLE_BUTTON, PanelState::MULTI_BUTTON});
        panel.press(PanelState::MULTI_BUTTON, false);
        CHECK(panel.buttonsToMultiPatch().empty());

        WHEN("a voice is selected on the panel")
        {
            panel.press(0x08, false);
            THEN("MULTI leaves it") { CHECK(panel.buttonsToMultiPatch() == std::vector{PanelState::MULTI_BUTTON}); }
        }

        WHEN("MULTI is pressed on an edited patch")
        {
            panel.press(PanelState::MULTI_BUTTON, true);
            THEN("MULTI leaves the comparison, a selection too")
            {
                CHECK(panel.buttonsToMultiPatch() == std::vector{PanelState::MULTI_BUTTON});
                panel.patchLoaded();
                CHECK(panel.buttonsToMultiPatch().empty());
            }
        }

        WHEN("MULTI is pressed on a patch without edit")
        {
            panel.press(PanelState::MULTI_BUTTON, false);
            THEN("nothing is compared") { CHECK(panel.buttonsToMultiPatch().empty()); }
        }
    }
}

SCENARIO("The mode follows the buttons of the panel, and nothing is sent back", "[RQ-MLT-002][DEC-MLT-009]")
{
    GIVEN("a multi patch already chosen, and the single mode")
    {
        Fixture f;
        f.multi.enterMulti();
        f.multi.enterSingle();
        f.deliver();
        std::this_thread::sleep_for(std::chrono::milliseconds(320)); // no echo can come any more

        WHEN("MULTI is pressed on the panel, then SINGLE")
        {
            f.onPanel({0xF0, 0x10, 0x02, 0x0D, 0x02, 0x00, 0xF7});
            const auto afterMulti = f.multi.mode();
            const bool wasActive = f.multi.isActive();
            f.onPanel({0xF0, 0x10, 0x02, 0x0D, 0x01, 0x00, 0xF7});

            THEN("the mode changed twice, without a message")
            {
                CHECK(afterMulti == PanelState::Mode::Multi);
                CHECK(wasActive);
                CHECK(f.multi.mode() == PanelState::Mode::Single);
                CHECK(f.modeChanges == 2);
                CHECK(f.deliver().empty());
            }
        }
    }

    GIVEN("no multi patch chosen yet")
    {
        Fixture f;
        f.deliver();

        WHEN("MULTI is pressed on the panel")
        {
            f.onPanel({0xF0, 0x10, 0x02, 0x0D, 0x02, 0x00, 0xF7});
            f.deliver();

            THEN("the default patch is selected and read, without a mode button")
            {
                CHECK(f.xpander.number == DEFAULT_NUMBER);
                CHECK_FALSE(f.xpander.isComparing());
                CHECK(f.multi.patch().name() == f.xpander.edited.name());
            }
        }
    }
}

SCENARIO("What is changed on the panel is shown and not sent back", "[RQ-MLT-011][FACT-MSR-042][FACT-MSR-044][FACT-MSR-077]")
{
    GIVEN("a multi patch in multi mode")
    {
        Fixture f;
        f.multi.enterMulti();
        f.deliver();

        WHEN("knobs move on three pages, and a button gives a volume")
        {
            f.onPanel({0xF0, 0x10, 0x02, 0x0B, 0x67, 0x00, 0xF7});                               // VOLUME
            f.onPanel({0xF0, 0x10, 0x02, 0x0A, 0x00, 0x1A, 0x00, 0x77, 0x01, 0x00, 0x00, 0xF7}); // voice 3, -9
            f.onPanel({0xF0, 0x10, 0x02, 0x0A, 0x00, 0x08, 0x00, 0x00, 0x00, 0x0B, 0x00, 0xF7}); // voice 1 = 11
            f.onPanel({0xF0, 0x10, 0x02, 0x0A, 0x00, 0x1D, 0x00, 0x05, 0x00, 0x00, 0x00, 0xF7}); // voice 6, already 63, +5
            f.onPanel({0xF0, 0x10, 0x02, 0x0B, 0x65, 0x00, 0xF7});                               // ZONE LIMITS
            f.onPanel({0xF0, 0x10, 0x02, 0x0A, 0x00, 0x1B, 0x00, 0x41, 0x01, 0x00, 0x00, 0xF7}); // zone 2 high, -63
            f.onPanel({0xF0, 0x10, 0x02, 0x0B, 0x68, 0x01, 0xF7});                               // VIB, second page
            f.onPanel({0xF0, 0x10, 0x02, 0x0A, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00, 0xF7}); // lag on

            THEN("the patch shown is the one that the Xpander plays, and nothing was sent")
            {
                CHECK(f.multi.patch().value(voiceSetting(3, "VOLUME")) == 54);
                CHECK(f.multi.patch().value(voiceSetting(1, "VOLUME")) == 11);
                CHECK(f.multi.patch().value(voiceSetting(6, "VOLUME")) == 63);
                CHECK(f.multi.patch().value(zoneSetting(2, "HIGH")) == 64);
                CHECK(f.multi.patch().value("MULTI_VIB_LAG") == 1);
                CHECK(f.multi.patch().toByteArray(0) == f.xpander.edited.toByteArray(0));
                CHECK(f.multi.isEdited());
                CHECK(f.patchChanges == 6); // the dump, then five edits that reach a setting
                CHECK(f.deliver().empty());
            }
        }

        WHEN("voice 2 is selected and receives single patch 21, then the + key")
        {
            f.onPanel({0xF0, 0x10, 0x02, 0x0D, 0x08, 0x00, 0xF7});
            f.onPanel({0xF0, 0x10, 0x02, 0x0B, 0x20, 0x00, 0xF7}); // the Xpander shows a page of the single patch
            f.selectOnPanel(21);
            const int chosen = f.multi.patch().value(voiceSetting(2, "PATCH"));
            f.backend.injectIncoming(SYNTH_IN, common::midi::MidiMessage::sysEx(
                                                   std::vector<std::uint8_t>{0xF0, 0x10, 0x02, 0x0E, 0x04, 0xF7}));

            THEN("the voice has it, and the multi patch is still the same one")
            {
                CHECK(chosen == 21);
                CHECK(f.multi.patch().value(voiceSetting(2, "PATCH")) == 22);
                CHECK(f.multi.currentNumber() == DEFAULT_NUMBER);
                CHECK(f.multi.isEdited());
                CHECK(f.deliver().empty());
            }

            AND_WHEN("the patch is stored from the application, the voice still selected")
            {
                f.multi.store(50);
                f.deliver();
                THEN("the multi patch is written, and no single patch")
                {
                    CHECK(f.xpander.written == std::set{50});
                    CHECK_FALSE(f.xpander.writeSinglePatch);
                    CHECK(f.xpander.number == 50);
                    CHECK_FALSE(f.xpander.isVoiceSelected());
                }
            }
        }

        WHEN("patch 5 is selected, then the - key pressed")
        {
            f.selectOnPanel(5);
            const auto sent = f.deliver();
            const auto shown = f.multi.patch().name();
            f.backend.injectIncoming(SYNTH_IN, common::midi::MidiMessage::sysEx(
                                                   std::vector<std::uint8_t>{0xF0, 0x10, 0x02, 0x0E, 0x08, 0xF7}));
            f.deliver();

            THEN("each is asked, not selected again, and shown")
            {
                CHECK(sent.size() == 1);
                CHECK(shown == "M5      ");
                CHECK(f.asked == std::vector{std::pair{1, 4}});
                CHECK(f.multi.currentNumber() == 4);
                CHECK(f.multi.patch().name() == "M4      ");
                CHECK_FALSE(f.multi.isEdited());
            }
        }
    }
}

SCENARIO("A patch selected cannot be edited before it is read", "[RQ-MLT-003][RQ-MLT-014]")
{
    GIVEN("an Xpander that does not answer yet")
    {
        Fixture f;
        f.isAnswering = false;
        f.multi.enterMulti();
        f.deliver();
        const auto shown = f.multi.patch().toByteArray(0);

        THEN("an edit, a storage and a name are refused, and nothing is sent")
        {
            CHECK(f.multi.isLoading());
            CHECK_FALSE(f.multi.setValue(voiceSetting(1, "VOLUME"), 5));
            CHECK_FALSE(f.multi.store(3));
            CHECK_FALSE(f.multi.rename("X"));
            CHECK(f.multi.patch().toByteArray(0) == shown);
            CHECK(f.deliver().empty());
        }

        WHEN("another patch comes, then a wrong dump, then the patch asked")
        {
            const auto inject = [&](std::vector<std::uint8_t> bytes)
            { f.backend.injectIncoming(SYNTH_IN, common::midi::MidiMessage::sysEx(bytes)); };
            inject(f.xpander.stored(3));
            auto fromMatrix12 = f.xpander.stored(DEFAULT_NUMBER);
            fromMatrix12[2] = 0x04;
            inject(fromMatrix12);
            const bool isStillLoading = f.multi.isLoading();
            inject(f.xpander.stored(DEFAULT_NUMBER));

            THEN("only the last one is taken")
            {
                CHECK(isStillLoading);
                CHECK_FALSE(f.multi.isLoading());
                CHECK(f.multi.patch().name() == "M12     ");
                CHECK(f.multi.setValue(voiceSetting(1, "VOLUME"), 5));
            }
        }

        WHEN("the single mode comes back before the answer")
        {
            f.multi.enterSingle();
            f.deliver();
            f.backend.injectIncoming(SYNTH_IN, common::midi::MidiMessage::sysEx(f.xpander.stored(DEFAULT_NUMBER)));
            THEN("the answer is taken all the same") { CHECK(f.multi.patch().name() == "M12     "); }
        }
    }
}

SCENARIO("The single patch is out of reach in multi mode", "[RQ-MLT-017][DEC-MLT-009]")
{
    GIVEN("an edited single patch, then the multi mode")
    {
        Fixture f;
        f.controller.controlChangeAutomationTable().add("VCF_FREQ", 74);
        REQUIRE(f.controller.setParameter("VCF_FREQ", 42));
        f.multi.enterMulti();
        f.deliver();
        const auto before = f.controller.patchBytes();
        const int numberBefore = f.controller.currentProgramNumber();
        bool isSingleTold = false;
        f.controller.setFullToneChangeHandler([&](const auto&) { isSingleTold = true; });
        f.controller.setPageChangeHandler([&](const auto&) { isSingleTold = true; });
        f.controller.setAutomationParameterChangeHandler([&](const auto&, int) { isSingleTold = true; });

        WHEN("the panel edits the sound of a voice, changes patch, and a single patch comes")
        {
            f.onPanel({0xF0, 0x10, 0x02, 0x0D, 0x04, 0x00, 0xF7});
            f.onPanel({0xF0, 0x10, 0x02, 0x0B, 0x22, 0x00, 0xF7});                               // VCF page
            f.onPanel({0xF0, 0x10, 0x02, 0x0A, 0x00, 0x18, 0x00, 0x05, 0x00, 0x00, 0x00, 0xF7}); // its frequency
            f.onPanel({0xF0, 0x10, 0x02, 0x0B, 0x28, 0x00, 0xF7});                               // ENV 1 page
            f.selectOnPanel(33);
            auto other = before;
            other[6] ^= 1;
            f.backend.injectIncoming(SYNTH_IN, common::midi::MidiMessage::sysEx(other));

            THEN("it does not change, nor its number, and the window is not told of it")
            {
                CHECK(f.controller.patchBytes() == before);
                CHECK(f.controller.currentProgramNumber() == numberBefore);
                CHECK_FALSE(isSingleTold);
            }
        }

        WHEN("the keyboard sends an automated controller, a program change, another controller and a note on channel 5")
        {
            using enum common::midi::ChannelCommand;
            using common::midi::MidiMessage;
            f.backend.injectIncoming(AUTOMATION_IN, MidiMessage::channelMessage(Controller, 4, 74, 100));
            f.backend.injectIncoming(AUTOMATION_IN, MidiMessage::channelMessage(ProgramChange, 4, 7));
            f.backend.injectIncoming(AUTOMATION_IN, MidiMessage::channelMessage(Controller, 4, 1, 64));
            f.backend.injectIncoming(AUTOMATION_IN, MidiMessage::channelMessage(NoteOn, 4, 60, 90));
            const auto sent = f.deliver();

            THEN("only the last two pass, on channel 5")
            {
                REQUIRE(sent.size() == 2);
                CHECK(sent[0] == MidiMessage::channelMessage(Controller, 4, 1, 64));
                CHECK(sent[1] == MidiMessage::channelMessage(NoteOn, 4, 60, 90));
                CHECK(f.controller.patchBytes() == before);
                CHECK(f.multi.currentNumber() == DEFAULT_NUMBER);
            }
        }
    }
}

SCENARIO("The messages that the Xpander sends back do not pass for its panel", "[RQ-MLT-011][FACT-MSR-068]")
{
    GIVEN("an Xpander whose ECHO is on")
    {
        Fixture f;
        f.deliver(); // what the start sends
        f.multi.enterMulti();
        for (const auto& message : f.deliver())
        {
            f.backend.injectIncoming(SYNTH_IN, message);
        }
        f.multi.setValue(voiceSetting(4, "PATCH"), 42);
        for (const auto& message : f.deliver())
        {
            f.backend.injectIncoming(SYNTH_IN, message);
        }

        THEN("the state is right: nothing to leave, the same patch, nothing sent")
        {
            CHECK(f.multi.currentNumber() == DEFAULT_NUMBER);
            CHECK(f.multi.patch().value(voiceSetting(4, "PATCH")) == 42);
            CHECK(f.deliver().empty());
            f.multi.setValue(voiceSetting(1, "VOLUME"), 5);
            CHECK(f.deliver().size() == 2); // the page and the value
        }
    }
}

SCENARIO("Without the multi mode, the controller is as before", "[RQ-MLT-015][RQ-CTL-026]")
{
    GIVEN("a plugin, or an application set for a Matrix-12")
    {
        Fixture f;
        f.multi.setEnabled(false);
        f.deliver();

        WHEN("the multi mode is asked, then MULTI and a program change come from the panel")
        {
            f.multi.enterMulti();
            CHECK_FALSE(f.multi.setValue(voiceSetting(1, "VOLUME"), 5));
            f.onPanel({0xF0, 0x10, 0x02, 0x0D, 0x02, 0x00, 0xF7});
            f.selectOnPanel(7);
            const auto sent = f.deliver();

            THEN("single patch 7 is asked, as always")
            {
                CHECK_FALSE(f.multi.isActive());
                REQUIRE(sent.size() == 1);
                CHECK(sent[0].toBytes() == std::vector<std::uint8_t>{0xF0, 0x10, 0x02, 0x00, 0x00, 0x07, 0xF7});
                CHECK(f.controller.currentProgramNumber() == 7);
            }
        }
    }
}

SCENARIO("A restoration of the memory keeps the multi mode", "[RQ-MLT-013][RQ-MLT-017][RQ-CTL-005]")
{
    for (const bool isEdited : {false, true})
    {
        GIVEN(std::string("the multi mode, ") + (isEdited ? "with" : "without") + " an edit not stored")
        {
            constexpr int EDITED = 20;
            constexpr int RESTORED = 33;
            Fixture f;
            f.multi.enterMulti();
            f.deliver();
            if (isEdited)
            {
                f.multi.setValue(voiceSetting(1, "VOLUME"), EDITED);
                f.deliver();
            }
            model::XpanderMultiPatch saved;
            saved.setValue(voiceSetting(1, "VOLUME"), RESTORED);
            const auto bytes = saved.toByteArray(DEFAULT_NUMBER);
            const auto file = std::filesystem::temp_directory_path() / "xpl_multi_restore.syx";
            std::ofstream(file, std::ios::binary)
                .write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));

            WHEN("a bank is restored")
            {
                f.controller.restoreAllDataDumpToSynth(file.string(), [](int, int) { /* not looked at */ });
                f.deliver();
                std::filesystem::remove(file);

                THEN("the multi patch is read again, unless an edit would be lost")
                {
                    CHECK(f.multi.isActive());
                    CHECK(f.xpander.isMulti());
                    CHECK(f.xpander.number == DEFAULT_NUMBER);
                    CHECK(f.multi.patch().value(voiceSetting(1, "VOLUME")) == (isEdited ? EDITED : RESTORED));
                    CHECK(f.xpander.edited.value(voiceSetting(1, "VOLUME")) == (isEdited ? EDITED : RESTORED));
                    CHECK(f.multi.isEdited() == isEdited);
                }
            }
        }
    }
}
