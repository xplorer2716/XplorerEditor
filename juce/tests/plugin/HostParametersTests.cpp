#include <catch2/catch_test_macros.hpp>

#include "PluginFixture.hpp"

#include <algorithm>
#include <atomic>
#include <cstdlib>
#include <functional>
#include <new>
#include <set>
#include <thread>

// The exchange of values between the host and the model.
// [RQ-VST-004, RQ-VST-006, RQ-VST-007, RQ-VST-008, RQ-VST-023]

using namespace xplorer;
using testing::SYNTH_OUT;
using Fixture = testing::PluginFixture;

namespace
{
    // Allocations of the present thread. [RQ-VST-023]
    thread_local std::size_t allocationCount = 0;

    std::size_t indexOf(app::HostParameters& parameters, const std::string& identifier)
    {
        const auto& all = parameters.descriptions();
        const auto found = std::ranges::find(all, identifier, &app::HostParameterDescription::identifier);
        REQUIRE(found != all.end());
        return static_cast<std::size_t>(found - all.begin());
    }

    /// As a host does: setValue alone tells nobody else.
    void automate(app::HostParameters& parameters, const std::string& identifier, int value)
    {
        auto& hosted = parameters.hosted(indexOf(parameters, identifier));
        hosted.setValue(hosted.convertTo0to1(static_cast<float>(value)));
    }

    template <typename Condition>
    bool waitUntil(Condition condition)
    {
        constexpr int ATTEMPTS = 3000;
        for (int i = 0; i < ATTEMPTS && !condition(); ++i)
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        return condition();
    }

    struct Listener final : juce::AudioProcessorParameter::Listener
    {
        void parameterValueChanged(int, float) override { ++values; }
        void parameterGestureChanged(int, bool isStarting) override { ++(isStarting ? starts : ends); }
        int values = 0;
        int starts = 0;
        int ends = 0;
    };
}

void* operator new(std::size_t size)
{
    ++allocationCount;
    if (void* memory = std::malloc(size == 0 ? 1 : size))
    {
        return memory;
    }
    throw std::bad_alloc();
}
void operator delete(void* memory) noexcept { std::free(memory); }
void operator delete(void* memory, std::size_t) noexcept { std::free(memory); }

SCENARIO("The host automates an instance that is not displayed", "[RQ-VST-004][RQ-VST-006]")
{
    GIVEN("a plugin window that shows ENV 1")
    {
        constexpr int ATTACK = 40;
        constexpr std::uint8_t PARAMETER_EDIT = 0x0A;
        constexpr std::uint8_t PAGE_SELECT = 0x0B;
        Fixture f;
        auto& parameters = f.processor->hostParameters();
        auto& controller = f.processor->session().controller();

        WHEN("the host changes ENV 3 attack")
        {
            automate(parameters, "ENV_3_ATTACK", ATTACK);

            THEN("the model has it, and the synth gets it on the page of ENV 3")
            {
                CHECK(waitUntil([&] { return f.backend->sentMessages(SYNTH_OUT).size() >= 2; }));
                CHECK(controller.getParameter("ENV_3_ATTACK")->value() == ATTACK);
                CHECK(controller.getParameter("ENV_1_ATTACK")->value() == 0);
                const auto sent = f.backend->sentMessages(SYNTH_OUT);
                CHECK(sent[0][3] == PAGE_SELECT);
                CHECK(sent[0][4] == static_cast<std::uint8_t>(model::EnumPages::ENV_3));
                CHECK(sent[1][3] == PARAMETER_EDIT);
                CHECK(sent[1][9] == ATTACK);
            }
        }
    }
}

SCENARIO("A movement of the user is one gesture for the host, without echo", "[RQ-VST-007]")
{
    GIVEN("a host that listens to the cutoff")
    {
        Fixture f;
        auto& parameters = f.processor->hostParameters();
        auto& controller = f.processor->session().controller();
        auto& cutoff = parameters.hosted(indexOf(parameters, "VCF_FREQ"));
        Listener host;
        cutoff.addListener(&host);
        parameters.reportModelChanges();

        WHEN("the user turns the knob, and the host brings an older value back")
        {
            for (const int value : {10, 11, 12})
            {
                controller.setParameter("VCF_FREQ", value);
                parameters.reportModelChanges();
            }
            automate(parameters, "VCF_FREQ", 11);
            std::this_thread::sleep_for(std::chrono::milliseconds(600));
            parameters.reportModelChanges();

            THEN("the host got three values in one gesture, and the model keeps the last")
            {
                CHECK(host.values >= 3);
                CHECK(host.starts == 1);
                CHECK(host.ends == 1);
                CHECK(controller.getParameter("VCF_FREQ")->value() == 12);
            }
        }
        cutoff.removeListener(&host);
    }
}

