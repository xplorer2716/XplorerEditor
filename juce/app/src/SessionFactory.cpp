// [RQ-VST-002, RQ-VST-021, ADR-VST-001 (DEC-VST-001, DEC-VST-010, DEC-VST-011)]
#include "SessionFactory.hpp"

#include "JuceEventDispatcher.hpp"
#include "LoggingSink.hpp"
#include "midiapp/service/Logger.hpp"
#include "xplorer/app/LoggingConfigResolver.hpp"
#include "xplorer/app/ProjectSettingsService.hpp"
#include "common/midi/JuceMidiBackend.hpp"
#include "common/midi/ReservedMidiBackend.hpp"

#include <juce_core/juce_core.h>

namespace xplorer::app
{
    // Name and version from the build, not from a literal: the same
    // string the About dialog shows (RQ-BLD-015, RQ-BLD-016), now also
    // the controller's own product-name-and-version (RQ-CTL-061) instead
    // of the constructor's placeholder default — a second call site with
    // its own literal would drift from the About box the moment either
    // changed. [RQ-CTL-061]
    std::string productNameAndVersion()
    {
        return std::string(JUCE_APPLICATION_NAME_STRING) + " " + XPL_VERSION_FULL_STRING;
    }

    namespace
    {
        // The settings directory is <data root>/Xplorer/Xplorer — the vendor
        // folder and the application folder happen to carry the same name, so
        // the nesting reads as a typo unless the component is named.
        // [RQ-SET-001, RQ-QLT-007]
        constexpr const char* SETTINGS_DIRECTORY_NAME = "Xplorer";

        juce::String preferredSettingsDirectory()
        {
            return juce::File::getSpecialLocation(juce::File::commonApplicationDataDirectory)
                .getChildFile(SETTINGS_DIRECTORY_NAME)
                .getChildFile(SETTINGS_DIRECTORY_NAME)
                .getFullPathName();
        }

        // Used when preferredSettingsDirectory() cannot be created — Linux
        // (/opt) and macOS (/Library) are root-owned and this project ships
        // no installer to grant a standard user write access there.
        // [RQ-SET-001, ADR-SET-001 (DEC-SET-001)]
        juce::String fallbackSettingsDirectory()
        {
            return juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
                .getChildFile(SETTINGS_DIRECTORY_NAME)
                .getChildFile(SETTINGS_DIRECTORY_NAME)
                .getFullPathName();
        }

        // Wires the diagnostic logger from persisted configuration: a
        // juce::FileLogger-backed sink at the resolved path, the global
        // severity threshold, and the three domain gates. Called once, right
        // after _settingsService is constructed and before _controller is,
        // so no MIDI/controller activity can ever go unlogged. [RQ-FMW-070,
        // RQ-FMW-073, RQ-SET-008, RQ-NFR-008, ADR-FMW-001 (DEC-FMW-001,
        // DEC-FMW-003)]
        void configureDiagnosticLogging(settings::XmlSettingsService& settingsService)
        {
            using midiapp::service::Logger;
            using midiapp::service::LogDomain;
            using midiapp::service::TraceLevel;

            const auto& loggingConfig = settingsService.allUsersSettings().loggingConfig;
            const auto logFilePath = resolveLogFilePath(loggingConfig.logDirectoryOverride,
                                                          settingsService.settingsFilePath());
            Logger::configure(std::make_unique<JuceFileLoggerSink>(
                juce::File(juce::String(logFilePath)), productNameAndVersion()));
            applyLoggingConfiguration(loggingConfig.severityLevel, loggingConfig.midiDomainEnabled,
                                       loggingConfig.controllerDomainEnabled, loggingConfig.uiDomainEnabled);
            // Reference: Program.cs::LogGeneralInformations() self-reports the resolved
            // trace level; its sibling name/version banner line is already produced by
            // JuceFileLoggerSink's welcome message above, so only this one is added.
            // [RQ-FMW-075, ADR-FMW-001 (DEC-FMW-002, DEC-FMW-004)]
            XPL_LOG(LogDomain::ControllerCalls, TraceLevel::Info,
                    "Logger severity level is: " + std::to_string(loggingConfig.severityLevel));
        }

        std::unique_ptr<settings::XmlSettingsService> openSettingsFile()
        {
            return std::make_unique<settings::XmlSettingsService>(preferredSettingsDirectory().toStdString(),
                                                                  fallbackSettingsDirectory().toStdString());
        }
    }

    // [RQ-VST-022, RQ-FMW-070]
    ProcessLog::ProcessLog()
    {
        configureDiagnosticLogging(*openSettingsFile());
    }

    // Releases the log file handle. [RQ-VST-022, RQ-NFR-008]
    ProcessLog::~ProcessLog()
    {
        midiapp::service::Logger::shutdown();
    }

    // The log is open before the controller exists, so that no MIDI or
    // controller activity goes unlogged. [RQ-VST-002, RQ-FMW-070]
    std::unique_ptr<Session> makeApplicationSession()
    {
        return std::make_unique<Session>(std::make_unique<common::midi::JuceMidiBackend>(), openSettingsFile(),
                                         std::make_shared<JuceEventDispatcher>(), productNameAndVersion());
    }

    // [RQ-VST-010, RQ-VST-021]
    std::unique_ptr<Session> makePluginSession()
    {
        return std::make_unique<Session>(std::make_unique<common::midi::ReservedMidiBackend>(
                                             std::make_unique<common::midi::JuceMidiBackend>()), // [RQ-VST-015]
                                         std::make_unique<ProjectSettingsService>([] { return openSettingsFile(); }),
                                         std::make_shared<JuceEventDispatcher>(), productNameAndVersion(),
                                         Product::Plugin);
    }
}
