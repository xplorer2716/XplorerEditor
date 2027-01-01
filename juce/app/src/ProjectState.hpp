#pragma once

// What a host saves with its project: the whole patch and the MIDI settings, as
// a JSON text. [RQ-VST-009, RQ-VST-010, RQ-VST-014, ADR-VST-001 (DEC-VST-008)]

#include "xplorer/settings/AllUsersSettings.hpp"

#include <juce_core/juce_core.h>

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace xplorer::app
{
    struct ProjectState
    {
        std::vector<std::uint8_t> patch;
        int programNumber = 0;
        /// Without the automation input nor the controllers. [RQ-VST-020]
        settings::AllUsersSettings::MidiConfiguration midi;
        int windowWidth = 0; ///< 0 when no window was opened
    };

    [[nodiscard]] juce::String toText(const ProjectState& state);

    /// The whole text is checked first; `fault` receives the reason of a refusal.
    [[nodiscard]] std::optional<ProjectState> readProjectState(const juce::String& text, std::string& fault);
}
