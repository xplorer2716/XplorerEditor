#include <catch2/catch_test_macros.hpp>

#include "xplorer/settings/SettingsService.hpp"

#include <cstdint>
#include <filesystem>
#include <fstream>

using namespace xplorer::settings;
using namespace xplorer::model;

namespace
{
    std::filesystem::path freshTempDir(const char* name)
    {
        const auto dir = std::filesystem::temp_directory_path() / name;
        std::filesystem::remove_all(dir);
        std::filesystem::create_directories(dir);
        return dir;
    }
}

SCENARIO("Defaults match the reference values", "[RQ-SET-002][RQ-SET-003][RQ-SET-004]")
{
    GIVEN("the default settings")
    {
        const auto settings = defaultAllUsersSettings();

        THEN("MIDI defaults are the reference ones")
        {
            CHECK(settings.midiConfig.sysexTransmitDelay == 30);
            CHECK(settings.midiConfig.midiChannel == 1);
            CHECK(settings.midiConfig.editingProgramNumber == 99);
            CHECK(settings.midiConfig.smartAllNotesOff);
            CHECK_FALSE(settings.midiConfig.synthTypeIsMatrix12);
            CHECK(settings.midiConfig.automationTable.size() == 187);
            CHECK(settings.midiConfig.automationTable.front() == "VCO1_FREQ;128");
            CHECK(settings.midiConfig.automationTable.back() == "RAMP_4_TRIG_GATED;128");
        }

        THEN("UI and randomizer defaults are the reference ones")
        {
            CHECK(settings.uiConfig.knobLedBorderColor == static_cast<std::int32_t>(0xFF66B5E3));
            CHECK(static_cast<int>(settings.randomizerConfig.vco2FmNoiseSync) == 7);
            CHECK(settings.randomizerConfig.vcoFreq == EnumRandomVCOFreq::Free);
            CHECK(static_cast<int>(settings.randomizerConfig.modulationMatrix) == 7);
        }
    }
}

SCENARIO("Missing or corrupted files fall back to persisted defaults", "[RQ-SET-001][RQ-SET-004]")
{
    GIVEN("an empty settings directory")
    {
        const auto dir = freshTempDir("xpl_settings_empty");
        XmlSettingsService service(dir.string());

        WHEN("settings are accessed")
        {
            const auto& settings = service.allUsersSettings();

            THEN("defaults are returned and the file now exists")
            {
                CHECK(settings.midiConfig.sysexTransmitDelay == 30);
                CHECK(std::filesystem::exists(service.settingsFilePath()));
            }
        }
    }

    GIVEN("a corrupted settings file")
    {
        const auto dir = freshTempDir("xpl_settings_corrupt");
        std::ofstream(dir / XmlSettingsService::SETTINGS_FILE_NAME) << "not xml at all <<<";
        XmlSettingsService service(dir.string());

        THEN("defaults are returned")
        {
            CHECK(service.allUsersSettings().midiConfig.midiChannel == 1);
        }
    }
}

SCENARIO("A non-writable preferred directory falls back to the per-user one",
         "[RQ-SET-001][ADR-SET-001]")
{
    GIVEN("a preferred directory blocked by a file in its path, and a writable fallback")
    {
        const auto root = freshTempDir("xpl_settings_fallback");
        const auto blocker = root / "blocker";
        std::ofstream(blocker) << "not a directory";
        // mkdir() fails under a non-directory path component regardless of
        // privilege level, so this reproduces the /opt (Linux) and /Library
        // (macOS) permission failure deterministically, including when the
        // test itself runs as root. [ADR-SET-001]
        const auto preferred = (blocker / "Xplorer" / "Xplorer").string();
        const auto fallback = freshTempDir("xpl_settings_fallback_user");

        WHEN("the service is constructed with both directories")
        {
            XmlSettingsService service(preferred, fallback.string());

            THEN("settings load with defaults and persist under the fallback directory")
            {
                CHECK(service.allUsersSettings().midiConfig.sysexTransmitDelay == 30);
                const auto path = service.settingsFilePath();
                CHECK(path.rfind(fallback.string(), 0) == 0);
                CHECK(std::filesystem::exists(path));
            }
        }
    }
}

