#include <catch2/catch_test_macros.hpp>

#include "PluginFixture.hpp"

#include "common/midi/ReservedMidiBackend.hpp"

#include <thread>

// The state a host saves with its project.
// [RQ-VST-009, RQ-VST-010, RQ-VST-013, RQ-VST-014, RQ-VST-015]

using namespace xplorer;
using testing::SYNTH_OUT;
using Fixture = testing::PluginFixture;

namespace
{
    constexpr int CUTOFF = 42;
    constexpr int PROGRAM = 17;
    constexpr auto OTHER_OUT = "Other Out";

    struct NoticeReader final : app::SessionListener
    {
        void onParameterChanged(const std::string&, int) override {}
        void onFullToneChanged() override {}
        void onPageChanged(const controller::PageChangeEvent&) override {}
        void onModulationEntryChanged(const controller::ModulationEntryChangeEvent&) override {}
        void onAllDataDumpProgression(const controller::AllDataDumpProgressionEvent&) override {}
        void onMidiActivity(controller::EnumMidiDevice) override {}
        void onBusyChanged(bool) override {}
        void onNotice(const std::string& text) override { notice = text; }
        void onSendingProgress(int, int) override {}
        void onProjectSoundDiffers(int) override {}
        std::string notice;
    };

    juce::MemoryBlock stateOf(app::Processor& processor)
    {
        juce::MemoryBlock state;
        processor.getStateInformation(state);
        return state;
    }

    void give(app::Processor& processor, const juce::MemoryBlock& state)
    {
        processor.setStateInformation(state.getData(), static_cast<int>(state.getSize()));
    }

    void chooseOutput(app::Session& session, const std::string& name)
    {
        auto chosen = session.settingsService().allUsersSettings();
        chosen.midiConfig.synthOutputDeviceName = name;
        session.settingsService().saveSettings(chosen);
        session.applySettings();
    }
}

SCENARIO("A project gives back the sound and the MIDI settings", "[RQ-VST-009][RQ-VST-010]")
{
    GIVEN("an edited plugin and its saved state")
    {
        Fixture saved;
        auto& source = saved.processor->session().controller();
        source.setParameter("VCF_FREQ", CUTOFF);
        source.changeModulationSource(3, -20, 1, 6, 2);
        const auto wanted = source.patchBytes();
        source.restorePatch(wanted, PROGRAM);
        auto chosen = saved.processor->session().settingsService().allUsersSettings();
        chosen.midiConfig.midiChannel = 5;
        chosen.midiConfig.synthTypeIsMatrix12 = true;
        chosen.midiConfig.sysexTransmitDelay = 100;
        saved.processor->session().settingsService().saveSettings(chosen);
        saved.processor->setWindowWidth(900);
        const auto state = stateOf(*saved.processor);

        WHEN("another plugin gets it")
        {
            Fixture other;
            give(*other.processor, state);

            THEN("it has the same patch, program, settings and host values, and sends nothing")
            {
                auto& session = other.processor->session();
                const auto& midi = session.settingsService().allUsersSettings().midiConfig;
                CHECK(session.controller().patchBytes() == source.patchBytes());
                CHECK(session.controller().currentProgramNumber() == PROGRAM);
                CHECK(session.controller().getModulationEntryByNumber(2).amount()
                      == source.getModulationEntryByNumber(2).amount());
                CHECK(midi.midiChannel == 5);
                CHECK(midi.synthTypeIsMatrix12);
                CHECK(midi.sysexTransmitDelay == 100);
                CHECK(midi.synthOutputDeviceName == SYNTH_OUT);
                CHECK(session.controller().hasSynthOutput());
                CHECK(session.controller().isRunning());
                CHECK(other.processor->windowWidth() == 900);
                for (auto* parameter : other.processor->getParameters())
                {
                    if (parameter->getName(100) == "VCF FREQ")
                    {
                        CHECK(parameter->getText(parameter->getValue(), 10).getIntValue() == CUTOFF);
                    }
                }
                std::this_thread::sleep_for(std::chrono::milliseconds(250));
                CHECK(other.backend->sentMessages(SYNTH_OUT).empty());
            }
        }
    }
}

