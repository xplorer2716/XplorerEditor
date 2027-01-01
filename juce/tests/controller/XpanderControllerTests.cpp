#include <catch2/catch_test_macros.hpp>

#include "xplorer/controller/XpanderController.hpp"
#include "common/midi/MockMidiBackend.hpp"
#include "xpl/util/EnumUtils.hpp"

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <thread>

using namespace xplorer;
using namespace common::midi;
using controller::XpanderController;

namespace
{
    constexpr auto SYNTH_IN = "Synth In";
    constexpr auto SYNTH_OUT = "Synth Out";

    std::vector<std::uint8_t> readFixture()
    {
        std::ifstream stream(std::string(XPL_FIXTURES_DIR) + "/single_patch_oberheim.syx", std::ios::binary);
        REQUIRE(stream.good());
        return std::vector<std::uint8_t>(std::istreambuf_iterator<char>(stream), {});
    }

    std::vector<std::uint8_t> fixturePatchDump()
    {
        auto bytes = readFixture();
        bytes.resize(399); // first frame only: the single-patch program dump
        return bytes;
    }

    struct Fixture
    {
        Fixture()
        {
            backend.addInputDevice(SYNTH_IN);
            backend.addOutputDevice(SYNTH_OUT);
            // deterministic sequences: no smart all-notes-off unless a test enables it
            auto settingsCopy = settingsService.allUsersSettings();
            settingsCopy.midiConfig.smartAllNotesOff = false;
            settingsService.saveSettings(settingsCopy);
            controller.setParameterTransmitDelay(1);
            REQUIRE(controller.setSynthOutputDevice(SYNTH_OUT));
            REQUIRE(controller.setSynthInputDevice(SYNTH_IN));
        }

        ~Fixture() { controller.stop(); }

