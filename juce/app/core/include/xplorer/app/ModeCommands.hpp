#pragma once

// Which commands stay available in multi mode: one table for the menus, the
// buttons and the keyboard shortcuts.
// [RQ-MLT-021, ADR-MLT-002 (DEC-MLT-016)]

#include "xplorer/app/MenuIds.hpp"

#include <algorithm>
#include <array>

namespace xplorer::app
{
    /// The others act on a patch file, or on the sound of the single patch, which
    /// is hidden. Previous, next, go to, store and rename act on the multi patch.
    inline constexpr std::array MULTI_MODE_COMMANDS{
        MenuItem::FileExit,
        MenuItem::PatchNext,
        MenuItem::PatchPrevious,
        MenuItem::PatchGoto,
        MenuItem::PatchStore,
        MenuItem::PatchRename,
        MenuItem::ToolsSettings,
        MenuItem::ToolsTuneRequest,
        MenuItem::ToolsPianoKeyboard,
        MenuItem::ToolsTestDisplay,
        MenuItem::ToolsBackupAllData,
        MenuItem::ToolsRestoreAllData,
        MenuItem::HelpAbout,
        MenuItem::HelpUserManual,
        MenuItem::HelpReleases,
        MenuItem::HelpWebsite};

    [[nodiscard]] constexpr bool isAvailableInMultiMode(MenuItem item)
    {
        return std::ranges::find(MULTI_MODE_COMMANDS, item) != MULTI_MODE_COMMANDS.end();
    }
}
