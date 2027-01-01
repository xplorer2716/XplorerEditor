#pragma once

// Answers the message boxes of a test. [RQ-VST-011, RQ-GUI-084]

#include <juce_gui_basics/juce_gui_basics.h>

#include <string>
#include <utility>

#if JUCE_MAC
#include <CoreFoundation/CoreFoundation.h>

namespace juce
{
    extern void initialiseNSApplication(); // as juce_ApplicationBase.cpp declares it
}
#endif

namespace xplorer::testing
{
    /// What a failure of the CI on another system needs.
    inline std::string describeWindows()
    {
        std::string text = "foreground " + std::to_string(juce::Process::isForegroundProcess()) + ", modal "
                           + std::to_string(juce::ModalComponentManager::getInstance()->getNumModalComponents());
        for (int i = 0; i < juce::TopLevelWindow::getNumTopLevelWindows(); ++i)
        {
            const auto* window = juce::TopLevelWindow::getTopLevelWindow(i);
            const auto* peer = window->getPeer();
            text += "; \"" + window->getName().toStdString() + "\" visible " + std::to_string(window->isVisible())
                    + " showing " + std::to_string(window->isShowing()) + " peer " + std::to_string(peer != nullptr)
                    + " minimised " + std::to_string(peer != nullptr && peer->isMinimised()) + " modal "
                    + std::to_string(window->isCurrentlyModal(false));
        }
        return text;
    }

    /// The user: waits for the question, clicks, then lets the answer act.
    class Clicker final : juce::Timer
    {
    public:
        explicit Clicker(juce::String button, int longestWaitMilliseconds = 5000)
            : _button(std::move(button)), _longestWait(longestWaitMilliseconds)
        {
            startTimer(PERIOD_MILLISECONDS);
        }
        juce::String typed; ///< in the field of the question, if it has one
        juce::String title;
        juce::String text; ///< the title, then the message
        int buttonCount = 0;
        std::string history;

        /// On macOS the loop of JUCE returns at once here: it is that of the
        /// application object, which a host has and a test program has not. The
        /// loop of the system, which gives JUCE its messages, is run instead.
        /// [RQ-VST-011]
        void act()
        {
#if JUCE_MAC
            constexpr CFTimeInterval LONGEST_TURN_SECONDS = 0.05;
            constexpr Boolean ONE_SOURCE = true;
            juce::initialiseNSApplication();
            while (!_isDone)
            {
                CFRunLoopRunInMode(kCFRunLoopDefaultMode, LONGEST_TURN_SECONDS, ONE_SOURCE);
            }
#else
            juce::MessageManager::getInstance()->runDispatchLoop();
#endif
        }

    private:
        static constexpr int PERIOD_MILLISECONDS = 50;
        static constexpr int ANSWERED_AFTER_MILLISECONDS = 600;

        void timerCallback() override
        {
            _waited += PERIOD_MILLISECONDS;
            if (_isLeaving)
            {
                stopTimer();
                _isDone = true;
#if !JUCE_MAC
                juce::MessageManager::getInstance()->stopDispatchLoop();
#endif
                return;
            }
            if (const auto windows = describeWindows(); windows != _lastWindows)
            {
                _lastWindows = windows;
                history += "\n" + std::to_string(_waited) + " ms: " + windows;
            }
            auto* modal = juce::ModalComponentManager::getInstance()->getModalComponent(0);
            auto* question = dynamic_cast<juce::AlertWindow*>(modal);
            if (question != nullptr)
            {
                title = question->getName();
                text = question->getDescription();
                buttonCount = question->getNumButtons();
                for (auto* child : question->getChildren())
                {
                    if (auto* field = dynamic_cast<juce::TextEditor*>(child); field != nullptr && typed.isNotEmpty())
                    {
                        field->setText(typed);
                    }
                }
                question->triggerButtonClick(_button);
            }
            if (question != nullptr || _waited >= _longestWait)
            {
                _isLeaving = true;
                startTimer(ANSWERED_AFTER_MILLISECONDS);
            }
        }
        const juce::String _button;
        const int _longestWait;
        std::string _lastWindows;
        int _waited = 0;
        bool _isLeaving = false;
        bool _isDone = false;
    };
}
