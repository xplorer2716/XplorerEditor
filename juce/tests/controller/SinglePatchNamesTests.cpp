#include <catch2/catch_test_macros.hpp>

#include "common/midi/MockMidiBackend.hpp"
#include "xplorer/controller/XpanderController.hpp"
#include "xplorer/model/XpanderSinglePatch.hpp"

#include <algorithm>
#include <chrono>
#include <thread>

using namespace xplorer;
using namespace std::chrono_literals;
using common::midi::MidiMessage;
using controller::SinglePatchNames;
using model::voiceSetting;

namespace
{
    constexpr auto SYNTH_OUT = "Synth Out";
    constexpr auto SYNTH_IN = "Synth In";

    std::vector<std::uint8_t> singleDump(int number, const std::string& name)
    {
        model::XpanderSinglePatch patch;
        patch.setPatchName(name);
        return patch.toByteArray(number);
    }

    /// Answers every request like an Xpander: single patch n is called "S n".
    struct Fixture
    {
        Fixture()
        {
            backend.addOutputDevice(SYNTH_OUT);
            backend.addInputDevice(SYNTH_IN);
            auto chosen = settingsService.allUsersSettings();
            chosen.midiConfig.smartAllNotesOff = false;
            chosen.midiConfig.multiEditDelay = 1;
            chosen.midiConfig.multiVoiceDelay = 1;
            chosen.midiConfig.multiModeDelay = 1;
            settingsService.saveSettings(chosen);
            controller.setParameterTransmitDelay(1);
            REQUIRE(controller.setSynthOutputDevice(SYNTH_OUT));
            REQUIRE(controller.setSynthInputDevice(SYNTH_IN));
            controller.multi().setEnabled(true);
            controller.setSinglePatchNameHandler([this](int number) { told.push_back(number); });
            shown.setValue(voiceSetting(1, "PATCH"), 41);
            shown.setValue(voiceSetting(2, "PATCH"), 7);
            shown.setValue(voiceSetting(3, "PATCH"), 41);
            controller.start();
            std::this_thread::sleep_for(20ms);
            backend.clearSentMessages(); // what the start sends
        }
        ~Fixture() { controller.stop(); }
        Fixture(const Fixture&) = delete;
        Fixture& operator=(const Fixture&) = delete;

        void inject(const std::vector<std::uint8_t>& bytes) { backend.injectIncoming(SYNTH_IN, MidiMessage::sysEx(bytes)); }

        /// Answers what was sent since; gives the numbers of the single patches asked.
        std::vector<int> answer()
        {
            std::vector<int> asked;
            const auto sent = backend.sentMessages(SYNTH_OUT);
            for (; _answered < sent.size(); ++_answered)
            {
                const auto& message = sent[_answered];
                if (message.size() == 7 && message[0] == 0xF0 && message[3] == 0x00)
                {
                    const int number = message[5];
                    if (message[4] == 0)
                    {
                        asked.push_back(number);
                        inject(singleDump(number, "S " + std::to_string(number)));
                    }
                    else
                    {
                        inject(shown.toByteArray(number));
                    }
                }
            }
            return asked;
        }

        std::vector<int> answerFor(std::chrono::milliseconds duration)
        {
            std::vector<int> all;
            const auto end = std::chrono::steady_clock::now() + duration;
            while (std::chrono::steady_clock::now() < end)
            {
                const auto asked = answer();
                all.insert(all.end(), asked.begin(), asked.end());
                std::this_thread::sleep_for(1ms);
            }
            return all;
        }

        /// Answers until this number of names was asked, or 20 s.
        std::vector<int> answerNames(std::size_t count)
        {
            std::vector<int> all;
            const auto end = std::chrono::steady_clock::now() + 20s;
            while (all.size() < count && std::chrono::steady_clock::now() < end)
            {
                const auto asked = answerFor(1ms);
                all.insert(all.end(), asked.begin(), asked.end());
            }
            return all;
        }

        /// The number of the name asked now and not answered.
        int waitForNameAsked()
        {
            const auto end = std::chrono::steady_clock::now() + 20s;
            while (std::chrono::steady_clock::now() < end)
            {
                const auto sent = backend.sentMessages(SYNTH_OUT);
                if (sent.size() > _answered && sent.back().size() == 7 && sent.back()[3] == 0x00 && sent.back()[4] == 0x00)
                {
                    return sent.back()[5];
                }
                std::this_thread::sleep_for(1ms);
            }
            return -1;
        }

        common::midi::MockMidiBackend backend;
        settings::InMemorySettingsService settingsService;
        controller::XpanderController controller{backend, settingsService, nullptr, "TEST"};
        model::XpanderMultiPatch shown;
        std::vector<int> told;

    private:
        std::size_t _answered = 0;
    };
}

