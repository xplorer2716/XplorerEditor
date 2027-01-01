// [RQ-GUI-005..007, RQ-GUI-085, RQ-VST-002, ADR-VST-001 (DEC-VST-002)]
#include "Application.hpp"

#include "MainComponent.hpp"

#include "midiapp/service/Logger.hpp"

#include <utility>

namespace xplorer::app
{
    namespace
    {
        class MainWindow final : public juce::DocumentWindow
        {
        public:
            explicit MainWindow(Session& session)
                : juce::DocumentWindow("Xplorer",
                                       juce::Colours::black,
                                       juce::DocumentWindow::allButtons)
            {
                setUsingNativeTitleBar(true);
                // resizeToFitContent = false: the window states the size and the
                // content follows, rather than the content's constructor stating
                // it and the window reading it back. [DEC-JUC-064]
                setContentOwned(std::make_unique<ScaledCanvasComponent>(session).release(), false);
                session.start(); // the content is there to show what it reports [RQ-BUG-002]
                setResizable(true, true);        // [RQ-GUI-005]
                applyWindowScale(*this, 1.0F);   // opens at 1x [RQ-SCL-001]
                setVisible(true);
            }

            void closeButtonPressed() override
            {
                juce::JUCEApplication::getInstance()->systemRequestedQuit();
            }
        };
    }

    XplorerApplication::XplorerApplication() = default;
    XplorerApplication::~XplorerApplication() = default;

    std::unique_ptr<ProcessLog> XplorerApplication::makeLog() { return std::make_unique<ProcessLog>(); }
    std::unique_ptr<Session> XplorerApplication::makeSession() { return makeApplicationSession(); }

    void XplorerApplication::initialise(const juce::String&)
    {
        // No splash: it mirrored the main panel (paintVectorBackground),
        // which is resizable (RQ-SCL-001/002) and user-themeable
        // (RQ-GUI-046, RQ-DSN-095) -- a copy of it cannot match the window
        // that follows at any size or delay. Removed rather than re-timed
        // or realigned. [RQ-GUI-055, ADR-JUC-030 (DEC-JUC-092)]
        _log = makeLog();
        _session = makeSession();
        _window = std::make_unique<MainWindow>(*_session);
    }

    // An interrupted restoration would leave the memory of the synth half
    // replaced. The window comes to the front, whose VFD tells to wait. In the
    // application, only a bank being sent makes the session busy. [RQ-GUI-085]
    void XplorerApplication::systemRequestedQuit()
    {
        if (_session != nullptr && _session->isBusy())
        {
            _window->setMinimised(false);
            _window->toFront(true);
            return;
        }
        if (_session != nullptr && _session->controller().multi().isEdited())
        {
            askToLoseMultiEdits();
            return;
        }
        end();
    }

    // [RQ-MLT-013]
    void XplorerApplication::askToLoseMultiEdits()
    {
        if (std::exchange(_isAsking, true))
        {
            return;
        }
        constexpr int QUIT = 1; // what JUCE gives for the first button
        juce::AlertWindow::showOkCancelBox(
            juce::MessageBoxIconType::QuestionIcon, "Xplorer",
            "Multi patch " + juce::String(_session->controller().multi().currentNumber())
                + " holds edits that are not stored. Quit without storing them?",
            "Quit", "Cancel", _window.get(),
            juce::ModalCallbackFunction::create(
                [this](int result)
                {
                    _isAsking = false;
                    if (result == QUIT)
                    {
                        end();
                    }
                }));
    }

    // Top-level exception surface (reference TopLevelExceptionHandler). [RQ-GUI-035]
    void XplorerApplication::unhandledException(const std::exception* e, const juce::String& sourceFile,
                                                int lineNumber)
    {
        // [RQ-FMW-076, RQ-GUI-035, ADR-FMW-001 (DEC-FMW-002, DEC-FMW-004)]
        XPL_LOG(midiapp::service::LogDomain::UiEvents, midiapp::service::TraceLevel::Error,
                "Unhandled exception: "
                    + std::string(e != nullptr ? e->what() : "unknown exception") + " at "
                    + sourceFile.toStdString() + ":" + std::to_string(lineNumber));
        juce::AlertWindow::showMessageBoxAsync(
            juce::MessageBoxIconType::WarningIcon, "Xplorer - unexpected error",
            juce::String(e != nullptr ? e->what() : "unknown exception") + "\nat "
                + sourceFile + ":" + juce::String(lineNumber)
                + "\nPlease report this at github.com/xplorer2716/XplorerEditor.");
    }

    void XplorerApplication::shutdown()
    {
        // Stopped first, while the output is open. The log file handle is
        // released once the window can no longer write. [RQ-CTL-060, RQ-NFR-008]
        if (_session != nullptr)
        {
            _session->stop();
        }
        _window.reset();
        _log.reset();
        _session.reset();
    }
}
