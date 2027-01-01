// [RQ-VST-016, RQ-VST-017, RQ-VST-023, ADR-VST-001 (DEC-VST-006)]
#include "xplorer/app/HostPlaying.hpp"

#include "midiapp/service/Logger.hpp"

#include <chrono>
#include <utility>

namespace xplorer::app
{
    namespace
    {
        constexpr std::uint8_t NOTE_OFF = 0x80;
        constexpr std::uint8_t NOTE_ON = 0x90;
        constexpr std::uint8_t CONTROLLER = 0xB0;
        constexpr std::uint8_t HOLD_PEDAL = 64;
        constexpr std::uint8_t PEDAL_DOWN = 64; // and above
        /// The audio thread wakes nobody, which needs a lock: the line is read
        /// often while the host calls the plugin, seldom otherwise.
        constexpr std::chrono::milliseconds AWAKE_PERIOD{1};
        constexpr std::chrono::milliseconds ASLEEP_PERIOD{20};
        /// Readings without a call of the host before sleeping.
        constexpr int READINGS_BEFORE_SLEEP = 1000;
    }

    HostPlaying::HostPlaying(std::function<void(const PlayedMessage&)> send)
        : _send(std::move(send)), _thread([this](const std::stop_token& stopToken) { work(stopToken); })
    {
    }

    // [RQ-VST-017]
    HostPlaying::~HostPlaying()
    {
        try
        {
            _thread.request_stop();
            _thread.join();
            const std::lock_guard lock(_mutex);
            release();
        }
        catch (...) // NOSONAR: whatever it is, it would end the host
        {
            XPL_LOG(midiapp::service::LogDomain::Midi, midiapp::service::TraceLevel::Error,
                    "The held notes could not be ended");
        }
    }

    // A full line loses the message, thus maybe the end of a note: all the held
    // ones are then ended. [RQ-VST-017, RQ-VST-023]
    void HostPlaying::put(const PlayedMessage& message) noexcept
    {
        const auto written = _written.load();
        if (written - _read.load() >= CAPACITY)
        {
            requestRelease();
            return;
        }
        _line[written % CAPACITY] = message;
        _written.store(written + 1);
    }

    // [RQ-VST-017]
    void HostPlaying::change(const std::function<void()>& action)
    {
        const std::lock_guard lock(_mutex);
        sendWaiting();
        release();
        action();
    }

    // [RQ-VST-016]
    void HostPlaying::work(const std::stop_token& stopToken)
    {
        int idleReadings = READINGS_BEFORE_SLEEP;
        std::unique_lock lock(_mutex);
        while (!stopToken.stop_requested())
        {
            idleReadings = _isAwake.exchange(false) ? 0 : idleReadings + 1;
            sendWaiting();
            const auto period = idleReadings < READINGS_BEFORE_SLEEP ? AWAKE_PERIOD : ASLEEP_PERIOD;
            _wake.wait_for(lock, stopToken, period, [] { return false; });
        }
    }

    // [RQ-VST-016, RQ-VST-017]
    void HostPlaying::sendWaiting()
    {
        const auto written = _written.load();
        for (auto read = _read.load(); read != written; ++read)
        {
            const auto message = _line[read % CAPACITY];
            _read.store(read + 1);
            follow(message);
            _send(message);
        }
        if (_isReleaseAsked.exchange(false))
        {
            release();
        }
    }

    // [RQ-VST-017]
    void HostPlaying::follow(const PlayedMessage& message)
    {
        const bool isNoteOn = message.command == NOTE_ON && message.data2 > 0;
        if (isNoteOn)
        {
            ++_heldCount[message.data1 % NOTE_COUNT];
        }
        else if (message.command == NOTE_OFF || message.command == NOTE_ON)
        {
            auto& count = _heldCount[message.data1 % NOTE_COUNT];
            count = count > 0 ? count - 1 : 0;
        }
        else if (message.command == CONTROLLER && message.data1 == HOLD_PEDAL)
        {
            _isPedalDown = message.data2 >= PEDAL_DOWN;
        }
    }

    // [RQ-VST-017]
    void HostPlaying::release()
    {
        for (std::size_t note = 0; note < NOTE_COUNT; ++note)
        {
            for (; _heldCount[note] > 0; --_heldCount[note])
            {
                _send({NOTE_OFF, static_cast<std::uint8_t>(note), 0});
            }
        }
        if (std::exchange(_isPedalDown, false))
        {
            _send({CONTROLLER, HOLD_PEDAL, 0});
        }
    }
}