SCENARIO("Both the preferred and the fallback directories are unwritable", "[RQ-SET-004][ADR-SET-001]")
{
    GIVEN("two candidate directories that both cannot be created")
    {
        const auto root = freshTempDir("xpl_settings_both_blocked");
        const auto blocker1 = root / "blocker1";
        std::ofstream(blocker1) << "x";
        const auto blocker2 = root / "blocker2";
        std::ofstream(blocker2) << "x";
        const auto preferred = (blocker1 / "Xplorer").string();
        const auto fallback = (blocker2 / "Xplorer").string();

        WHEN("settings are accessed")
        {
            XmlSettingsService service(preferred, fallback);

            THEN("in-memory defaults are returned instead of dereferencing an empty cache")
            {
                CHECK(service.allUsersSettings().midiConfig.sysexTransmitDelay == 30);
                CHECK(service.allUsersSettings().uiConfig.knobLedBorderColor
                      == static_cast<std::int32_t>(0xFF66B5E3));
            }
        }
    }
}

SCENARIO("Settings round-trip through the XML file", "[RQ-SET-001][RQ-SET-002]")
{
    GIVEN("modified settings saved to disk")
    {
        const auto dir = freshTempDir("xpl_settings_roundtrip");
        {
            XmlSettingsService service(dir.string());
            auto settings = service.allUsersSettings();
            settings.midiConfig.synthInputDeviceName = "MIDI <In> & \"Out\"";
            settings.midiConfig.sysexTransmitDelay = 55;
            settings.midiConfig.synthTypeIsMatrix12 = true;
            settings.midiConfig.automationTable = {"VCF_FREQ;74"};
            settings.randomizerConfig.vca2Env = EnumRandomVCAEnv::Percusive;
            service.saveSettings(settings);
        }

        WHEN("a new service instance reads the same directory")
        {
            XmlSettingsService service(dir.string());
            const auto& settings = service.allUsersSettings();

            THEN("all values persisted, XML-escaped characters included")
            {
                CHECK(settings.midiConfig.synthInputDeviceName == "MIDI <In> & \"Out\"");
                CHECK(settings.midiConfig.sysexTransmitDelay == 55);
                CHECK(settings.midiConfig.synthTypeIsMatrix12);
                CHECK(settings.midiConfig.automationTable == std::vector<std::string>{"VCF_FREQ;74"});
                CHECK(settings.randomizerConfig.vca2Env == EnumRandomVCAEnv::Percusive);
            }
        }

        WHEN("reset is requested")
        {
            XmlSettingsService service(dir.string());
            service.resetSettings();

            THEN("defaults are back")
            {
                CHECK(service.allUsersSettings().midiConfig.sysexTransmitDelay == 30);
            }
        }
    }
}

SCENARIO("The settings of the multi mode are kept, and have defaults for an older file", "[RQ-MLT-020][RQ-MLT-022]")
{
    GIVEN("settings saved with other values than the defaults")
    {
        const auto dir = freshTempDir("xpl_settings_multi");
        {
            XmlSettingsService service(dir.string());
            auto settings = service.allUsersSettings();
            settings.midiConfig.defaultMultiPatchNumber = 12;
            settings.midiConfig.multiEditDelay = 60;
            settings.midiConfig.multiVoiceDelay = 120;
            settings.midiConfig.multiModeDelay = 300;
            service.saveSettings(settings);
        }

        WHEN("the file is read again")
        {
            XmlSettingsService service(dir.string());
            const auto& midi = service.allUsersSettings().midiConfig;

            THEN("the values are back")
            {
                CHECK(midi.defaultMultiPatchNumber == 12);
                CHECK(midi.multiEditDelay == 60);
                CHECK(midi.multiVoiceDelay == 120);
                CHECK(midi.multiModeDelay == 300);
            }
        }
    }

    GIVEN("a file of a version without multi mode")
    {
        const auto dir = freshTempDir("xpl_settings_before_multi");
        std::ofstream(dir / XmlSettingsService::SETTINGS_FILE_NAME) <<
            R"(<?xml version="1.0" encoding="utf-8"?>
<AllUsersSettings>
  <MidiConfig><SysexTransmitDelay>45</SysexTransmitDelay><EditingProgramNumber>7</EditingProgramNumber></MidiConfig>
  <UiConfig/>
  <RandomizerConfig/>
</AllUsersSettings>)";
        XmlSettingsService service(dir.string());
        const auto& midi = service.allUsersSettings().midiConfig;

        THEN("the number is 0, the delays are the measured ones, and the rest is as written")
        {
            CHECK(midi.defaultMultiPatchNumber == 0);
            CHECK(midi.multiEditDelay == 50);
            CHECK(midi.multiVoiceDelay == 100);
            CHECK(midi.multiModeDelay == 250);
            CHECK(midi.sysexTransmitDelay == 45);
            CHECK(midi.editingProgramNumber == 7);
        }
    }

    GIVEN("one value changed by this program, another one in the file meanwhile")
    {
        auto inFile = defaultAllUsersSettings();
        const auto before = inFile;
        auto after = before;
        after.midiConfig.multiModeDelay = 400;
        inFile.midiConfig.defaultMultiPatchNumber = 5;

        WHEN("the changes are applied")
        {
            applyChanges(inFile, before, after);
            THEN("both are kept")
            {
                CHECK(inFile.midiConfig.multiModeDelay == 400);
                CHECK(inFile.midiConfig.defaultMultiPatchNumber == 5);
            }
        }
    }
}

