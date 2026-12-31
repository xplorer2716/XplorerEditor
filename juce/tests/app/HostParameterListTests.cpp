#include <catch2/catch_test_macros.hpp>

#include "xplorer/app/HostParameterList.hpp"

#include <algorithm>
#include <fstream>
#include <set>
#include <string>

// [RQ-VST-004, RQ-VST-005, ADR-VST-001 (DEC-VST-004)]

using namespace xplorer;

SCENARIO("The host gets each parameter of the model, page instances apart", "[RQ-VST-004]")
{
    GIVEN("the list for the host")
    {
        constexpr std::size_t EXPECTED_COUNT = 207;
        const auto list = app::hostParameterList();

        THEN("it holds 207 parameters with their own names")
        {
            std::set<std::string> names;
            for (const auto& each : list)
            {
                names.insert(each.name);
                CHECK(each.minimum <= each.initial);
                CHECK(each.initial <= each.maximum);
                CHECK((each.labels.empty()
                       || each.labels.size() == static_cast<std::size_t>(each.maximum - each.minimum + 1)));
            }
            CHECK(list.size() == EXPECTED_COUNT);
            CHECK(names.size() == EXPECTED_COUNT);
            for (const auto* name : {"ENV1 ATTACK", "ENV5 ATTACK", "LFO3 SPEED", "MOD ENTRY 20 AMOUNT"})
            {
                CHECK(names.contains(name));
            }
        }
    }
}

SCENARIO("No identifier recorded in a project ever changes", "[RQ-VST-005]")
{
    GIVEN("the recorded identifiers, in order")
    {
        std::ifstream recorded(std::string(XPL_FIXTURES_DIR) + "/host_parameters.txt");
        REQUIRE(recorded.good());
        const auto list = app::hostParameterList();

        THEN("each one keeps its place, its identifier and its range")
        {
            std::size_t index = 0;
            for (std::string line; std::getline(recorded, line); ++index)
            {
                std::erase(line, '\r');
                REQUIRE(index < list.size());
                const auto& each = list[index];
                CHECK(line == each.identifier + ";" + std::to_string(each.minimum) + ";" + std::to_string(each.maximum));
            }
            CHECK(index == list.size());
        }
    }
}
