#include "xplorer/settings/AllUsersSettings.hpp"

#include "xpl/util/EnumUtils.hpp"

#include <cstdint>

namespace xplorer::settings
{
    using namespace xplorer::model;

    namespace
    {
        // .NET Color.FromArgb(102, 181, 227).ToArgb() — opaque light blue.
        constexpr auto DEFAULT_KNOB_COLOR = static_cast<std::int32_t>(0xFF66B5E3);

        const std::vector<std::string> DEFAULT_AUTOMATION_TABLE{
#include "DefaultAutomationTable.inc"
        };
    }

    AllUsersSettings::RandomizerConfiguration defaultRandomizerConfiguration()
    {
        using enum EnumRandomVCO2;
        using enum EnumRandomModMatrix;
        // Reference GetRandomizerConfigurationDefault: randomize everything.
        AllUsersSettings::RandomizerConfiguration config;
        config.vcoFreq = EnumRandomVCOFreq::Free;
        config.vcoDetune = EnumRandomVCODetune::Free;
        config.vco2FmNoiseSync = static_cast<EnumRandomVCO2>(
            static_cast<int>(xpl::util::toUnderlying(EnableFM))
            | static_cast<int>(xpl::util::toUnderlying(EnableNoise))
            | static_cast<int>(xpl::util::toUnderlying(EnableSync)));
        config.vca2Env = EnumRandomVCAEnv::Free;
        config.modulationMatrix = static_cast<EnumRandomModMatrix>(
            static_cast<int>(xpl::util::toUnderlying(EnableAmount))
            | static_cast<int>(xpl::util::toUnderlying(EnableSourcesAndDestinations))
            | static_cast<int>(xpl::util::toUnderlying(EnableQuantize)));
        return config;
    }

    AllUsersSettings defaultAllUsersSettings()
    {
        AllUsersSettings settings;

        settings.midiConfig.editingProgramNumber = constants::SINGLE_TONES_MAX_COUNT - 1;
        settings.midiConfig.midiChannel = 1;
        settings.midiConfig.synthTypeIsMatrix12 = false;
        settings.midiConfig.sysexTransmitDelay = 30;
        settings.midiConfig.smartAllNotesOff = true;
        settings.midiConfig.automationTable = DEFAULT_AUTOMATION_TABLE;

        settings.uiConfig.knobLedBorderColor = DEFAULT_KNOB_COLOR;

        settings.randomizerConfig = defaultRandomizerConfiguration();
        return settings;
    }

    // Value by value: two products can change two values of one section.
    // [RQ-VST-038, ADR-VST-002 (DEC-VST-020)]
    void applyChanges(AllUsersSettings& target, const AllUsersSettings& before, const AllUsersSettings& after)
    {
        const auto apply = [&](auto section, auto... values)
        {
            const auto applyOne = [&](auto value)
            {
                if ((before.*section).*value != (after.*section).*value)
                {
                    (target.*section).*value = (after.*section).*value;
                }
            };
            (applyOne(values), ...);
        };
        using Midi = AllUsersSettings::MidiConfiguration;
        using Randomizer = AllUsersSettings::RandomizerConfiguration;
        using Logging = AllUsersSettings::LoggingConfiguration;
        apply(&AllUsersSettings::midiConfig, &Midi::automationInputDeviceName, &Midi::synthInputDeviceName,
              &Midi::synthOutputDeviceName, &Midi::sysexTransmitDelay, &Midi::midiChannel, &Midi::editingProgramNumber,
              &Midi::defaultMultiPatchNumber, &Midi::multiEditDelay, &Midi::multiVoiceDelay, &Midi::multiModeDelay,
              &Midi::smartAllNotesOff, &Midi::synthTypeIsMatrix12, &Midi::automationTable);
        apply(&AllUsersSettings::uiConfig, &AllUsersSettings::UiConfiguration::knobLedBorderColor);
        apply(&AllUsersSettings::randomizerConfig, &Randomizer::vco2FmNoiseSync, &Randomizer::vcoFreq,
              &Randomizer::vcoDetune, &Randomizer::vca2Env, &Randomizer::modulationMatrix);
        apply(&AllUsersSettings::loggingConfig, &Logging::severityLevel, &Logging::midiDomainEnabled,
              &Logging::controllerDomainEnabled, &Logging::uiDomainEnabled, &Logging::logDirectoryOverride);
        for (std::size_t i = 0; i < AllUsersSettings::UiConfiguration::BLOCK_COLOUR_COUNT; ++i)
        {
            if (before.uiConfig.blockColours[i] != after.uiConfig.blockColours[i])
            {
                target.uiConfig.blockColours[i] = after.uiConfig.blockColours[i];
            }
        }
    }
}