SCENARIO("A .NET XmlSerializer file imports unchanged", "[RQ-SET-006]")
{
    GIVEN("a settings file as the reference application writes it")
    {
        const auto dir = freshTempDir("xpl_settings_dotnet");
        std::ofstream(dir / XmlSettingsService::SETTINGS_FILE_NAME) <<
            R"(<?xml version="1.0" encoding="utf-8"?>
<AllUsersSettings xmlns:xsi="http://www.w3.org/2001/XMLSchema-instance" xmlns:xsd="http://www.w3.org/2001/XMLSchema">
  <MidiConfig>
    <AutomationInputDeviceName>LoopBe Internal MIDI</AutomationInputDeviceName>
    <SynthInputDeviceName>MIDISPORT 2x2 A</SynthInputDeviceName>
    <SynthOutputDeviceName>MIDISPORT 2x2 Out A</SynthOutputDeviceName>
    <SysexTransmitDelay>30</SysexTransmitDelay>
    <MidiChannel>1</MidiChannel>
    <EditingProgramNumber>99</EditingProgramNumber>
    <SmartAllNotesOff>true</SmartAllNotesOff>
    <SynthTypeIsMatrix12>false</SynthTypeIsMatrix12>
    <AutomationTable>
      <string>VCO1_FREQ;128</string>
      <string>VCF_FREQ;74</string>
    </AutomationTable>
  </MidiConfig>
  <UiConfig>
    <KnobLedBorderColor>-10111517</KnobLedBorderColor>
    <KnobMovementIsLinear>true</KnobMovementIsLinear>
    <KnobStyleIsStandard>false</KnobStyleIsStandard>
  </UiConfig>
  <RandomizerConfig>
    <VCO2FmNoiseSync>EnableFM EnableNoise EnableSync</VCO2FmNoiseSync>
    <VCOFreq>Octave</VCOFreq>
    <VCODetune>Analog</VCODetune>
    <VCA2Env>Free</VCA2Env>
    <ModulationMatrix>EnableAmount EnableQuantize</ModulationMatrix>
  </RandomizerConfig>
</AllUsersSettings>)";

        WHEN("the C++ service loads it")
        {
            XmlSettingsService service(dir.string());
            const auto& settings = service.allUsersSettings();

            THEN("every value imports")
            {
                CHECK(settings.midiConfig.automationInputDeviceName == "LoopBe Internal MIDI");
                CHECK(settings.midiConfig.synthInputDeviceName == "MIDISPORT 2x2 A");
                CHECK(settings.midiConfig.synthOutputDeviceName == "MIDISPORT 2x2 Out A");
                CHECK(settings.midiConfig.automationTable.size() == 2);
                CHECK(settings.uiConfig.knobLedBorderColor == -10111517);
                CHECK(settings.randomizerConfig.vcoFreq == EnumRandomVCOFreq::Octave);
                CHECK(settings.randomizerConfig.vcoDetune == EnumRandomVCODetune::Analog);
                CHECK(static_cast<int>(settings.randomizerConfig.modulationMatrix) == 5);
            }

            THEN("logging defaults apply -- the reference file predates that section")
            {
                CHECK(settings.loggingConfig.severityLevel == 0);
                CHECK(settings.loggingConfig.midiDomainEnabled);
                CHECK(settings.loggingConfig.controllerDomainEnabled);
                CHECK(settings.loggingConfig.uiDomainEnabled);
                CHECK(settings.loggingConfig.logDirectoryOverride.empty());
            }
        }
    }
}