        bool waitForSentCount(std::size_t count)
        {
            for (int i = 0; i < 1000; ++i)
            {
                if (backend.sentMessages(SYNTH_OUT).size() >= count)
                {
                    return true;
                }
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
            return false;
        }

        /// A page select, shorter, can come before the parameter. [RQ-CTL-020, RQ-VST-037]
        bool waitForParameterValue(int value)
        {
            constexpr std::size_t OPCODE_INDEX = 3;
            constexpr std::size_t VALUE_INDEX = 9;
            constexpr int PARAMETER_EDIT = 0x0A;
            constexpr int ATTEMPTS = 5000;
            for (int i = 0; i < ATTEMPTS; ++i)
            {
                const auto sent = backend.sentMessages(SYNTH_OUT);
                if (std::ranges::any_of(sent, [&](const auto& message)
                                        { return message.size() > VALUE_INDEX && message[OPCODE_INDEX] == PARAMETER_EDIT
                                                 && message[VALUE_INDEX] == value; }))
                {
                    return true;
                }
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
            return false;
        }

        MockMidiBackend backend;
        settings::InMemorySettingsService settingsService;
        XpanderController controller{backend, settingsService, nullptr, "XPLORER TEST 1.0"};
    };
}

SCENARIO("The worker sends a page select before a parameter of another page", "[RQ-CTL-020]")
{
    GIVEN("a started controller (synchronized on VCO_1_X after first start)")
    {
        Fixture f;
        f.controller.start();
        f.backend.clearSentMessages();

        WHEN("a VCF page parameter changes")
        {
            REQUIRE(f.controller.setParameter("VCF_FREQ", 42));

            THEN("a page-select frame precedes the parameter frame")
            {
                REQUIRE(f.waitForSentCount(2));
                const auto sent = f.backend.sentMessages(SYNTH_OUT);
                CHECK(sent[0][3] == 0x0B); // page select opcode
                CHECK(sent[0][4] == xpl::util::toUnderlying(model::EnumPages::VCF_VCA_X));
                CHECK(sent[1][3] == 0x0A); // parameter edit opcode
                CHECK(sent[1][9] == 42);
            }
        }

        WHEN("a second parameter of the same page follows")
        {
            REQUIRE(f.controller.setParameter("VCF_FREQ", 10));
            REQUIRE(f.waitForSentCount(2));
            f.backend.clearSentMessages();
            REQUIRE(f.controller.setParameter("VCF_RES", 20));

            THEN("no extra page select is sent")
            {
                REQUIRE(f.waitForSentCount(1));
                const auto sent = f.backend.sentMessages(SYNTH_OUT);
                CHECK(sent[0][3] == 0x0A);
            }
        }
    }
}

SCENARIO("Selecting a page directly sends and tracks that page, not a stale one", "[RQ-CTL-028]")
{
    GIVEN("a started controller (synchronized on VCO_1_X after first start)")
    {
        Fixture f;
        f.controller.start();
        f.backend.clearSentMessages();

        WHEN("the UI selects ENV_3 directly, with no prior parameter edit")
        {
            f.controller.sendPageUpdate(xpl::util::toUnderlying(model::EnumPages::ENV_3), 0);

            THEN("the page-select frame targets ENV_3 (the selected page), not VCO_1_X")
            {
                REQUIRE(f.waitForSentCount(1));
                const auto sent = f.backend.sentMessages(SYNTH_OUT);
                CHECK(sent[0][3] == 0x0B); // page select opcode
                CHECK(sent[0][4] == xpl::util::toUnderlying(model::EnumPages::ENV_3));
                CHECK(sent[0][5] == 0); // sub-page
            }
        }

        WHEN("a page is selected and forceSendPageSubPage is called afterwards (e.g. a display resync)")
        {
            f.controller.sendPageUpdate(xpl::util::toUnderlying(model::EnumPages::ENV_3), 0);
            REQUIRE(f.waitForSentCount(1));
            f.backend.clearSentMessages();

            f.controller.forceSendPageSubPage();

            THEN("it re-sends the newly selected page, proving the tracked page was updated")
            {
                REQUIRE(f.waitForSentCount(1));
                const auto sent = f.backend.sentMessages(SYNTH_OUT);
                CHECK(sent[0][4] == xpl::util::toUnderlying(model::EnumPages::ENV_3));
            }
        }
    }
}

SCENARIO("A patch file that cannot be read leaves the editor working", "[RQ-VST-037]")
{
    GIVEN("a started controller and a truncated patch file")
    {
        constexpr int CUTOFF = 42;
        constexpr int NEXT_CUTOFF = 43;
        constexpr std::size_t TRUNCATED_LENGTH = 200;
        const auto path = std::filesystem::temp_directory_path() / "xpl_truncated_patch.syx";
        auto bytes = fixturePatchDump();
        bytes.resize(TRUNCATED_LENGTH);
        bytes.back() = 0xF7;
        std::ofstream(path, std::ios::binary)
            .write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
        Fixture f;
        f.controller.start();
        REQUIRE(f.controller.setParameter("VCF_FREQ", CUTOFF));
        REQUIRE(f.waitForSentCount(2));

        WHEN("the user opens it")
        {
            CHECK_THROWS(f.controller.loadXplorerTone(path.string()));
            f.backend.clearSentMessages();

            THEN("the sound stays and the next edit is sent")
            {
                CHECK(f.controller.getParameter("VCF_FREQ")->value() == CUTOFF);
                CHECK(f.controller.isRunning());
                CHECK(f.controller.setParameter("VCF_FREQ", NEXT_CUTOFF));
                CHECK(f.waitForParameterValue(NEXT_CUTOFF));
            }
        }
        std::filesystem::remove(path);
    }
}

SCENARIO("A single patch dump from the synth reloads the edited tone", "[RQ-CTL-021]")
{
    GIVEN("a started controller and the OBERHEIM dump")
    {
        Fixture f;
        f.controller.start();
        int fullToneEvents = 0;
        std::string receivedName;
        f.controller.setFullToneChangeHandler(
            [&fullToneEvents, &receivedName](const controller::FullToneChangeEvent& event) // [RQ-QLT-015]
            {
                ++fullToneEvents;
                receivedName = std::string(); // name is not in the map; check via controller
                (void)event;
            });

        WHEN("the synth sends the dump")
        {
            f.backend.injectIncoming(SYNTH_IN, MidiMessage::sysEx(fixturePatchDump()));

            THEN("the tone is reloaded and the full-tone event raised")
            {
                CHECK(fullToneEvents == 1);
                CHECK(f.controller.toneName() == "OBERHEIM");
                CHECK(f.controller.isRunning());
            }
        }
    }
}

SCENARIO("Panel edits (page edit follows) update the matching parameter", "[RQ-CTL-022][RQ-CTL-023]")
{
    GIVEN("a controller whose current page tracks the synth")
    {
        Fixture f;
        f.controller.start();
        std::vector<std::pair<std::string, int>> notified;
        f.controller.setAutomationParameterChangeHandler(
            [&notified](const std::string& name, int value) { notified.emplace_back(name, value); }); // [RQ-QLT-015]

        // synth selects VCF_VCA page, sub-page 0
        const std::vector<std::uint8_t> pageSelect{
            0xF0, 0x10, 0x02, 0x0B, static_cast<std::uint8_t>(xpl::util::toUnderlying(model::EnumPages::VCF_VCA_X)), 0x00, 0xF7};
        f.backend.injectIncoming(SYNTH_IN, MidiMessage::sysEx(pageSelect));

        WHEN("the synth sends a button edit for VCF_FREQ")
        {
            const auto* parameter =
                dynamic_cast<const model::XpanderParameter*>(f.controller.getParameter("VCF_FREQ"));
            REQUIRE(parameter != nullptr);
            const auto buttonId = static_cast<std::uint8_t>(parameter->buttonId());
            const std::vector<std::uint8_t> pageEdit{
                0xF0, 0x10, 0x02, 0x0A, 0x00, buttonId, 0x00, 0x00, 0x00, 33, 0x00, 0xF7};
            f.backend.injectIncoming(SYNTH_IN, MidiMessage::sysEx(pageEdit));

            THEN("the parameter takes the value without echoing back (changed stays clear)")
            {
                CHECK(f.controller.getParameter("VCF_FREQ")->value() == 33);
                CHECK_FALSE(f.controller.getParameter("VCF_FREQ")->changed());
                REQUIRE(notified.size() == 1);
                CHECK(notified[0] == std::pair<std::string, int>{"VCF_FREQ", 33});
            }
        }
    }
}

SCENARIO("Program change up/down SysEx track the synth program", "[RQ-CTL-024]")
{
    GIVEN("a controller at program 99 (default editing program)")
    {
        Fixture f;
        f.controller.start();
        REQUIRE(f.controller.currentProgramNumber() == 99);
        f.backend.clearSentMessages();

        WHEN("the synth sends program-down")
        {
            const std::vector<std::uint8_t> down{0xF0, 0x10, 0x02, 0x0E, 0x08, 0xF7};
            f.backend.injectIncoming(SYNTH_IN, MidiMessage::sysEx(down));

            THEN("the program decrements and a dump request for it goes out")
            {
                CHECK(f.controller.currentProgramNumber() == 98);
                const auto sent = f.backend.sentMessages(SYNTH_OUT);
                REQUIRE(sent.size() == 1);
                CHECK(sent[0][3] == 0x00);
                CHECK(sent[0][5] == 98);
            }
        }

        WHEN("the synth sends program-up (wraps 99 -> 0)")
        {
            const std::vector<std::uint8_t> up{0xF0, 0x10, 0x02, 0x0E, 0x04, 0xF7};
            f.backend.injectIncoming(SYNTH_IN, MidiMessage::sysEx(up));

            THEN("the program wraps to 0")
            {
                CHECK(f.controller.currentProgramNumber() == 0);
            }
        }
    }
}

SCENARIO("Modulation edit follows from the synth updates the local matrix", "[RQ-CTL-025]")
{
    GIVEN("a controller with the synth on the VCO1 frequency destination page")
    {
        Fixture f;
        f.controller.start();
        std::vector<controller::ModulationEntryChangeEvent> events;
        f.controller.setModulationEntryChangeHandler(
            [&events](const controller::ModulationEntryChangeEvent& event) { events.push_back(event); }); // [RQ-QLT-015]

        const auto pageSubPage = model::PAGE_SUBPAGE_FOR_MODULATION_DESTINATION[
            static_cast<std::size_t>(xpl::util::toUnderlying(model::EnumModulationDestinations::VCO1_FRQ))];
        const std::vector<std::uint8_t> pageSelect{
            0xF0, 0x10, 0x02, 0x0B, static_cast<std::uint8_t>(xpl::util::toUnderlying(pageSubPage.page)),
            static_cast<std::uint8_t>(pageSubPage.subPage), 0xF7};
        f.backend.injectIncoming(SYNTH_IN, MidiMessage::sysEx(pageSelect));

        WHEN("the synth adds LFO1 as source")
        {
            const auto lfo1 = static_cast<std::uint8_t>(xpl::util::toUnderlying(model::EnumModulationSourcesModMatrix::LFO1));
            const std::vector<std::uint8_t> addSource{
                0xF0, 0x10, 0x02, 0x0F, 0x00, 0x00, 0x00,
                static_cast<std::uint8_t>(xpl::util::toUnderlying(model::EnumModulationEditCommands::ADDSOURCE)), 0x00,
                lfo1, 0x00, 0xF7};
            f.backend.injectIncoming(SYNTH_IN, MidiMessage::sysEx(addSource));

            THEN("entry 1 carries LFO1 -> VCO1_FRQ and the event is raised")
            {
                const auto& entry = f.controller.getModulationEntryByNumber(1);
                CHECK(entry.source == model::EnumModulationSourcesModMatrix::LFO1);
                CHECK(entry.destination == model::EnumModulationDestinations::VCO1_FRQ);
                REQUIRE(events.size() == 1);
                CHECK(events[0].entryNumber == 1);
                CHECK(events[0].parameter == controller::EnumModulationParameter::ALL);
            }
        }
    }
}

namespace
{
    // Wire form of a modulation-edit-follows value: a low byte and a high byte,
    // where a high byte of 1 marks a negative value stored as (0x80 + value).
    // [RQ-CTL-025]
    constexpr int MOD_EDIT_SIGNED_VALUE_BIAS = 0x80;
    constexpr std::uint8_t MOD_EDIT_NEGATIVE_HIGH_BYTE = 0x01;
    constexpr int MOD_EDIT_NO_SOURCE_NUMBER = 0;

