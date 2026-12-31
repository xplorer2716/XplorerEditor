#pragma once

// The parameters a plugin host can automate: those of the model, each instance
// of a page family apart, whatever page the window shows, then the amount of
// each line of the modulation matrix.
// [RQ-VST-004, RQ-VST-005, ADR-VST-001 (DEC-VST-004, DEC-VST-005)]

#include <string>
#include <vector>

namespace xplorer::app
{
    struct HostParameterDescription
    {
        std::string identifier; ///< name in the model; permanent, projects refer to it
        std::string name;       ///< as on the VFD
        int minimum = 0;
        int maximum = 0;
        int initial = 0;
        std::vector<std::string> labels; ///< one per value, or empty for a number
        int matrixLine = 0;              ///< from 1; 0 for a simple parameter
    };

    /// In an order that never changes: a later version only adds at the end.
    [[nodiscard]] std::vector<HostParameterDescription> hostParameterList();
}
