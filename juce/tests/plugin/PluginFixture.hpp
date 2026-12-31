#pragma once

// A plugin over a simulated MIDI output. [RQ-VST-001]

#include "Processor.hpp"

#include "../support/MessageLoop.hpp"
#include "common/midi/MockMidiBackend.hpp"

namespace xplorer::testing
{
    inline constexpr auto SYNTH_OUT = "Synth Out";

    struct PluginFixture
    {
        PluginFixture()
        {
            auto ports = std::make_unique<common::midi::MockMidiBackend>();
            backend = ports.get();
            backend->addOutputDevice(SYNTH_OUT);
            auto service = std::make_unique<settings::InMemorySettingsService>();
            auto chosen = service->allUsersSettings();
            chosen.midiConfig.synthOutputDeviceName = SYNTH_OUT;
            chosen.midiConfig.sysexTransmitDelay = 1;
            chosen.midiConfig.smartAllNotesOff = false;
            service->saveSettings(chosen);
            processor = std::make_unique<app::Processor>(std::make_unique<app::Session>(
                std::move(ports), std::move(service), loop, "TEST", app::Product::Plugin));
        }

        const juce::ScopedJuceInitialiser_GUI juceInit;
        std::shared_ptr<MessageLoop> loop = std::make_shared<MessageLoop>();
        common::midi::MockMidiBackend* backend = nullptr;
        std::unique_ptr<app::Processor> processor;
    };
}
