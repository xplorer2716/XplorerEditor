#include <catch2/catch_test_macros.hpp>

#include "PluginFixture.hpp"

#include <chrono>
#include <thread>

// The plugin as its host uses it.
// [RQ-VST-001, RQ-VST-003, RQ-VST-012, RQ-VST-018, ADR-VST-001 (DEC-VST-003)]

using namespace xplorer;
using testing::SYNTH_OUT;
using Fixture = testing::PluginFixture;

namespace
{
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

SCENARIO("The host plays the synth on the channel of the settings", "[RQ-VST-016][RQ-VST-017]")
{
    GIVEN("channel 3 in the settings")
    {
        constexpr int SETTINGS_CHANNEL = 3;
        Fixture f;
        auto& session = f.processor->session();
        auto chosen = session.settingsService().allUsersSettings();
        chosen.midiConfig.midiChannel = SETTINGS_CHANNEL;
        session.settingsService().saveSettings(chosen);
        session.applySettings();
        f.backend->clearSentMessages();
        juce::AudioBuffer<float> audio(2, 64);

        WHEN("the host plays a note on channel 1, asks for a program, then the output changes")
        {
            juce::MidiBuffer midi;
            midi.addEvent(juce::MidiMessage::noteOn(1, 60, juce::uint8{100}), 0);
            midi.addEvent(juce::MidiMessage::programChange(1, 5), 1);
            f.processor->processBlock(audio, midi);
            session.applySettings();

            THEN("the note is played on channel 3, then ended, and no program changes")
            {
                const auto sent = f.backend->sentMessages(SYNTH_OUT);
                REQUIRE(sent.size() == 2);
                CHECK(sent[0][0] == 0x92);
                CHECK(sent[0][1] == 60);
                CHECK(sent[1][0] == 0x82);
                CHECK(midi.isEmpty());
            }
        }
    }
}

SCENARIO("A bypass ends the notes", "[RQ-VST-031]")
{
    GIVEN("a note and the pedal held by the host")
    {
        constexpr int BLOCK = 64;
        constexpr int NOTE = 60;
        Fixture f;
        juce::AudioBuffer<float> audio(2, BLOCK);
        juce::MidiBuffer midi;
        midi.addEvent(juce::MidiMessage::noteOn(1, NOTE, juce::uint8{100}), 0);
        midi.addEvent(juce::MidiMessage::controllerEvent(1, 64, 127), 1);
        f.processor->processBlock(audio, midi);

        WHEN("the host bypasses the plugin, plays another note, then ends the first")
        {
            for (const auto& played : {juce::MidiMessage::noteOn(1, NOTE + 1, juce::uint8{100}),
                                       juce::MidiMessage::noteOff(1, NOTE)})
            {
                midi.addEvent(played, 0);
                audio.setSample(0, 1, 1.0F);
                f.processor->processBlockBypassed(audio, midi);
                std::this_thread::sleep_for(std::chrono::milliseconds(100));
            }

            THEN("the first note and the pedal ended once, and the other note was not played")
            {
                const auto sent = f.backend->sentMessages(SYNTH_OUT);
                REQUIRE(sent.size() == 4);
                CHECK(sent[2][0] == 0x80);
                CHECK(sent[2][1] == NOTE);
                CHECK(sent[3][0] == 0xB0);
                CHECK(sent[3][1] == 64);
                CHECK(sent[3][2] == 0);
                CHECK(audio.getMagnitude(0, BLOCK) == 0.0F);
                CHECK(midi.isEmpty());
            }
        }
    }
}
