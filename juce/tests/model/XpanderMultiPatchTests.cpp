#include <catch2/catch_test_macros.hpp>

#include "common/midi/SysexStreamIterator.hpp"
#include "midiapp/model/ToneIO.hpp"
#include "xplorer/model/XpanderMultiPatch.hpp"

#include <algorithm>
#include <fstream>
#include <set>
#include <string>
#include <tuple>
#include <vector>

using namespace xplorer::model;
using Bytes = std::vector<std::uint8_t>;

namespace
{
    constexpr std::size_t PROGRAM_INDEX = 5;
    constexpr std::size_t DATA_INDEX = 6;
    constexpr std::size_t FIRST_VOICE_PATCH = 44;

    /// Dumps of a real Xpander: FACT-BKP-001 (multi patches only), FACT-MSR-047, FACT-MSR-054.
    std::vector<Bytes> loadDumps(const std::string& fileName)
    {
        std::ifstream stream(std::string(XPL_FIXTURES_DIR) + "/" + fileName, std::ios::binary);
        REQUIRE(stream.good());
        const Bytes content((std::istreambuf_iterator<char>(stream)), {});
        auto dumps = common::midi::SysexStreamIterator::allMessages(content);
        REQUIRE(!dumps.empty());
        return dumps;
    }

    Bytes witness() { return loadDumps("multi_patch_witness_1.syx").front(); }

    /// The dump with one of its 58 values replaced.
    Bytes withValue(Bytes dump, std::size_t place, std::uint8_t value)
    {
        dump[DATA_INDEX + 2 * place] = value & 0x7F;
        dump[DATA_INDEX + 2 * place + 1] = value >> 7;
        return dump;
    }
}

SCENARIO("Every real multi patch is written as it was read", "[RQ-MLT-014][DEC-MLT-003]")
{
    GIVEN("the 100 multi patches of the owner, most of them never programmed, and the two witness patches")
    {
        auto dumps = loadDumps("multi_patches_backup.syx");
        REQUIRE(dumps.size() == 100);
        dumps.push_back(witness());
        dumps.push_back(loadDumps("multi_patch_witness_2.syx").front());

        WHEN("each is read then written under the same number")
        {
            XpanderMultiPatch patch;
            std::size_t different = 0;
            for (const auto& dump : dumps)
            {
                patch.fromByteArray(dump);
                different += patch.toByteArray(dump[PROGRAM_INDEX]) == dump ? 0U : 1U;
            }

            THEN("no byte differs")
            {
                CHECK(different == 0);
            }
        }
    }
}

SCENARIO("The settings of the first witness patch are those set on the panel",
         "[RQ-MLT-004][RQ-MLT-006][RQ-MLT-008][RQ-MLT-009][RQ-MLT-014][DEC-MLT-002]")
{
    GIVEN("the patch set by hand on the Xpander (FACT-MSR-040)")
    {
        XpanderMultiPatch patch;
        patch.fromByteArray(witness());

        THEN("the voices hold the values noted")
        {
            const std::vector<int> transposes{1, 2, 3, -1, -2, -3};
            const std::vector<int> sources{0, 2, 3, 8, 9, 24};
            for (int voice = 1; voice <= XpanderMultiPatch::VOICE_COUNT; ++voice)
            {
                const auto index = static_cast<std::size_t>(voice - 1);
                CHECK(patch.value(voiceSetting(voice, "TRANSPOSE")) == transposes[index]);
                CHECK(patch.value(voiceSetting(voice, "VOLUME")) == 10 + voice);
                CHECK(patch.value(voiceSetting(voice, "PAN")) == voice - 1);
                CHECK(patch.value(voiceSetting(voice, "SOURCE")) == sources[index]);
            }
            CHECK(patch.value(voiceSetting(2, "PATCH")) == 22);
            CHECK(patch.value(voiceSetting(6, "PATCH")) == 26);
        }

        THEN("the vibrato holds the values noted")
        {
            CHECK(patch.value("MULTI_VIB_SPEED") == 41);
            CHECK(patch.value("MULTI_VIB_LAG") == 1);
            CHECK(patch.value("MULTI_VIB_WAVE") == 3);
            CHECK(patch.value("MULTI_VIB_AMP") == 42);
            CHECK(patch.value("MULTI_VIB_SPEED_SOURCE") == 1);
            CHECK(patch.value("MULTI_VIB_AMP_SOURCE") == 2);
            CHECK(patch.value("MULTI_VIB_SPEED_AMOUNT") == 20);
            CHECK(patch.value("MULTI_VIB_AMP_AMOUNT") == 30);
        }

        THEN("the zones and the name hold the values noted")
        {
            CHECK(patch.value(zoneSetting(2, "INPUT")) == 4);
            CHECK(patch.value(zoneSetting(3, "INPUT")) == 16);
            CHECK(patch.value(zoneSetting(1, "LOW")) == 30);
            CHECK(patch.value(zoneSetting(1, "HIGH")) == 40);
            CHECK(patch.value(zoneSetting(3, "LOW")) == 70);
            CHECK(patch.value(zoneSetting(3, "HIGH")) == 80);
            CHECK(patch.name() == "ABCDEFGH");
        }

        THEN("nothing waits to be sent")
        {
            CHECK(std::ranges::none_of(patch.parameterMap(),
                                       [](const auto& entry) { return entry.parameter->changed(); }));
        }
    }
}