    std::vector<std::uint8_t> vco1FrequencyPageSelect()
    {
        const auto pageSubPage = model::PAGE_SUBPAGE_FOR_MODULATION_DESTINATION[
            static_cast<std::size_t>(xpl::util::toUnderlying(model::EnumModulationDestinations::VCO1_FRQ))];
        return {0xF0, 0x10, 0x02, 0x0B, static_cast<std::uint8_t>(xpl::util::toUnderlying(pageSubPage.page)),
                static_cast<std::uint8_t>(pageSubPage.subPage), 0xF7};
    }

    std::vector<std::uint8_t> modulationEditFrame(int idSource, model::EnumModulationEditCommands command, int value)
    {
        const bool negative = value < 0;
        const auto low = static_cast<std::uint8_t>(negative ? MOD_EDIT_SIGNED_VALUE_BIAS + value : value);
        const std::uint8_t high = negative ? MOD_EDIT_NEGATIVE_HIGH_BYTE : 0x00;
        return {0xF0, 0x10, 0x02, 0x0F, 0x00, static_cast<std::uint8_t>(idSource), 0x00,
                static_cast<std::uint8_t>(xpl::util::toUnderlying(command)), 0x00, low, high, 0xF7};
    }
}

// Traceability: TASK-QLT-013 (the command switch moved out of
// handleModulationEditFromSynth, which only ADDSOURCE exercised before).
SCENARIO("Each modulation edit command from the synth changes the targeted entry",
         "[RQ-CTL-025][RQ-QLT-017]")
{
    using model::EnumModulationEditCommands;
    using model::EnumModulationSourcesModMatrix;
    using controller::EnumModulationParameter;

    GIVEN("entry 1 routes LFO1 to VCO1 frequency, with amount 0 and quantize off")
    {
        Fixture f;
        f.controller.start();
        std::vector<controller::ModulationEntryChangeEvent> events;
        f.controller.setModulationEntryChangeHandler(
            [&events](const controller::ModulationEntryChangeEvent& event) { events.push_back(event); });
        f.backend.injectIncoming(SYNTH_IN, MidiMessage::sysEx(vco1FrequencyPageSelect()));
        f.backend.injectIncoming(
            SYNTH_IN,
            MidiMessage::sysEx(modulationEditFrame(MOD_EDIT_NO_SOURCE_NUMBER, EnumModulationEditCommands::ADDSOURCE,
                                                   xpl::util::toUnderlying(EnumModulationSourcesModMatrix::LFO1))));
        const auto& entry = f.controller.getModulationEntryByNumber(1);
        const int idSource = entry.idSource;
        events.clear();
        const auto edit = [&f, idSource](EnumModulationEditCommands command, int value)
        { f.backend.injectIncoming(SYNTH_IN, MidiMessage::sysEx(modulationEditFrame(idSource, command, value))); };

        WHEN("the synth changes the source to LFO2")
        {
            edit(EnumModulationEditCommands::CHANGESOURCE,
                 xpl::util::toUnderlying(EnumModulationSourcesModMatrix::LFO2));

            THEN("the entry carries LFO2 and a source-changed event is raised")
            {
                CHECK(entry.source == EnumModulationSourcesModMatrix::LFO2);
                REQUIRE(events.size() == 1);
                CHECK(events[0].entryNumber == 1);
                CHECK(events[0].parameter == EnumModulationParameter::MODULATIONSOURCE);
            }
        }

        WHEN("the synth deletes the source")
        {
            edit(EnumModulationEditCommands::DELETESOURCE, 0);

            THEN("the entry is reset to no source and a source-changed event is raised")
            {
                CHECK(entry.source == EnumModulationSourcesModMatrix::NONE);
                REQUIRE(events.size() == 1);
                CHECK(events[0].parameter == EnumModulationParameter::MODULATIONSOURCE);
            }
        }

        WHEN("the synth dials the amount up by 5 then down by 3")
        {
            edit(EnumModulationEditCommands::DIALVALUEAMOUNTOFCHANGE, 5);
            edit(EnumModulationEditCommands::DIALVALUEAMOUNTOFCHANGE, -3);

            THEN("the amount follows both steps and an amount-changed event is raised each time")
            {
                CHECK(entry.amount() == 2);
                REQUIRE(events.size() == 2);
                CHECK(events[0].parameter == EnumModulationParameter::MODULATIONAMOUNT);
                CHECK(events[1].parameter == EnumModulationParameter::MODULATIONAMOUNT);
            }
        }

        WHEN("the synth sets the quantize")
        {
            edit(EnumModulationEditCommands::SETQUANTIZE, 1);

            THEN("quantize is on and a quantize-changed event is raised")
            {
                CHECK(entry.quantize() == 1);
                REQUIRE(events.size() == 1);
                CHECK(events[0].parameter == EnumModulationParameter::MODULATIONQUANTIZE);
            }
        }

        WHEN("the synth toggles the quantize twice")
        {
            edit(EnumModulationEditCommands::TOGGLEQUANTIZE, 0);
            const int afterFirstToggle = entry.quantize();
            edit(EnumModulationEditCommands::TOGGLEQUANTIZE, 0);

            THEN("quantize goes on then off again, with an event each time")
            {
                CHECK(afterFirstToggle == 1);
                CHECK(entry.quantize() == 0);
                REQUIRE(events.size() == 2);
                CHECK(events[0].parameter == EnumModulationParameter::MODULATIONQUANTIZE);
                CHECK(events[1].parameter == EnumModulationParameter::MODULATIONQUANTIZE);
            }
        }

        WHEN("the synth sends an unsigned value of 10 to a positive amount")
        {
            edit(EnumModulationEditCommands::SETUNSIGNEDVALUE, 10);

            THEN("the amount is +10")
            {
                CHECK(entry.amount() == 10);
                REQUIRE(events.size() == 1);
                CHECK(events[0].parameter == EnumModulationParameter::MODULATIONAMOUNT);
            }
        }

        WHEN("the synth sends an unsigned value of 10 to a negative amount")
        {
            edit(EnumModulationEditCommands::DIALVALUEAMOUNTOFCHANGE, -5);
            edit(EnumModulationEditCommands::SETUNSIGNEDVALUE, 10);

            THEN("the amount keeps its sign and becomes -10")
            {
                CHECK(entry.amount() == -10);
                CHECK(events.size() == 2);
            }
        }

        WHEN("the synth flips the sign of a positive amount to negative")
        {
            edit(EnumModulationEditCommands::DIALVALUEAMOUNTOFCHANGE, 5);
            edit(EnumModulationEditCommands::SETSIGN, 1);

            THEN("the amount becomes -5 and an amount-changed event is raised")
            {
                CHECK(entry.amount() == -5);
                REQUIRE(events.size() == 2);
                CHECK(events[1].parameter == EnumModulationParameter::MODULATIONAMOUNT);
            }
        }

        WHEN("the synth sets a sign that the amount already has")
        {
            edit(EnumModulationEditCommands::DIALVALUEAMOUNTOFCHANGE, 5);
            edit(EnumModulationEditCommands::SETSIGN, 0);

            THEN("the amount is unchanged and no further event is raised")
            {
                CHECK(entry.amount() == 5);
                CHECK(events.size() == 1);
            }
        }
    }
}

SCENARIO("Storing a patch sends tone, store command and resynchronizes", "[RQ-CTL-006]")
{
    GIVEN("a started controller")
    {
        Fixture f;
        f.controller.start();
        f.backend.clearSentMessages();

        WHEN("storing into program 12")
        {
            f.controller.storeSinglePatchToSynth(12);

            THEN("the sequence is: full tone (399 B), store 0x07, program change, page select, dump request")
            {
                const auto sent = f.backend.sentMessages(SYNTH_OUT);
                REQUIRE(sent.size() >= 3);
                CHECK(sent[0].size() == 399);
                CHECK(sent[0][5] == 12); // program byte of the dump
                CHECK(sent[1][3] == 0x07);
                CHECK(sent[1][4] == 12);
                CHECK(f.controller.currentProgramNumber() == 12);
            }
        }
    }
}

SCENARIO("Clipboard pastes a page family instance onto another", "[RQ-CTL-040]")
{
    GIVEN("a controller with distinct ENV_1 values")
    {
        Fixture f;
        REQUIRE(f.controller.setParameter("ENV_1_ATTACK", 17));
        REQUIRE(f.controller.setParameter("ENV_1_DECAY", 23));
        f.controller.setClipboardSource("ENV_1");

        THEN("eligibility follows the reference rules")
        {
            CHECK(f.controller.canClipboardPasteTo("ENV_3"));
            CHECK_FALSE(f.controller.canClipboardPasteTo("ENV_1")); // same instance
            CHECK_FALSE(f.controller.canClipboardPasteTo("LFO_2")); // other family
        }

        WHEN("pasting to ENV_3")
        {
            f.controller.pasteClipboardTo("ENV_3");

            THEN("ENV_3 got ENV_1's values")
            {
                CHECK(f.controller.getParameter("ENV_3_ATTACK")->value() == 17);
                CHECK(f.controller.getParameter("ENV_3_DECAY")->value() == 23);
            }
        }
    }
}

SCENARIO("The first start synchronizes on the editing patch, later starts do not",
         "[RQ-BUG-003][RQ-CTL-006]")
{
    // Every consequence of ADR-BUG-002 rests on this once-only branch: the
    // application had never called start(), so it stayed armed and fired from
    // the trailing start() of whichever tone-mutating operation ran first,
    // overwriting that operation's own result.
    // [RQ-BUG-003, ADR-BUG-002 (DEC-BUG-006)]
    GIVEN("a controller that has never been started, on a known editing patch")
    {
        Fixture f;
        constexpr int EDITING_PROGRAM = 42;
        f.controller.setEditingProgramNumber(EDITING_PROGRAM);
        f.backend.clearSentMessages();

        WHEN("it is started for the first time")
        {
            f.controller.start();

            THEN("the current patch is aligned on the editing one")
            {
                CHECK(f.controller.currentProgramNumber() == EDITING_PROGRAM);
            }

            AND_THEN("a program change and a dump request go out for it")
            {
                // Three frames: sendProgramChangeToSynthOutput emits the
                // program change and then re-selects page VCO_1_X, and the
                // dump request follows.
                REQUIRE(f.waitForSentCount(3));
                const auto sent = f.backend.sentMessages(SYNTH_OUT);
                REQUIRE(sent.size() >= 3);
                CHECK(sent[0].command() == common::midi::ChannelCommand::ProgramChange);
                CHECK(sent[0].data1() == EDITING_PROGRAM);
                CHECK(sent[1][3] == 0x0B); // page select opcode
                CHECK(sent[2][3] == 0x00); // single-patch dump request opcode
                CHECK(sent[2][5] == EDITING_PROGRAM); // F0 10 02 00 00 <prog> F7
            }
        }

        WHEN("it is started a second time")
        {
            f.controller.start();
            REQUIRE(f.waitForSentCount(3));
            f.backend.clearSentMessages();
            f.controller.start();

            THEN("nothing further is requested from the synth")
            {
                // The trailing start() of loadTone / randomizeTone / morphTones
                // and friends lands here, and must stay silent.
                CHECK(f.backend.sentMessages(SYNTH_OUT).empty());
            }
        }
    }
}

SCENARIO("Synth utilities emit the reference byte frames", "[RQ-CTL-060][RQ-CTL-061][RQ-CTL-062]")
{
    GIVEN("a controller")
    {
        Fixture f;

        WHEN("sending a tune request")
        {
            f.controller.sendTuneRequestToSynth();

            THEN("the bare Tune Request status byte goes out, not wrapped in SysEx")
            {
                // Oberheim spec: Tune Request (F6H) is a System Common byte
                // sent alone, never SysEx-wrapped. [RQ-CTL-060] (corrected
                // 2026-09-06, issue #82 — assertion lagged behind f0f178b's fix)
                const auto sent = f.backend.sentMessages(SYNTH_OUT);
                REQUIRE(sent.size() == 1);
                CHECK(sent[0].toBytes() == std::vector<std::uint8_t>{0xF6});
            }
        }

        WHEN("smart all-notes-off is enabled and the controller stops")
        {
            auto settingsCopy = f.settingsService.allUsersSettings();
            settingsCopy.midiConfig.smartAllNotesOff = true;
            settingsCopy.midiConfig.midiChannel = 3;
            f.settingsService.saveSettings(settingsCopy);
            f.backend.clearSentMessages();
            f.controller.stop();

            THEN("CC 123 is sent on the configured channel")
            {
                const auto sent = f.backend.sentMessages(SYNTH_OUT);
                REQUIRE(sent.size() == 1);
                CHECK(sent[0][0] == 0xB3);
                CHECK(sent[0].data1() == 123);
            }
        }

        WHEN("greeting an Xpander, then a Matrix-12")
        {
            f.controller.sendGreetingsToSynth();
            const auto xpanderFrames = f.backend.sentMessages(SYNTH_OUT);
            REQUIRE(xpanderFrames.size() == 3); // display off, on, text
            CHECK(xpanderFrames[0][3] == 0x05);

            auto settingsCopy = f.settingsService.allUsersSettings();
            settingsCopy.midiConfig.synthTypeIsMatrix12 = true;
            f.settingsService.saveSettings(settingsCopy);
            f.backend.clearSentMessages();
            f.controller.sendGreetingsToSynth();

            THEN("the display command switches from 0x05 to 0x06 and the text is uppercased")
            {
                const auto m12Frames = f.backend.sentMessages(SYNTH_OUT);
                REQUIRE(m12Frames.size() == 3);
                CHECK(m12Frames[0][3] == 0x06);
                CHECK(m12Frames[2][4] == 0x01); // display text opcode
                CHECK(m12Frames[2].size() == 5 + 80 + 1);
                CHECK(m12Frames[2][5] == 'X'); // "XPLORER TEST 1.0"
            }
        }
    }
}

SCENARIO("Test display sends every reference glyph across both VFD lines", "[RQ-GUI-082]")
{
    GIVEN("a controller")
    {
        Fixture f;

        WHEN("running the display character test")
        {
            f.controller.sendDisplayCharacterTestToSynth("ABCDEFGHIJKLMNOPQRSTUVWXYZ", "0123456789<>()[]/+-*$'");

            THEN("display off, on, then the character-test text are sent")
            {
                const auto sent = f.backend.sentMessages(SYNTH_OUT);
                REQUIRE(sent.size() == 3);
                REQUIRE(sent[2].size() == 5 + 80 + 1);
            }

            AND_THEN("line 1 is the uppercase alphabet")
            {
                const auto sent = f.backend.sentMessages(SYNTH_OUT);
                const std::string expected = "ABCDEFGHIJKLMNOPQRSTUVWXYZ";
                for (std::size_t i = 0; i < expected.size(); ++i)
                {
                    CHECK(sent[2][5 + i] == static_cast<std::uint8_t>(expected[i]));
                }
            }

            AND_THEN("line 2 is the digits followed by the reference symbol set")
            {
                const auto sent = f.backend.sentMessages(SYNTH_OUT);
                const std::string expected = "0123456789<>()[]/+-*$'";
                for (std::size_t i = 0; i < expected.size(); ++i)
                {
                    CHECK(sent[2][5 + 40 + i] == static_cast<std::uint8_t>(expected[i]));
                }
            }
        }
    }
}

// Traceability: TASK-QLT-020 (the message parameter became a std::string_view).
SCENARIO("The type-writer message reveals one more character per frame", "[RQ-CTL-061][RQ-QLT-019]")
{
    GIVEN("a controller")
    {
        Fixture f;

        WHEN("typing out a two-character message")
        {
            f.controller.sendTypeWriterMessageToSynth("AB");

            THEN("display off and on are followed by an empty, a one-character and a two-character frame")
            {
                const auto sent = f.backend.sentMessages(SYNTH_OUT);
                REQUIRE(sent.size() == 5);
                CHECK(sent[2][5] == ' ');
                CHECK(sent[3][5] == 'A');
                CHECK(sent[3][6] == ' ');
                CHECK(sent[4][5] == 'A');
                CHECK(sent[4][6] == 'B');
            }
        }
    }
}

SCENARIO("Modulation-matrix source/destination availability follows the 6-source cap",
         "[RQ-GUI-016][RQ-CTL-030]")
{
    GIVEN("six entries already sourced to the same destination")
    {
        Fixture f;
        for (int entryNumber = 1; entryNumber <= 6; ++entryNumber)
        {
            f.controller.changeModulationSource(
                xpl::util::toUnderlying(model::EnumModulationSourcesModMatrix::LFO1), 10, 0,
                xpl::util::toUnderlying(model::EnumModulationDestinations::VCF_FRQ), entryNumber);
        }
        // Entry 7 already targets the now-saturated destination but has no
        // source of its own -- the real shape of "this row can't add a 7th"
        // (sourceAvailabilityForEntry reads the ROW'S OWN destination, not
        // just "is anything, anywhere, saturated").
        f.controller.changeModulationDestination(
            xpl::util::toUnderlying(model::EnumModulationSourcesModMatrix::NONE), 0, 0,
            xpl::util::toUnderlying(model::EnumModulationDestinations::VCO1_FRQ),
            xpl::util::toUnderlying(model::EnumModulationDestinations::VCF_FRQ), 7);
        // Entry 8 stays untouched (default destination, no source): the
        // control for "excluded from a row that is NOT itself pointed at
        // the saturated destination".
        REQUIRE(f.controller.getModulationEntryByNumber(8).source
                == model::EnumModulationSourcesModMatrix::NONE);

        THEN("the cap is reported reached for that destination")
        {
            CHECK(f.controller.isMaxSourceCountForDestinationReached(model::EnumModulationDestinations::VCF_FRQ));
        }

        THEN("entry 7, pointed at the saturated destination with no source of its own, cannot pick one")
        {
            CHECK_FALSE(f.controller.sourceAvailabilityForEntry(7));
        }

        THEN("one of the six entries already contributing a source remains editable")
        {
            // Not adding a 7th -- changing which of the 6 this row uses.
            CHECK(f.controller.sourceAvailabilityForEntry(1));
        }

        THEN("the saturated destination is absent from entry 8's available list")
        {
            const auto available = f.controller.getAvailableModulationDestinationsForEntry(8);
            CHECK(std::find(available.begin(), available.end(),
                            model::EnumModulationDestinations::VCF_FRQ)
                  == available.end());
        }

        THEN("the saturated destination stays offered to entry 7, which is already pointed at it")
        {
            const auto available = f.controller.getAvailableModulationDestinationsForEntry(7);
            CHECK(std::find(available.begin(), available.end(),
                            model::EnumModulationDestinations::VCF_FRQ)
                  != available.end());
        }

        THEN("the saturated destination stays offered to one of the six entries that already targets it")
        {
            const auto available = f.controller.getAvailableModulationDestinationsForEntry(1);
            CHECK(std::find(available.begin(), available.end(),
                            model::EnumModulationDestinations::VCF_FRQ)
                  != available.end());
        }
    }

    GIVEN("no destination anywhere near the cap")
    {
        Fixture f;

        THEN("every entry's source is available and every destination is offered")
        {
            CHECK(f.controller.sourceAvailabilityForEntry(1));
            const auto available = f.controller.getAvailableModulationDestinationsForEntry(1);
            CHECK(std::find(available.begin(), available.end(),
                            model::EnumModulationDestinations::VCF_FRQ)
                  != available.end());
        }
    }
}

SCENARIO("A greeting product name/version too long for the display line is truncated at its stream suffix",
         "[RQ-CTL-061]")
{
    GIVEN("a controller whose product name/version does not fit the 40-character greeting line, "
          "but does once its \"-<stream>\" suffix is dropped")
    {
        MockMidiBackend backend;
        settings::InMemorySettingsService settingsService;
        // 13 chars before '-', 31 after: the whole string is 44 chars (over
        // the line's 40-char budget), the part before '-' alone is not.
        const std::string longNameWithSuffix = "Xplorer 1.2.3-" + std::string(30, 'X');
        XpanderController controller{backend, settingsService, nullptr, longNameWithSuffix};
        backend.addOutputDevice(SYNTH_OUT);
        REQUIRE(controller.setSynthOutputDevice(SYNTH_OUT));

        WHEN("the synth is greeted")
        {
            controller.sendGreetingsToSynth();

            THEN("line 1 is truncated at the suffix and padded to the line width, not overflowing into line 2")
            {
                const auto sent = backend.sentMessages(SYNTH_OUT);
                REQUIRE(sent.size() == 3); // display off, on, text
                const auto bytes = sent[2].toBytes();
                constexpr std::size_t TEXT_START = 5;
                constexpr std::size_t PADDING_LENGTH = 40;
                const std::string line1(bytes.begin() + TEXT_START,
                                        bytes.begin() + TEXT_START + PADDING_LENGTH);
                std::string expectedLine1 = "XPLORER 1.2.3";
                expectedLine1.resize(PADDING_LENGTH, ' ');
                CHECK(line1 == expectedLine1);

                const std::string line2(bytes.begin() + TEXT_START + PADDING_LENGTH,
                                        bytes.begin() + TEXT_START + 2 * PADDING_LENGTH);
                CHECK(line2.rfind("GITHUB.COM", 0) == 0); // untouched by the overflow
            }
        }
    }
}

SCENARIO("Restore all-data dump paces frames and reports progression", "[RQ-CTL-005]")
{
    GIVEN("a .syx file with two frames (the fixture)")
    {
        Fixture f;
        const auto dir = std::filesystem::temp_directory_path() / "xpl_ctl_restore";
        std::filesystem::create_directories(dir);
        const auto file = dir / "backup.syx";
        const auto bytes = readFixture();
        std::ofstream(file, std::ios::binary)
            .write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));

