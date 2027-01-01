#include <catch2/catch_test_macros.hpp>

#include "xplorer/app/ProjectSettingsService.hpp"

// [RQ-VST-010, RQ-VST-012, RQ-VST-020, RQ-VST-021, ADR-VST-001 (DEC-VST-010)]

using namespace xplorer;

namespace
{
    /// The settings file of the user, shared by whoever opens it.
    class SharedFile final : public settings::ISettingsService
    {
    public:
        explicit SharedFile(settings::AllUsersSettings& content) : _content(content) {}
        [[nodiscard]] const settings::AllUsersSettings& allUsersSettings() override { return _content; }
        void saveSettings(const settings::AllUsersSettings& settings) override { _content = settings; }
        void resetSettings() override { _content = settings::defaultAllUsersSettings(); }

    private:
        settings::AllUsersSettings& _content;
    };
}

SCENARIO("A plugin shares the preferences of the application but not its ports", "[RQ-VST-010][RQ-VST-021]")
{
    GIVEN("the settings of an application and two plugins")
    {
        constexpr int USER_COLOUR = 0x123456;
        constexpr int NEW_COLOUR = 0x654321;
        auto file = settings::defaultAllUsersSettings();
        file.midiConfig.synthOutputDeviceName = "Port of the application";
        file.uiConfig.knobLedBorderColor = USER_COLOUR;
        const auto open = [&file] { return std::make_unique<SharedFile>(file); };
        app::ProjectSettingsService first(open);
        app::ProjectSettingsService second(open);

        THEN("a new plugin has the colours of the user and no port")
        {
            CHECK(first.allUsersSettings().uiConfig.knobLedBorderColor == USER_COLOUR);
            CHECK(first.allUsersSettings().midiConfig.synthOutputDeviceName.empty());
        }

        WHEN("the first plugin changes its port and a colour")
        {
            auto chosen = first.allUsersSettings();
            chosen.midiConfig.synthOutputDeviceName = "Port of the plugin";
            chosen.midiConfig.automationInputDeviceName = "Keyboard";
            chosen.midiConfig.automationTable = {"VCF_FREQ;74"};
            chosen.uiConfig.knobLedBorderColor = NEW_COLOUR;
            first.saveSettings(chosen);

            THEN("its port is its own, the colour is that of the user, and no controller is kept")
            {
                CHECK(first.allUsersSettings().midiConfig.synthOutputDeviceName == "Port of the plugin");
                CHECK(second.allUsersSettings().midiConfig.synthOutputDeviceName.empty());
                CHECK(file.midiConfig.synthOutputDeviceName == "Port of the application");
                CHECK(file.uiConfig.knobLedBorderColor == NEW_COLOUR);
                CHECK(first.allUsersSettings().midiConfig.automationInputDeviceName.empty());
                CHECK(first.allUsersSettings().midiConfig.automationTable.empty());
            }
        }
    }
}

SCENARIO("Each plugin writes only the preferences it has changed", "[RQ-VST-038]")
{
    GIVEN("two plugins open on the preferences of the user")
    {
        constexpr int NEW_COLOUR = 0x654321;
        constexpr int BLOCK_COLOUR = 0x112233;
        constexpr int LOG_LEVEL = 3;
        auto file = settings::defaultAllUsersSettings();
        file.midiConfig.synthOutputDeviceName = "Port of the application";
        const auto open = [&file] { return std::make_unique<SharedFile>(file); };
        app::ProjectSettingsService first(open);
        app::ProjectSettingsService second(open);

        WHEN("each changes other values of the same sections")
        {
            auto ofFirst = first.allUsersSettings();
            ofFirst.uiConfig.knobLedBorderColor = NEW_COLOUR;
            ofFirst.loggingConfig.severityLevel = LOG_LEVEL;
            ofFirst.randomizerConfig.vcoFreq = model::EnumRandomVCOFreq::Octave;
            first.saveSettings(ofFirst);
            auto ofSecond = second.allUsersSettings();
            ofSecond.uiConfig.blockColours[1] = BLOCK_COLOUR;
            ofSecond.loggingConfig.midiDomainEnabled = false;
            ofSecond.randomizerConfig.vca2Env = model::EnumRandomVCAEnv::Percusive;
            second.saveSettings(ofSecond);

            THEN("the preferences hold the changes of both")
            {
                CHECK(file.uiConfig.knobLedBorderColor == NEW_COLOUR);
                CHECK(file.uiConfig.blockColours[1] == BLOCK_COLOUR);
                CHECK(file.loggingConfig.severityLevel == LOG_LEVEL);
                CHECK_FALSE(file.loggingConfig.midiDomainEnabled);
                CHECK(file.randomizerConfig.vcoFreq == model::EnumRandomVCOFreq::Octave);
                CHECK(file.randomizerConfig.vca2Env == model::EnumRandomVCAEnv::Percusive);
            }
        }
        WHEN("one goes back to the defaults after a change of the other")
        {
            auto ofFirst = first.allUsersSettings();
            ofFirst.uiConfig.knobLedBorderColor = NEW_COLOUR;
            first.saveSettings(ofFirst);
            second.resetSettings();

            THEN("all the preferences are the defaults, and the port of the application stays")
            {
                CHECK(file.uiConfig == settings::defaultAllUsersSettings().uiConfig);
                CHECK(file.midiConfig.synthOutputDeviceName == "Port of the application");
            }
        }
    }
}