SCENARIO("The zone modes come from the second witness patch", "[RQ-MLT-006][RQ-MLT-014]")
{
    GIVEN("the patch set by hand with REASSIGN, RESET and UNI-LAST (FACT-MSR-053)")
    {
        XpanderMultiPatch patch;
        patch.fromByteArray(loadDumps("multi_patch_witness_2.syx").front());

        THEN("they read 1, 2 and 5, and the pans RIGHT and DIR read 6 and 7")
        {
            CHECK(patch.value(zoneSetting(1, "MODE")) == 1);
            CHECK(patch.value(zoneSetting(2, "MODE")) == 2);
            CHECK(patch.value(zoneSetting(3, "MODE")) == 5);
            CHECK(patch.value(voiceSetting(1, "PAN")) == 6);
            CHECK(patch.value(voiceSetting(2, "PAN")) == 7);
        }
    }
}

SCENARIO("The table of settings covers the dump once", "[RQ-MLT-014][DEC-MLT-002]")
{
    GIVEN("the table")
    {
        const auto& settings = XpanderMultiPatch::settings();

        THEN("each value before the name has one setting, with its own control")
        {
            std::set<int> places;
            std::set<std::tuple<int, int, int>> controls;
            std::size_t sentOnPages = 0;
            for (const auto& setting : settings)
            {
                places.insert(setting.place);
                CHECK(setting.minValue < setting.maxValue);
                if (setting.page != EnumPages::UNKNOWN)
                {
                    ++sentOnPages;
                    controls.emplace(static_cast<int>(setting.page), setting.subPage, setting.buttonId);
                }
            }
            CHECK(settings.size() == 50);
            CHECK(places.size() == 50);
            CHECK(*places.rbegin() == 49);
            CHECK(sentOnPages == 44); // the 6 single patches have no page
            CHECK(controls.size() == 44);
        }
    }
}

SCENARIO("A changed setting carries the message measured on the Xpander", "[RQ-MLT-010][DEC-MLT-002]")
{
    GIVEN("the first witness patch")
    {
        XpanderMultiPatch patch;
        patch.fromByteArray(witness());

        WHEN("transpose 2 becomes -12, zone limit 1 high becomes 127 and the lag is switched off")
        {
            patch.setValue(voiceSetting(2, "TRANSPOSE"), -12);
            patch.setValue(zoneSetting(1, "HIGH"), 127);
            patch.setValue("MULTI_VIB_LAG", 0);

            THEN("each message holds its control and its value (FACT-MSR-042, FACT-MSR-065)")
            {
                const auto& map = patch.parameterMap();
                CHECK(map.at(voiceSetting(2, "TRANSPOSE")).message().toBytes()
                      == Bytes{0xF0, 0x10, 0x02, 0x0A, 0x00, 0x09, 0x00, 0x00, 0x00, 0x74, 0x01, 0xF7});
                CHECK(map.at(zoneSetting(1, "HIGH")).message().toBytes()
                      == Bytes{0xF0, 0x10, 0x02, 0x0A, 0x00, 0x09, 0x00, 0x00, 0x00, 0x7F, 0x00, 0xF7});
                CHECK(map.at("MULTI_VIB_LAG").message().toBytes()
                      == Bytes{0xF0, 0x10, 0x02, 0x0A, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xF7});
                CHECK(map.at(voiceSetting(2, "TRANSPOSE")).changed());
            }

            THEN("only these three values change in the dump")
            {
                auto expected = withValue(witness(), 1, 244);
                expected = withValue(expected, 36, 127);
                expected = withValue(expected, 19, 0);
                CHECK(patch.toByteArray(1) == expected);
            }
        }
    }
}

