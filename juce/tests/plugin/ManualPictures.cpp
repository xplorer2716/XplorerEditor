#include <catch2/catch_test_macros.hpp>

#include "MainComponent.hpp"
#include "PluginFixture.hpp"
#include "SettingsDialog.hpp"

// Pictures of the user manual, drawn by the windows themselves. Hidden: run by
// hand after a change of these windows, from the root of the project, with
//   xpl_tests_plugin "[manual-pictures]"
// and XPL_MANUAL_PICTURES set to the folder docs/manual/images.
// [RQ-DOC-001, ADR-DOC-001 (DEC-DOC-001)]

using namespace xplorer;

namespace
{
    constexpr auto SYNTH_PORT_OUT = "MIDISPORT 2x4 Out A";
    constexpr auto SYNTH_PORT_IN = "MIDISPORT 2x4 In A";
    constexpr auto KEYBOARD_PORT = "Keystation 61";
    constexpr float SCALE = 2.0F;

    void draw(juce::Component& component, juce::Rectangle<int> area, const juce::String& name)
    {
        const juce::File folder(juce::SystemStats::getEnvironmentVariable("XPL_MANUAL_PICTURES", {}));
        REQUIRE(folder.isDirectory());
        const auto file = folder.getChildFile(name);
        file.deleteFile(); // a stream adds to a file
        juce::FileOutputStream stream(file);
        REQUIRE(juce::PNGImageFormat().writeImageToStream(component.createComponentSnapshot(area, true, SCALE), stream));
    }

    void drawOtherPages(juce::DialogWindow& dialog)
    {
        struct Page
        {
            int index;
            int height;
            const char* name;
        };
        for (auto* child : dialog.getContentComponent()->getChildren())
        {
            if (auto* tabs = dynamic_cast<juce::TabbedComponent*>(child))
            {
                for (const auto& page : {Page{1, 345, "settings-colours.png"}, Page{2, 265, "settings-randomizer.png"}})
                {
                    tabs->setCurrentTabIndex(page.index);
                    draw(dialog, dialog.getLocalBounds().withHeight(page.height), page.name);
                }
            }
        }
    }

    std::unique_ptr<app::Session> sessionOf(app::Product product)
    {
        auto ports = std::make_unique<common::midi::MockMidiBackend>();
        ports->addOutputDevice(SYNTH_PORT_OUT);
        ports->addInputDevice(SYNTH_PORT_IN);
        ports->addInputDevice(KEYBOARD_PORT);
        auto service = std::make_unique<settings::InMemorySettingsService>();
        auto chosen = service->allUsersSettings();
        chosen.midiConfig.synthOutputDeviceName = SYNTH_PORT_OUT;
        chosen.midiConfig.synthInputDeviceName = SYNTH_PORT_IN;
        chosen.midiConfig.automationInputDeviceName = KEYBOARD_PORT;
        service->saveSettings(chosen);
        return std::make_unique<app::Session>(std::move(ports), std::move(service),
                                              std::make_shared<testing::MessageLoop>(), "TEST", product);
    }
}

TEST_CASE("Pictures of the user manual", "[.][manual-pictures][RQ-DOC-001]")
{
    const juce::ScopedJuceInitialiser_GUI juceInit;
    for (const auto product : {app::Product::Application, app::Product::Plugin})
    {
        const auto session = sessionOf(product);
        app::MainComponent window(*session);
        const juce::String suffix = product == app::Product::Plugin ? "plugin.png" : "application.png";

        const std::unique_ptr<juce::DialogWindow> dialog(app::showSettingsDialog(*session, {}, {}));
        // The window of the plugin has nothing under its few settings.
        constexpr int PLUGIN_SETTINGS_HEIGHT = 220;
        const auto area = dialog->getLocalBounds();
        draw(*dialog, product == app::Product::Plugin ? area.withHeight(PLUGIN_SETTINGS_HEIGHT) : area, "settings-" + suffix);
        if (product == app::Product::Application)
        {
            drawOtherPages(*dialog);
        }

        juce::Rectangle<int> buttons;
        for (auto* child : window.getChildren())
        {
            if (child->getName().startsWith("bt"))
            {
                buttons = buttons.isEmpty() ? child->getBounds() : buttons.getUnion(child->getBounds());
            }
        }
        constexpr int MARGIN = 20;
        constexpr int DISPLAY_HEIGHT = 120;
        draw(window, buttons.expanded(MARGIN, MARGIN / 2).withTop(buttons.getY() - DISPLAY_HEIGHT), "buttons-" + suffix);
    }
}