SCENARIO("Logging configuration persists independently of the other sections", "[RQ-SET-008]")
{
    GIVEN("a settings file with no LoggingConfig section")
    {
        const auto dir = freshTempDir("xpl_settings_logging_absent");
        XmlSettingsService service(dir.string());

        WHEN("settings are accessed")
        {
            const auto& settings = service.allUsersSettings();

            THEN("severity is Off, every domain is enabled, and there is no directory override")
            {
                CHECK(settings.loggingConfig.severityLevel == 0);
                CHECK(settings.loggingConfig.midiDomainEnabled);
                CHECK(settings.loggingConfig.controllerDomainEnabled);
                CHECK(settings.loggingConfig.uiDomainEnabled);
                CHECK(settings.loggingConfig.logDirectoryOverride.empty());
            }
        }
    }

    GIVEN("non-default logging configuration saved to disk")
    {
        const auto dir = freshTempDir("xpl_settings_logging_roundtrip");
        {
            XmlSettingsService service(dir.string());
            auto settings = service.allUsersSettings();
            settings.loggingConfig.severityLevel = 3; // Info
            settings.loggingConfig.midiDomainEnabled = false;
            settings.loggingConfig.controllerDomainEnabled = true;
            settings.loggingConfig.uiDomainEnabled = false;
            settings.loggingConfig.logDirectoryOverride = "/custom/log/dir";
            service.saveSettings(settings);
        }

        WHEN("a new service instance reads the same directory")
        {
            XmlSettingsService service(dir.string());
            const auto& settings = service.allUsersSettings();

            THEN("every logging field round-trips exactly")
            {
                CHECK(settings.loggingConfig.severityLevel == 3);
                CHECK_FALSE(settings.loggingConfig.midiDomainEnabled);
                CHECK(settings.loggingConfig.controllerDomainEnabled);
                CHECK_FALSE(settings.loggingConfig.uiDomainEnabled);
                CHECK(settings.loggingConfig.logDirectoryOverride == "/custom/log/dir");
            }
        }

        WHEN("reset is requested")
        {
            XmlSettingsService service(dir.string());
            service.resetSettings();

            THEN("the logging section reads back as the defaults, not the customised values")
            {
                const auto& settings = service.allUsersSettings();
                CHECK(settings.loggingConfig.severityLevel == 0);
                CHECK(settings.loggingConfig.midiDomainEnabled);
                CHECK(settings.loggingConfig.controllerDomainEnabled);
                CHECK(settings.loggingConfig.uiDomainEnabled);
                CHECK(settings.loggingConfig.logDirectoryOverride.empty());
            }
        }
    }
}

SCENARIO("The application keeps the preferences changed by a plugin", "[RQ-VST-038]")
{
    GIVEN("the application and a plugin open on the same file")
    {
        constexpr int NEW_COLOUR = 0x654321;
        const auto dir = freshTempDir("xpl_settings_shared");
        XmlSettingsService application(dir.string());
        XmlSettingsService plugin(dir.string());
        auto ofApplication = application.allUsersSettings();
        auto ofPlugin = plugin.allUsersSettings();

        WHEN("the plugin changes a colour, then the application its port")
        {
            ofPlugin.uiConfig.knobLedBorderColor = NEW_COLOUR;
            plugin.saveSettings(ofPlugin);
            ofApplication.midiConfig.synthOutputDeviceName = "Port";
            application.saveSettings(ofApplication);

            THEN("the file holds both, and the application sees what it saved")
            {
                XmlSettingsService next(dir.string());
                CHECK(next.allUsersSettings().uiConfig.knobLedBorderColor == NEW_COLOUR);
                CHECK(next.allUsersSettings().midiConfig.synthOutputDeviceName == "Port");
                CHECK(application.allUsersSettings().uiConfig.knobLedBorderColor
                      == ofApplication.uiConfig.knobLedBorderColor);
            }
        }
        WHEN("the file has gone when the application saves")
        {
            std::filesystem::remove(application.settingsFilePath());
            ofApplication.midiConfig.synthOutputDeviceName = "Port";
            application.saveSettings(ofApplication);

            THEN("it is written whole")
            {
                XmlSettingsService next(dir.string());
                CHECK(next.allUsersSettings().midiConfig.synthOutputDeviceName == "Port");
                CHECK(next.allUsersSettings().midiConfig.sysexTransmitDelay == 30);
            }
        }
    }
}
