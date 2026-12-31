// [RQ-VST-015, ADR-VST-001 (DEC-VST-012)]
#include "common/midi/ReservedMidiBackend.hpp"

#include <mutex>
#include <set>
#include <utility>

namespace common::midi
{
    namespace
    {
        struct ReservedNames
        {
            std::mutex mutex;
            std::set<std::string, std::less<>> names;
        };

        /// One for the process, which is the point. [RQ-VST-015]
        ReservedNames& reserved()
        {
            static ReservedNames instance;
            return instance;
        }

        /// [RQ-VST-015]
        class ReservedOutputPort final : public MidiOutputPort
        {
        public:
            ReservedOutputPort(std::unique_ptr<MidiOutputPort> port, std::string name)
                : _port(std::move(port)), _name(std::move(name))
            {
            }
            ~ReservedOutputPort() override
            {
                _port.reset(); // closed before another session may open it
                auto& all = reserved();
                const std::lock_guard lock(all.mutex);
                all.names.erase(_name);
            }
            ReservedOutputPort(const ReservedOutputPort&) = delete;
            ReservedOutputPort& operator=(const ReservedOutputPort&) = delete;

            [[nodiscard]] std::string deviceName() const override { return _port->deviceName(); }
            void send(const MidiMessage& message) override { _port->send(message); }

        private:
            std::unique_ptr<MidiOutputPort> _port;
            std::string _name;
        };
    }

    ReservedMidiBackend::ReservedMidiBackend(std::unique_ptr<MidiBackend> backend) : _backend(std::move(backend)) {}

    std::vector<std::string> ReservedMidiBackend::inputDeviceNames() const { return _backend->inputDeviceNames(); }

    std::vector<std::string> ReservedMidiBackend::outputDeviceNames() const { return _backend->outputDeviceNames(); }

    std::unique_ptr<MidiInputPort> ReservedMidiBackend::openInput(const std::string& deviceName)
    {
        return _backend->openInput(deviceName);
    }

    // [RQ-VST-015]
    std::unique_ptr<MidiOutputPort> ReservedMidiBackend::openOutput(const std::string& deviceName)
    {
        auto& all = reserved();
        const std::lock_guard lock(all.mutex);
        if (all.names.contains(deviceName))
        {
            return nullptr;
        }
        auto port = _backend->openOutput(deviceName);
        if (port == nullptr)
        {
            return nullptr;
        }
        all.names.insert(deviceName);
        return std::make_unique<ReservedOutputPort>(std::move(port), deviceName);
    }

    // [RQ-VST-015]
    bool ReservedMidiBackend::isReserved(const std::string& deviceName)
    {
        auto& all = reserved();
        const std::lock_guard lock(all.mutex);
        return all.names.contains(deviceName);
    }
}
