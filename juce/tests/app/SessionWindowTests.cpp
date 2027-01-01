#include <catch2/catch_test_macros.hpp>

#include "MainComponent.hpp"

#include "xplorer/app/ControlTable.hpp"
#include "common/midi/MockMidiBackend.hpp"

// The real window, destroyed and created again as a plugin host does.
// [RQ-VST-003, ADR-VST-001 (DEC-VST-001)]

using namespace xplorer;
using common::midi::MockMidiBackend;

namespace
{
    constexpr auto SYNTH_OUT = "Synth Out";
    constexpr int CUTOFF = 42;

    /// Tells whether the control placed where the control table puts `tag` shows `value`.
    bool isShown(const juce::Component& window, const std::string& tag, int value)
    {
        for (const auto& spec : app::controlTable())
        {
            const juce::Rectangle<int> place(spec.x, spec.y, spec.width, spec.height);
            for (auto* child : window.getChildren())
            {
                const auto* slider = dynamic_cast<const juce::Slider*>(child);
                if (tag == spec.tag && slider != nullptr && slider->getBounds() == place)
                {
                    return juce::roundToInt(slider->getValue()) == value;
                }
            }
        }
        return false;
    }
}

SCENARIO("Closing and reopening the window keeps the sound and the ports", "[RQ-VST-003]")
{
    GIVEN("an edited sound and an open output")
    {
        const juce::ScopedJuceInitialiser_GUI juceInit;
        auto ports = std::make_unique<MockMidiBackend>();
        auto& backend = *ports;
        backend.addOutputDevice(SYNTH_OUT);
        auto service = std::make_unique<settings::InMemorySettingsService>();
        auto chosen = service->allUsersSettings();
        chosen.midiConfig.synthOutputDeviceName = SYNTH_OUT;
        service->saveSettings(chosen);
        app::Session session(std::move(ports), std::move(service), nullptr, "TEST");
        auto window = std::make_unique<app::MainComponent>(session);
        session.start();
        session.controller().setParameter("VCF_FREQ", CUTOFF);

        WHEN("the window is destroyed then created again")
        {
            window.reset();
            const int openWithoutWindow = backend.openOutputPortCount(SYNTH_OUT);
            window = std::make_unique<app::MainComponent>(session);

            THEN("the output never closed and the sound is shown")
            {
                CHECK(openWithoutWindow == 1);
                CHECK(backend.openOutputPortCount(SYNTH_OUT) == 1);
                CHECK(session.controller().isRunning());
                CHECK(isShown(*window, "VCF_FREQ", CUTOFF));
            }
        }
    }
}
