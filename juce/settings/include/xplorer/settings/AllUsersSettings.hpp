#pragma once

// Port of Xplorer.Controller.Service.Settings.AllUsersSettings. [RQ-SET-002, RQ-SET-003, RQ-SET-008, RQ-MLT-020, RQ-MLT-022]

#include "xplorer/model/XpanderConstants.hpp"

#include <array>
#include <cstddef>
#include <optional>
#include <string>
#include <vector>

namespace xplorer::settings
{
    struct AllUsersSettings
    {
        struct MidiConfiguration
        {
            std::string automationInputDeviceName;
            std::string synthInputDeviceName;
            std::string synthOutputDeviceName;
            int sysexTransmitDelay = 0;
            int midiChannel = 0;
            int editingProgramNumber = 0;
            int defaultMultiPatchNumber = 0; ///< selected at the first entry in multi mode [RQ-MLT-020]
            /// Delays of the multi mode, in ms, measured on the Xpander. Below 50
            /// between edits, a stored single patch can change. [RQ-MLT-022, FACT-MSR-088]
            static constexpr int MULTI_DELAY_MIN = 20;
            int multiEditDelay = 50;
            int multiVoiceDelay = 100;
            int multiModeDelay = 250;
            bool smartAllNotesOff = false;
            bool synthTypeIsMatrix12 = false;
            /// "PARAMETER_NAME;CC" entries; CC 128 means not assigned.
            std::vector<std::string> automationTable;
        };

        struct UiConfiguration
        {
            /// Number of user-themeable functional-block colours. Array index
            /// order is the app-side BlockId order: VCO, LAG, TRACK, VCF, ENV,
            /// LFO, RAMP, MATRIX. [RQ-SET-007, ADR-JUC-020 (DEC-JUC-039)]
            static constexpr std::size_t BLOCK_COLOUR_COUNT = 8;

            /// 32-bit ARGB, as .NET Color.ToArgb() persists it.
            int knobLedBorderColor = 0;
            /// Individually optional per-block ARGB overrides; an unset entry
            /// means "use the design-system default", so files from earlier
            /// versions and imported .NET files (RQ-SET-006) load unchanged.
            /// Reset-to-defaults CLEARS entries — defaults are never written
            /// out as literals. [RQ-SET-007, ADR-JUC-020 (DEC-JUC-039)]
            std::array<std::optional<int>, BLOCK_COLOUR_COUNT> blockColours{};
            bool operator==(const UiConfiguration&) const = default;
        };

        struct RandomizerConfiguration
        {
            model::EnumRandomVCO2 vco2FmNoiseSync{};      // [Flags]
            model::EnumRandomVCOFreq vcoFreq{};
            model::EnumRandomVCODetune vcoDetune{};
            model::EnumRandomVCAEnv vca2Env{};
            model::EnumRandomModMatrix modulationMatrix{}; // [Flags]
            bool operator==(const RandomizerConfiguration&) const = default;
        };

        /// Diagnostic-logging configuration (RQ-SET-008, ADR-FMW-001
        /// DEC-FMW-003). Stored as plain int/bool/string rather than
        /// midiapp::service::TraceLevel/LogDomain: xpl_settings has no
        /// dependency on xpl_framework, and this struct does not introduce
        /// one -- the application layer, which depends on both, converts at
        /// the one point that needs to.
        struct LoggingConfiguration
        {
            /// Mirrors TraceLevel's underlying value (0 = Off .. 4 = Verbose).
            int severityLevel = 0;
            bool midiDomainEnabled = true;
            bool controllerDomainEnabled = true;
            bool uiDomainEnabled = true;
            /// Empty means "no override": the log file is written next to
            /// the resolved settings directory (RQ-SET-001, ADR-SET-001).
            std::string logDirectoryOverride;
            bool operator==(const LoggingConfiguration&) const = default;
        };

        MidiConfiguration midiConfig;
        UiConfiguration uiConfig;
        RandomizerConfiguration randomizerConfig;
        LoggingConfiguration loggingConfig;
    };

    /// Reference defaults (DefaultAllusersSettings). [RQ-SET-004]
    [[nodiscard]] AllUsersSettings defaultAllUsersSettings();
    [[nodiscard]] AllUsersSettings::RandomizerConfiguration defaultRandomizerConfiguration();

    /// Puts into `target` the values that differ between `before` and `after`,
    /// and leaves its other ones.
    void applyChanges(AllUsersSettings& target, const AllUsersSettings& before, const AllUsersSettings& after);
}
