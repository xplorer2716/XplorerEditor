#pragma once

// Builds the session of the standalone application: settings file of the
// computer, diagnostic log, system MIDI ports. [RQ-VST-002, ADR-VST-001 (DEC-VST-001)]

#include "xplorer/app/Session.hpp"

#include <memory>
#include <string>

namespace xplorer::app
{
    /// Name and version of the build, as shown by the About dialog.
    [[nodiscard]] std::string productNameAndVersion();

    [[nodiscard]] std::unique_ptr<Session> makeApplicationSession();
}