SCENARIO("The filter mode is automated by its list", "[RQ-VST-004][RQ-VST-007]")
{
    GIVEN("a plugin window, and a host that listens to the filter mode")
    {
        constexpr auto MODE = "VCF_MODE";
        constexpr int MODE_COUNT = 15;
        constexpr int CHOSEN = 7;
        Fixture f;
        auto& parameters = f.processor->hostParameters();
        auto& controller = f.processor->session().controller();
        const std::unique_ptr<juce::AudioProcessorEditor> window(f.processor->createEditor());
        juce::ComboBox* combo = nullptr;
        const std::function<void(juce::Component&)> search = [&](juce::Component& component)
        {
            for (auto* child : component.getChildren())
            {
                if (auto* found = dynamic_cast<juce::ComboBox*>(child); found != nullptr && found->getNumItems() == MODE_COUNT)
                {
                    combo = found;
                }
                search(*child);
            }
        };
        search(*window);
        REQUIRE(combo != nullptr);
        auto& mode = parameters.hosted(indexOf(parameters, MODE));
        Listener host;
        mode.addListener(&host);
        parameters.reportModelChanges();

        THEN("the host sees an automatable list of the same texts")
        {
            CHECK(mode.isAutomatable());
            CHECK(mode.isDiscrete());
            REQUIRE(mode.getAllValueStrings().size() == MODE_COUNT);
            for (int i = 0; i < MODE_COUNT; ++i)
            {
                CHECK(mode.getAllValueStrings()[i] == combo->getItemText(i));
            }
        }
        WHEN("the user chooses another mode")
        {
            combo->setSelectedItemIndex(CHOSEN, juce::sendNotificationSync);
            parameters.reportModelChanges();
            THEN("the host is given it, in a gesture")
            {
                CHECK(controller.getParameter(MODE)->value() == CHOSEN);
                CHECK(host.starts == 1);
                CHECK(host.values == 1);
                CHECK(juce::roundToInt(mode.convertFrom0to1(mode.getValue())) == CHOSEN);
            }
        }
        WHEN("the host changes the mode")
        {
            automate(parameters, MODE, CHOSEN);
            THEN("the model follows")
            {
                CHECK(waitUntil([&] { return controller.getParameter(MODE)->value() == CHOSEN; }));
            }
        }
        mode.removeListener(&host);
    }
}

SCENARIO("The amount of a matrix line is automated only with a source", "[RQ-VST-008]")
{
    GIVEN("a source on line 1 only")
    {
        Fixture f;
        auto& parameters = f.processor->hostParameters();
        auto& controller = f.processor->session().controller();
        controller.changeModulationSource(3, 0, 0, 0, 1);

        WHEN("the host changes the amounts of lines 1 and 5")
        {
            automate(parameters, "MOD_AMNT_SRC_1", -20);
            automate(parameters, "MOD_AMNT_SRC_5", 30);

            THEN("only line 1 follows")
            {
                CHECK(waitUntil([&] { return controller.getModulationEntryByNumber(1).amount() == -20; }));
                CHECK(controller.getModulationEntryByNumber(5).amount() == 0);
            }
        }
    }
}

SCENARIO("The thread of the host allocates nothing", "[RQ-VST-023]")
{
    GIVEN("a plugin")
    {
        constexpr int BLOCK = 64;
        Fixture f;
        auto& parameters = f.processor->hostParameters();
        juce::AudioBuffer<float> audio(2, BLOCK);
        juce::MidiBuffer midi;

        WHEN("the host changes every parameter in one block")
        {
            const auto before = allocationCount;
            for (std::size_t index = 0; index < parameters.descriptions().size(); ++index)
            {
                parameters.hosted(index).setValue(1.0F);
            }
            f.processor->processBlock(audio, midi);
            const auto allocated = allocationCount - before;

            THEN("no memory was asked for") { CHECK(allocated == 0); }
        }
    }
}

SCENARIO("The numbers that VST3 derives from the identifiers differ", "[RQ-VST-005]")
{
    GIVEN("the list for the host")
    {
        std::set<int> numbers;
        const auto list = app::hostParameterList();
        for (const auto& each : list)
        {
            numbers.insert(juce::String(each.identifier).hashCode() & 0x7fffffff);
        }
        THEN("no two are equal") { CHECK(numbers.size() == list.size()); }
    }
}

SCENARIO("The host has the last word after a movement of the user", "[RQ-VST-034]")
{
    GIVEN("a knob turned to 40, which the host did not send back")
    {
        Fixture f;
        auto& parameters = f.processor->hostParameters();
        auto& controller = f.processor->session().controller();
        parameters.reportModelChanges();
        controller.setParameter("VCF_FREQ", 40);
        parameters.reportModelChanges();

        WHEN("the host gives 60, then 40")
        {
            automate(parameters, "VCF_FREQ", 60);
            CHECK(waitUntil([&] { return controller.getParameter("VCF_FREQ")->value() == 60; }));
            automate(parameters, "VCF_FREQ", 40);
            THEN("both are applied")
            {
                CHECK(waitUntil([&] { return controller.getParameter("VCF_FREQ")->value() == 40; }));
            }
        }
        WHEN("more than a second has passed")
        {
            CHECK(parameters.keptValues(indexOf(parameters, "VCF_FREQ")) == 1);
            std::this_thread::sleep_for(std::chrono::milliseconds(1100));
            parameters.reportModelChanges();
            THEN("nothing is kept") { CHECK(parameters.keptValues(indexOf(parameters, "VCF_FREQ")) == 0); }
        }
    }
}
