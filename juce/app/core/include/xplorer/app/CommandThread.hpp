#pragma once

// Runs commands one after the other on a thread of its own, for those that wait
// between two messages to the synth. [RQ-VST-025, ADR-VST-001 (DEC-VST-009)]

#include <condition_variable>
#include <deque>
#include <functional>
#include <mutex>
#include <thread>

namespace xplorer::app
{
    class CommandThread
    {
    public:
        CommandThread();
        /// Waits for the command in progress; those not started are dropped.
        ~CommandThread();

        CommandThread(const CommandThread&) = delete;
        CommandThread& operator=(const CommandThread&) = delete;

        /// `command` must not throw.
        void add(std::function<void()> command);

        /// For a long command, to give up when the thread is ending.
        [[nodiscard]] bool isEnding() const { return _thread.get_stop_token().stop_requested(); }

    private:
        void work(const std::stop_token& stopToken);

        std::mutex _mutex;
        std::condition_variable_any _wake;
        std::deque<std::function<void()>> _commands;
        std::jthread _thread; // last: it uses the others
    };
}
