// [RQ-VST-010, RQ-VST-020, RQ-VST-021, ADR-VST-001 (DEC-VST-010)]
#include "xplorer/app/ProjectSettingsService.hpp"

#include <utility>

namespace xplorer::app
{
    namespace
    {
        /// The host automates the plugin: neither an automation input nor
        /// controllers. [RQ-VST-020]
        settings::AllUsersSettings::MidiConfiguration
        withoutControllers(settings::AllUsersSettings::MidiConfiguration midi)
        {
            midi.automationInputDeviceName.clear();
            midi.automationTable.clear();
            return midi;
        }
    }

    // No port is chosen until the user or the project does. [RQ-VST-012, RQ-VST-021]
    ProjectSettingsService::ProjectSettingsService(Opening openShared)
        : _openShared(std::move(openShared)), _settings(_openShared()->allUsersSettings())
    {
        _settings.midiConfig = withoutControllers(settings::defaultAllUsersSettings().midiConfig);
    }

    // [RQ-VST-010, RQ-VST-021]
    void ProjectSettingsService::saveSettings(const settings::AllUsersSettings& settings)
    {
        // Opening a project changes the MIDI section only: the file is then
        // left alone.
        if (settings.uiConfig != _settings.uiConfig || settings.randomizerConfig != _settings.randomizerConfig
            || settings.loggingConfig != _settings.loggingConfig)
        {
            const auto shared = _openShared();
            auto preferences = settings;
            preferences.midiConfig = shared->allUsersSettings().midiConfig;
            shared->saveSettings(preferences);
        }
        _settings = settings;
        _settings.midiConfig = withoutControllers(settings.midiConfig);
    }

    // [RQ-SET-004]
    void ProjectSettingsService::resetSettings()
    {
        saveSettings(settings::defaultAllUsersSettings());
    }
}
