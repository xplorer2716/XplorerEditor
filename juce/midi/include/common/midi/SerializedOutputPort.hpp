#pragma once

// An output whose messages are sent one after the other, for a port that two
// threads use and that has no protection of its own.
// [RQ-VST-033, ADR-VST-002 (DEC-VST-019)]

#include "common/midi/MidiPorts.hpp"

#include <memory>
#include <mutex>
#include <string>
#include <utility>

namespace common::midi
{
    class SerializedOutputPort final : public MidiOutputPort
    {
    public:
        explicit SerializedOutputPort(std::unique_ptr<MidiOutputPort> port) : _port(std::move(port)) {}

        [[nodiscard]] std::string deviceName() const override { return _port->deviceName(); }
        /// Waits for the end of a message being sent by another thread.
        void send(const MidiMessage& message) override
        {
            const std::lock_guard lock(_mutex);
            _port->send(message);
        }

    private:
        std::unique_ptr<MidiOutputPort> _port;
        std::mutex _mutex;
    };
}
