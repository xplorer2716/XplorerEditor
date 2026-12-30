#pragma once

// The notes and controllers played by a plugin host, from its audio thread to
// the synth. They do not wait for the transmit delay, which concerns SysEx.
// [RQ-VST-016, RQ-VST-017, RQ-VST-023, ADR-VST-001 (DEC-VST-006)]

#include <array>
#include <atomic>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <mutex>
#include <thread>

namespace xplorer::app
{
    /// One channel message without its channel, which is that of the settings.
    struct PlayedMessage
    {
        std::uint8_t command = 0; ///< status byte with a null channel
        std::uint8_t data1 = 0;
        std::uint8_t data2 = 0;
        bool operator==(const PlayedMessage&) const = default;
    };

    class HostPlaying
    {
    public:
        static constexpr std::size_t CAPACITY = 1024;

        /// `send` is called on the thread of this object, or on that of change().
        explicit HostPlaying(std::function<void(const PlayedMessage&)> send);
        /// Ends the held notes first.
        ~HostPlaying();

        HostPlaying(const HostPlaying&) = delete;
        HostPlaying& operator=(const HostPlaying&) = delete;

        /// The three next ones neither lock, allocate nor wait; from one thread
        /// at a time, that of the audio.
        void put(const PlayedMessage& message) noexcept;
        void keepAwake() noexcept { _isAwake.store(true, std::memory_order_relaxed); }
        void requestRelease() noexcept { _isReleaseAsked.store(true, std::memory_order_release); }

        /// Ends the held notes, then runs `action` while nothing is sent: for a
        /// change of output or of channel. [RQ-VST-017]
        void change(const std::function<void()>& action);

    private:
        void work(const std::stop_token& stopToken);
        void sendWaiting();
        void follow(const PlayedMessage& message);
        void release();

        std::function<void(const PlayedMessage&)> _send;

        // One writer, the audio thread, and one reader, under _mutex.
        std::array<PlayedMessage, CAPACITY> _line{};
        std::atomic<std::size_t> _written{0};
        std::atomic<std::size_t> _read{0};
        std::atomic<bool> _isReleaseAsked{false};
        std::atomic<bool> _isAwake{false};

        std::mutex _mutex;
        std::condition_variable_any _wake;
        static constexpr std::size_t NOTE_COUNT = 128;
        std::array<int, NOTE_COUNT> _heldCount{};
        bool _isPedalDown = false;

        std::jthread _thread; // last: it uses the others
    };
}
