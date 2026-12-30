#pragma once

// The settings of one plugin: its MIDI section belongs to the project, the
// others to the user, who shares them with the application.
// [RQ-VST-010, RQ-VST-020, RQ-VST-021, ADR-VST-001 (DEC-VST-010)]

#include "xplorer/settings/SettingsService.hpp"

#include <functional>
#include <memory>

namespace xplorer::app
{
    class ProjectSettingsService final : public settings::ISettingsService
    {
    public:
        using Opening = std::function<std::unique_ptr<settings::ISettingsService>()>;

        /// `openShared` gives the settings of the user, read again at each call.
        explicit ProjectSettingsService(Opening openShared);

        [[nodiscard]] const settings::AllUsersSettings& allUsersSettings() override { return _settings; }
        /// Keeps the MIDI section here and writes the others to those of the
        /// user, whose own MIDI section does not change.
        void saveSettings(const settings::AllUsersSettings& settings) override;
        void resetSettings() override;

    private:
        Opening _openShared;
        settings::AllUsersSettings _settings;
    };
}