        WHEN("restoring it")
        {
            std::vector<std::pair<int, int>> progression;
            f.controller.restoreAllDataDumpToSynth(file.string(),
                                                   [&progression](int index, int count) // [RQ-QLT-015]
                                                   { progression.emplace_back(index, count); });

            THEN("both frames were sent and progression reported 0/2 then 1/2")
            {
                REQUIRE(progression.size() == 2);
                CHECK(progression[0] == std::pair<int, int>{0, 2});
                CHECK(progression[1] == std::pair<int, int>{1, 2});
                const auto sent = f.backend.sentMessages(SYNTH_OUT);
                CHECK(sent.size() >= 2);
                CHECK(sent[0].size() == 399);
                CHECK(sent[1].size() == 7);
            }
        }
    }
}

SCENARIO("A reception is refused without the ports of the synth, and can be given up", "[RQ-GUI-084]")
{
    const auto file = (std::filesystem::temp_directory_path() / "xpl_ctl_no_answer.syx").string();
    const auto folder = std::filesystem::temp_directory_path().string();
    for (const bool isOutputClosed : {true, false})
    {
        GIVEN(std::string("the ") + (isOutputClosed ? "output" : "input") + " of the synth closed")
        {
            Fixture f;
            f.controller.closeMidiDevices();
            REQUIRE((isOutputClosed ? f.controller.setSynthInputDevice(SYNTH_IN)
                                    : f.controller.setSynthOutputDevice(SYNTH_OUT)));
            WHEN("a backup, then the single patches, are asked")
            {
                CHECK_THROWS(f.controller.backupAllDataDumpToFile(file));
                CHECK_THROWS(f.controller.getSingleTonesFromSynth(folder));
                THEN("nothing is waited for") { CHECK_FALSE(f.controller.isReceivingAllDataDump()); }
            }
        }
    }
    GIVEN("a backup without answer")
    {
        Fixture f;
        f.controller.backupAllDataDumpToFile(file);
        REQUIRE(f.controller.isReceivingAllDataDump());
        CHECK_THROWS(f.controller.backupAllDataDumpToFile(file));
        WHEN("it is given up")
        {
            f.controller.cancelAllDataDump();
            THEN("a new one can be asked") { CHECK_NOTHROW(f.controller.backupAllDataDumpToFile(file)); }
        }
    }
}

SCENARIO("Get-all-patches writes one file per received dump", "[RQ-CTL-004]")
{
    GIVEN("a controller asked to fetch all single tones")
    {
        Fixture f;
        f.controller.start();
        const auto dir = std::filesystem::temp_directory_path() / "xpl_ctl_getall";
        std::filesystem::remove_all(dir);
        std::filesystem::create_directories(dir);
        int progressionEvents = 0;
        f.controller.setAllDataDumpProgressionHandler(
            [&progressionEvents](const controller::AllDataDumpProgressionEvent&) { ++progressionEvents; }); // [RQ-QLT-015]

        WHEN("the synth answers with 100 single patch dumps")
        {
            f.controller.getSingleTonesFromSynth(dir.string());
            const auto dump = MidiMessage::sysEx(fixturePatchDump());
            for (int i = 0; i < 100; ++i)
            {
                f.backend.injectIncoming(SYNTH_IN, dump);
            }

            THEN("100 uniquely-named .syx files exist and progression fired each time")
            {
                CHECK(progressionEvents == 100);
                const auto fileCount = std::distance(std::filesystem::directory_iterator(dir),
                                                     std::filesystem::directory_iterator{});
                CHECK(fileCount == 100);
            }
        }
    }
}