SCENARIO("The single patch of a voice carries the button of this voice", "[RQ-MLT-010][RQ-MLT-012]")
{
    GIVEN("a new patch")
    {
        XpanderMultiPatch patch;

        WHEN("voices 1 and 6 receive another single patch")
        {
            patch.setValue(voiceSetting(1, "PATCH"), 42);
            patch.setValue(voiceSetting(6, "PATCH"), 43);

            THEN("the message is the button, whatever the value, in a copy too (FACT-MID-078)")
            {
                const auto& first = patch.parameterMap().at(voiceSetting(1, "PATCH"));
                CHECK(first.message().toBytes() == Bytes{0xF0, 0x10, 0x02, 0x0D, 0x04, 0x00, 0xF7});
                CHECK(first.clone()->value() == 42);
                CHECK(first.changed());
                CHECK(patch.parameterMap().at(voiceSetting(6, "PATCH")).message().toBytes()
                      == Bytes{0xF0, 0x10, 0x02, 0x0D, 0x00, 0x01, 0xF7});
            }
        }
    }
}

SCENARIO("A value out of its range is told and kept until it is changed", "[RQ-MLT-014][DEC-MLT-003]")
{
    GIVEN("a patch whose voice 1 asks for single patch 127")
    {
        const auto dump = withValue(witness(), FIRST_VOICE_PATCH, 127);
        const auto name = voiceSetting(1, "PATCH");
        XpanderMultiPatch patch;
        patch.fromByteArray(dump);

        THEN("this setting only is invalid, and the dump is unchanged")
        {
            CHECK_FALSE(patch.isValid(name));
            CHECK(patch.isValid(voiceSetting(2, "PATCH")));
            CHECK(patch.toByteArray(1) == dump);
        }

        WHEN("another setting is changed")
        {
            patch.setValue(voiceSetting(1, "VOLUME"), 20);

            THEN("the value out of range is still written")
            {
                CHECK(patch.toByteArray(1) == withValue(dump, 6, 20));
            }
        }

        WHEN("it is set to the limit that was shown in its place")
        {
            REQUIRE(patch.value(name) == 99);
            patch.setValue(name, 99);

            THEN("it is valid, written, and waits to be sent")
            {
                CHECK(patch.isValid(name));
                CHECK(patch.toByteArray(1) == withValue(dump, FIRST_VOICE_PATCH, 99));
                CHECK(patch.parameterMap().at(name).changed());
            }
        }

        WHEN("the panel changes it")
        {
            patch.setValueUnchanged(name, 12);

            THEN("it is valid and written, and nothing waits to be sent")
            {
                CHECK(patch.isValid(name));
                CHECK(patch.toByteArray(1) == withValue(dump, FIRST_VOICE_PATCH, 12));
                CHECK_FALSE(patch.parameterMap().at(name).changed());
            }
        }
    }
}

SCENARIO("A transpose goes from three octaves down to two octaves up", "[RQ-MLT-004]")
{
    GIVEN("a new patch")
    {
        XpanderMultiPatch patch;
        const auto name = voiceSetting(1, "TRANSPOSE");

        WHEN("it is set below the lowest value, then above the highest")
        {
            patch.setValue(name, -40);
            const int lowest = patch.value(name);
            const auto dump = patch.toByteArray(0);
            patch.setValue(name, 30);

            THEN("it stops at -36, written as a signed number, and at +24 (FACT-MSR-076)")
            {
                CHECK(lowest == -36);
                CHECK(dump == withValue(XpanderMultiPatch().toByteArray(0), 0, 220));
                CHECK(patch.value(name) == 24);
            }
        }
    }
}