SCENARIO("A state that cannot be read changes nothing", "[RQ-VST-014]")
{
    GIVEN("an edited plugin and faulty states")
    {
        Fixture f;
        f.processor->session().controller().setParameter("VCF_FREQ", CUTOFF);
        NoticeReader reader;
        f.processor->session().setListener(&reader);
        const auto good = stateOf(*f.processor).toString();
        const auto before = f.processor->session().controller().patchBytes();

        for (const auto& bad : {good.dropLastCharacters(200), good.replace("\"format\": 1", "\"format\": 2"),
                                good.replace("\"patch\": \"f0", "\"patch\": \"00"), juce::String("noise"), juce::String()})
        {
            WHEN("the host gives the faulty state of " + std::to_string(bad.length()) + " characters")
            {
                REQUIRE(bad != good);
                give(*f.processor, juce::MemoryBlock(bad.toRawUTF8(), bad.getNumBytesAsUTF8()));
                THEN("the sound stays and the reason is told")
                {
                    CHECK(f.processor->session().controller().patchBytes() == before);
                    CHECK(reader.notice.starts_with("The sound of the project was not restored"));
                }
            }
        }
        f.processor->session().setListener(nullptr);
    }
}

SCENARIO("A project whose output is missing keeps its sound", "[RQ-VST-013]")
{
    GIVEN("a state that names an absent output")
    {
        Fixture saved;
        saved.processor->session().controller().setParameter("VCF_FREQ", CUTOFF);
        chooseOutput(saved.processor->session(), OTHER_OUT);
        const auto state = stateOf(*saved.processor);

        WHEN("it is given to a plugin, whose window opens later")
        {
            Fixture f;
            give(*f.processor, state);
            NoticeReader reader;
            f.processor->session().setListener(&reader);

            THEN("the sound is there, the port is named, the former one is closed, and the next save is the same")
            {
                CHECK(f.processor->session().controller().getParameter("VCF_FREQ")->value() == CUTOFF);
                CHECK(reader.notice.find(OTHER_OUT) != std::string::npos);
                CHECK(f.backend->openOutputPortCount(SYNTH_OUT) == 0);
                CHECK(stateOf(*f.processor) == state);
            }
            f.processor->session().setListener(nullptr);
        }
    }
}

SCENARIO("One output serves one plugin of the process", "[RQ-VST-015]")
{
    GIVEN("two sessions over the same system")
    {
        const juce::ScopedJuceInitialiser_GUI juceInit;
        const auto makeSession = []
        {
            auto ports = std::make_unique<common::midi::MockMidiBackend>();
            ports->addOutputDevice(SYNTH_OUT);
            return std::make_unique<app::Session>(
                std::make_unique<common::midi::ReservedMidiBackend>(std::move(ports)),
                std::make_unique<settings::InMemorySettingsService>(), nullptr, "TEST", app::Product::Plugin);
        };
        auto first = makeSession();
        auto second = makeSession();
        NoticeReader reader;
        second->setListener(&reader);

        WHEN("both choose the output")
        {
            chooseOutput(*first, SYNTH_OUT);
            chooseOutput(*first, SYNTH_OUT); // its own output again
            chooseOutput(*second, SYNTH_OUT);

            THEN("the second is refused until the first goes")
            {
                CHECK(first->controller().hasSynthOutput());
                CHECK_FALSE(second->controller().hasSynthOutput());
                CHECK(reader.notice.find("already used by another Xplorer plugin") != std::string::npos);
                first.reset();
                chooseOutput(*second, SYNTH_OUT);
                CHECK(second->controller().hasSynthOutput());
            }
        }
        second->setListener(nullptr);
    }
}
