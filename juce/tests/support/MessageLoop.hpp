#pragma once

// The message thread of a test. [RQ-VST-025]

#include "xplorer/app/Session.hpp"

#include <chrono>
#include <functional>
#include <mutex>
#include <thread>
#include <utility>
#include <vector>

namespace xplorer::testing
{
    /// A message loop: posted from any thread, delivered on that of the test.
    class MessageLoop final : public midiapp::controller::EventDispatcher
    {
    public:
        void post(std::function<void()> action) override
        {
            const std::lock_guard lock(_mutex);
            _actions.push_back(std::move(action));
        }
        void deliver()
        {
            std::vector<std::function<void()>> actions;
            {
                const std::lock_guard lock(_mutex);
                actions = std::exchange(_actions, {});
            }
            for (const auto& action : actions)
            {
                action();
            }
        }
        void deliverUntilIdle(const app::Session& session)
        {
            constexpr int ATTEMPTS = 10000;
            for (int i = 0; i < ATTEMPTS && session.isBusy(); ++i)
            {
                deliver();
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
            deliver();
        }

    private:
        std::mutex _mutex;
        std::vector<std::function<void()>> _actions;
    };
}