SCENARIO("The names of the patch shown are asked first, one at a time", "[RQ-MLT-005][DEC-MLT-010]")
{
    GIVEN("no name known")
    {
        SinglePatchNames names;
        const auto start = SinglePatchNames::Clock::now();

        THEN("the numbers shown come first, then the others, each after the answer of the former")
        {
            CHECK(names.askNext({41, 7, 41}, start) == 41);
            CHECK_FALSE(names.askNext({41, 7, 41}, start + 500ms).has_value());
            CHECK(names.learn(41, "LEAD    "));
            CHECK(names.name(41) == "LEAD");
            CHECK(names.askNext({41, 7, 41}, start + 500ms) == 7);
            CHECK(names.learn(7, "BASS"));
            CHECK(names.askNext({41, 7, 41}, start + 500ms) == 0);
            CHECK_FALSE(names.name(0).has_value());
        }

        THEN("a synth that is silent three times is not asked any more, until it speaks")
        {
            CHECK(names.askNext({}, start) == 0);
            CHECK(names.askNext({}, start + 1s) == 0);
            CHECK(names.askNext({}, start + 2s) == 0);
            CHECK_FALSE(names.askNext({}, start + 3s).has_value());
            CHECK_FALSE(names.askNext({}, start + 60s).has_value());
            names.tryAgain();
            CHECK(names.askNext({}, start + 61s) == 0);
        }

        THEN("a late answer is still known to be for its name, unless the patch is asked for itself")
        {
            CHECK(names.askNext({41}, start) == 41);
            CHECK(names.isAsked(41, start + 5s));
            CHECK_FALSE(names.isAsked(7, start + 5s));
            names.giveUp(41);
            CHECK_FALSE(names.isAsked(41, start + 5s));
        }

        THEN("an impossible number, which a patch never programmed can hold, is not asked")
        {
            CHECK(names.askNext({127, 7}, start) == 7);
            CHECK_FALSE(names.learn(127, "X"));
            CHECK_FALSE(names.name(127).has_value());
        }
    }

    GIVEN("a known name")
    {
        SinglePatchNames names;
        names.learn(3, "OLD");

        THEN("the same one is not new, another one is, and a forgotten one is asked again")
        {
            CHECK_FALSE(names.learn(3, "OLD     "));
            CHECK(names.learn(3, "NEW"));
            names.forget(3);
            CHECK(names.askNext({3}, SinglePatchNames::Clock::now()) == 3);
        }
    }
}

SCENARIO("The names are read in multi mode while nothing else is sent", "[RQ-MLT-005][DEC-MLT-010]")
{
    GIVEN("the multi mode entered")
    {
        Fixture f;
        f.controller.multi().enterMulti();

        WHEN("the Xpander answers")
        {
            auto asked = f.answerNames(100);
            const auto more = f.answerFor(100ms);
            asked.insert(asked.end(), more.begin(), more.end());

            THEN("the patches of the voices come first, and each of the 100 is asked once and told")
            {
                REQUIRE(asked.size() == 100);
                CHECK(asked[0] == 41);
                CHECK(asked[1] == 7);
                CHECK(f.controller.singlePatchNames().name(41) == "S 41");
                CHECK(f.controller.singlePatchNames().name(99) == "S 99");
                CHECK(f.told.size() == 100);
            }
        }
    }

    GIVEN("the single mode")
    {
        Fixture f;
        THEN("no name is asked") { CHECK(f.answerFor(100ms).empty()); }
    }
}

SCENARIO("An edit goes before the names", "[RQ-MLT-005]")
{
    GIVEN("names being read")
    {
        Fixture f;
        f.controller.multi().enterMulti();
        REQUIRE(f.answerNames(3).size() >= 3);
        const auto before = f.backend.sentMessages(SYNTH_OUT).size();

        WHEN("five volumes change")
        {
            for (int voice = 1; voice <= 5; ++voice)
            {
                REQUIRE(f.controller.multi().setValue(voiceSetting(voice, "VOLUME"), 10));
            }
            f.answerFor(400ms);

            THEN("once the first is sent, no name is asked until the last one")
            {
                const auto sent = f.backend.sentMessages(SYNTH_OUT);
                std::vector<char> kinds; // e for an edit, n for a name
                for (std::size_t i = before; i < sent.size(); ++i)
                {
                    if (sent[i].size() == 12)
                    {
                        kinds.push_back('e');
                    }
                    else if (sent[i].size() == 7 && sent[i][3] == 0x00)
                    {
                        kinds.push_back('n');
                    }
                }
                const auto first = std::ranges::find(kinds, 'e');
                REQUIRE(kinds.end() - first >= 5);
                CHECK(std::all_of(first, first + 5, [](char kind) { return kind == 'e'; }));
            }
        }
    }
}

SCENARIO("A single patch read for its name never replaces the edited one", "[RQ-MLT-005][RQ-MLT-017][DEC-MLT-010]")
{
    GIVEN("a name asked, then the single mode before the answer")
    {
        Fixture f;
        f.controller.multi().enterMulti();
        REQUIRE(f.answerNames(2).size() >= 2);
        const int asked = f.waitForNameAsked();
        REQUIRE(asked >= 0);
        f.controller.multi().enterSingle();
        std::this_thread::sleep_for(60ms);
        const auto before = f.controller.patchBytes();

        WHEN("the answer comes")
        {
            f.inject(singleDump(asked, "LATE"));
            THEN("its name is known, and the edited patch did not change")
            {
                CHECK(f.controller.singlePatchNames().name(asked) == "LATE");
                CHECK(f.controller.patchBytes() == before);
            }
        }

        WHEN("this very patch is then selected in single mode, and comes")
        {
            f.controller.sendProgramChangeAndGetSinglePatchFromSynth(asked);
            f.inject(singleDump(asked, "WANTED"));
            THEN("it is the edited patch") { CHECK(f.controller.toneName() == "WANTED  "); }
        }
    }
}

SCENARIO("A patch written changes its name", "[RQ-MLT-005]")
{
    GIVEN("single patch 5 known")
    {
        Fixture f;
        f.inject(singleDump(5, "FIVE"));
        REQUIRE(f.controller.singlePatchNames().name(5) == "FIVE");

        WHEN("the edited patch is stored there by the application")
        {
            f.controller.setToneName("MINE");
            f.controller.storeSinglePatchToSynth(5);
            THEN("its new name is known without asking") { CHECK(f.controller.singlePatchNames().name(5) == "MINE"); }
        }

        WHEN("STORE 05 is pressed on the panel")
        {
            f.inject({0xF0, 0x10, 0x02, 0x07, 0x05, 0xF7});
            THEN("the name is to be read again") { CHECK_FALSE(f.controller.singlePatchNames().name(5).has_value()); }
        }
    }
}
