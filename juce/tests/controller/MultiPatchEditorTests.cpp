#include <catch2/catch_test_macros.hpp>

#include "../support/SimulatedMultiXpander.hpp"
#include "common/midi/MockMidiBackend.hpp"
#include "xplorer/controller/XpanderController.hpp"

#include <chrono>
#include <thread>

using namespace xplorer;
using controller::PanelState;
using model::voiceSetting;
using model::zoneSetting;
using testing::SimulatedMultiXpander;

namespace
{
    constexpr auto SYNTH_OUT = "Synth Out";
    constexpr int DEFAULT_NUMBER = 12;

    /// A controller, its output given to a simulated Xpander.
    struct Fixture
    {
        explicit Fixture(bool startsInMulti = false) : xpander(startsInMulti)
        {
            backend.addOutputDevice(SYNTH_OUT);
            auto chosen = settingsService.allUsersSettings();
            chosen.midiConfig.smartAllNotesOff = false;
            chosen.midiConfig.defaultMultiPatchNumber = DEFAULT_NUMBER;
            chosen.midiConfig.multiEditDelay = 1;
            chosen.midiConfig.multiVoiceDelay = 1;
            chosen.midiConfig.multiModeDelay = 1;
            settingsService.saveSettings(chosen);
            controller.setParameterTransmitDelay(1);
            REQUIRE(controller.setSynthOutputDevice(SYNTH_OUT));
            controller.start();
        }
        ~Fixture() { controller.stop(); }
        Fixture(const Fixture&) = delete;
        Fixture& operator=(const Fixture&) = delete;

        /// Waits for what was asked, then gives it to the Xpander.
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
            return sent;
        }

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
                    REQUIRE_FALSE(f.xpander.requests.empty());
                    CHECK(f.xpander.requests.back() == std::pair{1, DEFAULT_NUMBER});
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
                CHECK(f.xpander.requests.back() == std::pair{1, 40});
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
