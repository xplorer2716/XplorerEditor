#pragma once

// Builds the session of each product over the system MIDI ports, the settings
// file of the computer and the diagnostic log.
// [RQ-VST-002, RQ-VST-021, ADR-VST-001 (DEC-VST-001, DEC-VST-010, DEC-VST-011)]

#include "xplorer/app/Session.hpp"

#include <memory>
#include <string>

namespace xplorer::app
{
    /// Name and version of the build, as shown by the About dialog.
    [[nodiscard]] std::string productNameAndVersion();

    /// The log of the process, closed with its last owner: a host can hold
    /// several plugins. [RQ-VST-022, ADR-VST-001 (DEC-VST-011)]
    class ProcessLog
    {
    public:
        ProcessLog();
        ~ProcessLog();
        ProcessLog(const ProcessLog&) = delete;
        ProcessLog& operator=(const ProcessLog&) = delete;
    };

    [[nodiscard]] std::unique_ptr<Session> makeApplicationSession();
    /// Its MIDI settings are those of the project; the others are shared with
    /// the application. [RQ-VST-010, RQ-VST-021]
    [[nodiscard]] std::unique_ptr<Session> makePluginSession();
}