SCENARIO("A limit of a zone pushes the other one", "[RQ-MLT-006]")
{
    GIVEN("zone 2 of the first witness patch, from 50 to 60")
    {
        XpanderMultiPatch patch;
        patch.fromByteArray(witness());
        const auto low = zoneSetting(2, "LOW");
        const auto high = zoneSetting(2, "HIGH");

        WHEN("the low limit goes above the high one")
        {
            patch.setValue(low, 72);

            THEN("both are equal, and both wait to be sent (FACT-MSR-077)")
            {
                CHECK(patch.value(low) == 72);
                CHECK(patch.value(high) == 72);
                CHECK(patch.parameterMap().at(high).changed());
                CHECK(patch.toByteArray(1) == withValue(withValue(witness(), 37, 72), 38, 72));
            }
        }

        WHEN("the high limit goes below the low one on the panel")
        {
            patch.setValueUnchanged(high, 40);

            THEN("both are equal, and nothing waits to be sent")
            {
                CHECK(patch.value(low) == 40);
                CHECK(patch.value(high) == 40);
                CHECK_FALSE(patch.parameterMap().at(low).changed());
            }
        }

        WHEN("the low limit moves without reaching the high one")
        {
            patch.setValue(low, 59);

            THEN("the high limit and the other zones do not move")
            {
                CHECK(patch.toByteArray(1) == withValue(witness(), 37, 59));
            }
        }
    }

    GIVEN("a patch read with its low limit above the high one")
    {
        const auto dump = withValue(witness(), 37, 100);
        XpanderMultiPatch patch;
        patch.fromByteArray(dump);

        THEN("it is kept as it is")
        {
            CHECK(patch.toByteArray(1) == dump);
        }
    }
}

SCENARIO("A dump that is not a multi patch of the Xpander is refused", "[RQ-MLT-014]")
{
    GIVEN("a patch already read")
    {
        XpanderMultiPatch patch;
        patch.fromByteArray(witness());

        WHEN("dumps of another size, device, type or program, or cut, come")
        {
            std::vector<Bytes> refused(6, witness());
            refused[0].insert(refused[0].end() - 1, {0x00, 0x00});
            refused[1].erase(refused[1].end() - 3, refused[1].end() - 1);
            refused[2][2] = 0x04; // Matrix-12, FACT-MID-059
            refused[3][4] = 0x00; // single patch
            refused[4][PROGRAM_INDEX] = 100;
            refused[5].back() = 0x00;

            THEN("each is refused and the patch does not change")
            {
                for (const auto& dump : refused)
                {
                    CHECK_THROWS_AS(patch.fromByteArray(dump), midiapp::model::ToneException);
                }
                CHECK(patch.toByteArray(1) == witness());
            }
        }
    }
}

SCENARIO("A name is written in capitals on 8 characters", "[RQ-MLT-009]")
{
    GIVEN("the first witness patch")
    {
        XpanderMultiPatch patch;
        patch.fromByteArray(witness());

        WHEN("it is named split")
        {
            patch.setName("split");

            THEN("the dump holds SPLIT and 3 spaces")
            {
                CHECK(patch.name() == "SPLIT   ");
                const auto dump = patch.toByteArray(1);
                XpanderMultiPatch again;
                again.fromByteArray(dump);
                CHECK(again.name() == "SPLIT   ");
            }
        }

        WHEN("the name is too long or holds a character that the Xpander does not have")
        {
            patch.setName("A~bcdefghij");

            THEN("it is cut, and the character becomes a space")
            {
                CHECK(patch.name() == "A BCDEFG");
            }
        }
    }
}

SCENARIO("An unknown setting is an error", "[RQ-MLT-014]")
{
    GIVEN("a new patch")
    {
        XpanderMultiPatch patch;

        THEN("an unknown name throws, in reading and in writing")
        {
            CHECK_THROWS_AS(patch.value("MULTI_V7_PAN"), std::out_of_range);
            CHECK_THROWS_AS(patch.setValue("MULTI_V7_PAN", 1), std::out_of_range);
        }

        THEN("its settings are all valid and nothing waits to be sent")
        {
            for (const auto& setting : XpanderMultiPatch::settings())
            {
                CHECK(patch.isValid(setting.name));
                CHECK_FALSE(patch.parameterMap().at(setting.name).changed());
            }
        }
    }
}