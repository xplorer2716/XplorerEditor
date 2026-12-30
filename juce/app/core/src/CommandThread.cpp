// [RQ-VST-025, ADR-VST-001 (DEC-VST-009)]
#include "xplorer/app/CommandThread.hpp"

#include <utility>

namespace xplorer::app
{
    CommandThread::CommandThread()
        : _thread([this](const std::stop_token& stopToken) { work(stopToken); })
    {
    }

    // [RQ-VST-025]
    CommandThread::~CommandThread()
    {
        _thread.request_stop();
        _thread.join();
    }

    // [RQ-VST-025]
    void CommandThread::add(std::function<void()> command)
    {
        {
            const std::lock_guard lock(_mutex);
            _commands.push_back(std::move(command));
        }
        _wake.notify_one();
    }

    // [RQ-VST-025]
    void CommandThread::work(const std::stop_token& stopToken)
    {
        std::unique_lock lock(_mutex);
        while (_wake.wait(lock, stopToken, [this] { return !_commands.empty(); }) && !stopToken.stop_requested())
        {
            const auto command = std::move(_commands.front());
            _commands.pop_front();
            lock.unlock();
            command();
            lock.lock();
        }
    }
}
