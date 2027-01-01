#pragma once

// The standalone application: its session, its window, and how it ends.
// [RQ-GUI-005..007, RQ-GUI-085, RQ-VST-002, ADR-VST-001 (DEC-VST-002)]

#include "SessionFactory.hpp"

#include <juce_gui_extra/juce_gui_extra.h>

#include <memory>

namespace xplorer::app
{
    class XplorerApplication : public juce::JUCEApplication
    {
    public:
        XplorerApplication();
        ~XplorerApplication() override;

        // Both read the build's own compile-time definitions, never a literal:
        // a literal cannot be kept in step with what was actually built, which
        // is how the About box came to advertise 0.1.0 while every published
        // artefact carried a different version. [RQ-BLD-015, RQ-BLD-016]
        const juce::String getApplicationName() override { return JUCE_APPLICATION_NAME_STRING; }
        const juce::String getApplicationVersion() override { return XPL_VERSION_FULL_STRING; }
        bool moreThanOneInstanceAllowed() override { return false; } // [RQ-FMW-072]

        void initialise(const juce::String& commandLine) override;
        void shutdown() override;
        /// Every way of closing ends here: the button and the keys of the
        /// window, File > Exit, and the system. Refused while a bank is sent, and
        /// asked when edits of the multi patch would be lost.
        /// [RQ-GUI-085, RQ-MLT-013]
        void systemRequestedQuit() override;
        void unhandledException(const std::exception* e, const juce::String& sourceFile, int lineNumber) override;

    protected:
        // Replaced by the tests, which must open neither the ports nor the
        // files of the user.
        [[nodiscard]] virtual std::unique_ptr<ProcessLog> makeLog();
        [[nodiscard]] virtual std::unique_ptr<Session> makeSession();
        /// The application ends: every condition is met.
        virtual void end() { quit(); }
        [[nodiscard]] juce::DocumentWindow* window() const { return _window.get(); }

    private:
        void askToLoseMultiEdits();

        bool _isAsking = false; ///< the question is shown [RQ-MLT-013]
        std::unique_ptr<ProcessLog> _log;
        std::unique_ptr<Session> _session; // before the window that shows it [RQ-VST-003]
        std::unique_ptr<juce::DocumentWindow> _window;
    };
}
