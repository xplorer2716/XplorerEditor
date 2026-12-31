#pragma once

// Gives each output of the system to one session of the process: two plugins on
// one synth would replace each other's sound.
// [RQ-VST-015, ADR-VST-001 (DEC-VST-012)]

#include "common/midi/MidiPorts.hpp"

#include <memory>
#include <string>
#include <vector>

namespace common::midi
{
    class ReservedMidiBackend final : public MidiBackend
    {
    public:
        /// Opens the ports of `backend`.
        explicit ReservedMidiBackend(std::unique_ptr<MidiBackend> backend);

        [[nodiscard]] std::vector<std::string> inputDeviceNames() const override;
        [[nodiscard]] std::vector<std::string> outputDeviceNames() const override;
        [[nodiscard]] std::unique_ptr<MidiInputPort> openInput(const std::string& deviceName) override;
        /// nullptr too while another port of the process has this name.
        [[nodiscard]] std::unique_ptr<MidiOutputPort> openOutput(const std::string& deviceName) override;

        [[nodiscard]] static bool isReserved(const std::string& deviceName);

    private:
        std::unique_ptr<MidiBackend> _backend;
    };
}
