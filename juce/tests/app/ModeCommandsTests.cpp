#include <catch2/catch_test_macros.hpp>

#include "xplorer/app/ModeCommands.hpp"

using namespace xplorer::app;

SCENARIO("The commands without a multi version are off in multi mode", "[RQ-MLT-021][DEC-MLT-016]")
{
    using enum MenuItem;
    GIVEN("the table of the commands")
    {
        THEN("those on a patch file, or on the sound of a single patch, are off")
        {
            for (const auto item : {FileNew, FileOpen, FileSave, PatchRandomize, PatchSynchronize, ToolsGetAllSinglePatches,
                                    ToolsExtractSinglePatches})
            {
                CAPTURE(menuItemId(item));
                CHECK_FALSE(isAvailableInMultiMode(item));
            }
        }
        THEN("those on the multi patch, the settings and the whole memory stay")
        {
            for (const auto item : {PatchPrevious, PatchNext, PatchGoto, PatchRename, PatchStore, ToolsSettings,
                                    ToolsBackupAllData, ToolsRestoreAllData, FileExit, HelpAbout})
            {
                CAPTURE(menuItemId(item));
                CHECK(isAvailableInMultiMode(item));
            }
        }
    }
}
