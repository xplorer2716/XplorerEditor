#include <catch2/catch_test_macros.hpp>

#include "Processor.hpp"

#include "common/midi/MockMidiBackend.hpp"

// The plugin as its host uses it.
// [RQ-VST-001, RQ-VST-003, RQ-VST-012, RQ-VST-018, ADR-VST-001 (DEC-VST-003)]

using namespace xplorer;

namespace
{
    constexpr auto SYNTH_OUT = "Synth Out";

    struct Fixture
    {
        Fixture()
        {
            auto ports = std::make_unique<common::midi::MockMidiBackend>();
            backend = ports.get();
            backend->addOutputDevice(SYNTH_OUT);
            auto service = std::make_unique<settings::InMemorySettingsService>();
            auto chosen = service->allUsersSettings();
            chosen.midiConfig.synthOutputDeviceName = SYNTH_OUT;
            service->saveSettings(chosen);
            processor = std::make_unique<app::Processor>(std::make_unique<app::Session>(
                std::move(ports), std::move(service), nullptr, "TEST", app::Product::Plugin));
        }

        const juce::ScopedJuceInitialiser_GUI juceInit;
        common::midi::MockMidiBackend* backend = nullptr;
        std::unique_ptr<app::Processor> processor;
    };

    bool hasMenuBar(const juce::Component& component)
    {
        for (const auto* child : component.getChildren())
        {
            if (dynamic_cast<const juce::MenuBarComponent*>(child) != nullptr || hasMenuBar(*child))
            {
                return true;
            }
        }
        return false;
    }
}

SCENARIO("A host closes and reopens the window of the plugin", "[RQ-VST-003][RQ-VST-018]")
{
    GIVEN("a plugin with an open output and an edited sound")
    {
        constexpr int CUTOFF = 42;
        Fixture f;
        auto window = std::unique_ptr<juce::AudioProcessorEditor>(f.processor->createEditor());
        REQUIRE(window != nullptr);
        CHECK_FALSE(hasMenuBar(*window));
        f.processor->session().controller().setParameter("VCF_FREQ", CUTOFF);

        WHEN("the window is closed and reopened")
        {
            window.reset();
            const int openMeanwhile = f.backend->openOutputPortCount(SYNTH_OUT);
            window.reset(f.processor->createEditor());

            THEN("the port stayed open and the sound is kept")
            {
                CHECK(openMeanwhile == 1);
                CHECK(f.processor->session().controller().getParameter("VCF_FREQ")->value() == CUTOFF);
            }
        }
    }
}

SCENARIO("The plugin is a silent instrument", "[RQ-VST-001][RQ-VST-012]")
{
    GIVEN("a new plugin and a block that holds noise")
    {
        constexpr int BLOCK = 64;
        Fixture f;
        juce::AudioBuffer<float> audio(2, BLOCK);
        audio.clear();
        audio.setSample(0, 1, 1.0F);
        juce::MidiBuffer midi;

        WHEN("the host asks for sound")
        {
            f.processor->prepareToPlay(48000.0, BLOCK);
            f.processor->processBlock(audio, midi);

            THEN("it is silent, never ends, and has sent nothing")
            {
                CHECK(audio.getMagnitude(0, BLOCK) == 0.0F);
                CHECK(f.processor->getTailLengthSeconds() == std::numeric_limits<double>::infinity());
                CHECK(f.backend->sentMessages(SYNTH_OUT).empty());
            }
        }
    }
}
