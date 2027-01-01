#pragma once

// The window of the application over a simulated Xpander in multi mode.
// [RQ-MLT-001, RQ-MLT-002, RQ-MLT-015]

#include "MessageLoop.hpp"
#include "SimulatedMultiXpander.hpp"

#include "MainComponent.hpp"
#include "common/midi/MockMidiBackend.hpp"

#include <algorithm>
#include <chrono>
#include <memory>
#include <stdexcept>
#include <thread>
#include <vector>

namespace xplorer::testing
{
    /// The events of the controller arrive on the thread of the test.
    struct MultiWindow
    {
        static constexpr auto SYNTH_OUT = "Synth Out";
        static constexpr auto SYNTH_IN = "Synth In";
        static constexpr int DEFAULT_NUMBER = 12;

        explicit MultiWindow(bool isMatrix12 = false)
        {
            backend.addOutputDevice(SYNTH_OUT);
            backend.addInputDevice(SYNTH_IN);
            auto chosen = session.settingsService().allUsersSettings();
            chosen.midiConfig.synthOutputDeviceName = SYNTH_OUT;
            chosen.midiConfig.synthInputDeviceName = SYNTH_IN;
            chosen.midiConfig.smartAllNotesOff = false;
            chosen.midiConfig.synthTypeIsMatrix12 = isMatrix12;
            chosen.midiConfig.defaultMultiPatchNumber = DEFAULT_NUMBER;
            chosen.midiConfig.sysexTransmitDelay = 1;
            chosen.midiConfig.multiEditDelay = 1;
            chosen.midiConfig.multiVoiceDelay = 1;
            chosen.midiConfig.multiModeDelay = 1;
            session.settingsService().saveSettings(chosen);
            for (int number = 0; number < model::constants::SINGLE_TONES_MAX_COUNT; ++number)
            {
                // No name is left to read: the scenarios look at the other messages.
                const_cast<controller::SinglePatchNames&>(session.controller().singlePatchNames())
                    .learn(number, "NAME" + std::to_string(number));
            }
            session.start();
            deliver();
        }

        /// Waits for what was asked, gives it to the Xpander, and its answers back.
        std::vector<common::midi::MidiMessage> deliver()
        {
            using namespace std::chrono_literals;
            constexpr auto ENOUGH_FOR_A_SCAN = 40ms;
            constexpr int ATTEMPTS = 2000;
            std::this_thread::sleep_for(ENOUGH_FOR_A_SCAN);
            for (int i = 0; i < ATTEMPTS && session.controller().isSendingMulti(); ++i)
            {
                std::this_thread::sleep_for(1ms);
            }
            auto sent = backend.sentMessages(SYNTH_OUT);
            backend.clearSentMessages();
            for (const auto& message : sent)
            {
                xpander.receive(message.bytes());
            }
            for (const auto& [kind, number] : xpander.requests)
            {
                if (kind == 1 && isAnswering)
                {
                    backend.injectIncoming(SYNTH_IN, common::midi::MidiMessage::sysEx(xpander.stored(number)));
                }
            }
            xpander.requests.clear();
            loop->deliver();
            return sent;
        }

        /// A gesture on the panel: the Xpander does it and tells it.
        void onPanel(const std::vector<std::uint8_t>& sysEx)
        {
            xpander.receive(sysEx);
            backend.injectIncoming(SYNTH_IN, common::midi::MidiMessage::sysEx(sysEx));
            loop->deliver();
        }

        static std::vector<std::uint8_t> modeButton(std::uint8_t button)
        {
            return {0xF0, 0x10, 0x02, 0x0D, button, 0x00, 0xF7};
        }
        static constexpr std::uint8_t SINGLE = 0x01;
        static constexpr std::uint8_t MULTI = 0x02;

        static auto countOf(const std::vector<common::midi::MidiMessage>& sent, const std::vector<std::uint8_t>& bytes)
        {
            return std::ranges::count_if(sent, [&](const auto& message) { return message.toBytes() == bytes; });
        }

        /// The first component of this name, at any depth.
        static juce::Component* find(juce::Component& parent, const juce::String& name)
        {
            for (auto* child : parent.getChildren())
            {
                if (child->getName() == name)
                {
                    return child;
                }
                if (auto* found = find(*child, name); found != nullptr)
                {
                    return found;
                }
            }
            return nullptr;
        }
        juce::Button& button(const juce::String& name)
        {
            auto* found = dynamic_cast<juce::Button*>(find(window, name));
            jassert(found != nullptr);
            return *found;
        }
        /// Apart: the envelopes have buttons of the same names.
        juce::Button& tab(const juce::String& name)
        {
            for (auto* child : window.getChildren())
            {
                if (auto* tabs = dynamic_cast<app::ModeTabs*>(child); tabs != nullptr)
                {
                    return dynamic_cast<juce::Button&>(*find(*tabs, name));
                }
            }
            throw std::logic_error("no mode tabs");
        }
        void chooseMulti()
        {
            tab("MULTI").onClick();
            deliver();
        }

        const juce::ScopedJuceInitialiser_GUI juceInit;
        std::shared_ptr<MessageLoop> loop = std::make_shared<MessageLoop>();
        std::unique_ptr<common::midi::MockMidiBackend> ports = std::make_unique<common::midi::MockMidiBackend>();
        common::midi::MockMidiBackend& backend = *ports;
        app::Session session{std::move(ports), std::make_unique<settings::InMemorySettingsService>(), loop, "TEST"};
        app::ScaledCanvasComponent window{session};
        SimulatedMultiXpander xpander;
        bool isAnswering = true;
    };
}
