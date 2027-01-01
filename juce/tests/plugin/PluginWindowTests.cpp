#include <catch2/catch_test_macros.hpp>

#include "PluginFixture.hpp"
#include "SettingsDialog.hpp"
#include "XplorerLookAndFeel.hpp"
#include "xplorer/app/ControlTable.hpp"

#include <algorithm>
#include <array>
#include <cstdlib>

// The window of the plugin.
// [RQ-VST-018, RQ-VST-019, RQ-VST-020, RQ-VST-022, ADR-VST-001 (DEC-VST-011, DEC-VST-013)]

using namespace xplorer;
using testing::SYNTH_OUT;
using Fixture = testing::PluginFixture;

namespace
{
    std::unique_ptr<juce::AudioProcessorEditor> openWindow(app::Processor& processor)
    {
        return std::unique_ptr<juce::AudioProcessorEditor>(processor.createEditor());
    }

    template <typename Kind, typename Visitor>
    void visit(juce::Component& component, const Visitor& visitor)
    {
        for (auto* child : component.getChildren())
        {
            if (auto* found = dynamic_cast<Kind*>(child))
            {
                visitor(*found);
            }
            visit<Kind>(*child, visitor);
        }
    }

    std::vector<juce::Button*> shortcutButtons(juce::Component& window)
    {
        std::vector<juce::Button*> found;
        visit<juce::Button>(window,
                            [&](juce::Button& button)
                            {
                                if (button.getName().startsWith("bt"))
                                {
                                    found.push_back(&button);
                                }
                            });
        std::ranges::sort(found, {}, &juce::Component::getX);
        return found;
    }

    bool hasText(juce::Component& component, const juce::String& text)
    {
        bool isFound = false;
        visit<juce::Label>(component, [&](const juce::Label& label) { isFound = isFound || label.getText() == text; });
        return isFound;
    }
}

SCENARIO("The plugin shows nine shortcut buttons under the display", "[RQ-VST-018]")
{
    GIVEN("the window of a plugin")
    {
        Fixture f;
        const auto window = openWindow(*f.processor);
        const auto buttons = shortcutButtons(*window);
        CHECK(window->getWidth() == app::LOGICAL_CANVAS_WIDTH);

        THEN("they are aligned, apart, and synchronize comes before the settings")
        {
            REQUIRE(buttons.size() == 9);
            for (std::size_t i = 1; i < buttons.size(); ++i)
            {
                CHECK(buttons[i]->getX() - buttons[i - 1]->getX() == buttons[1]->getX() - buttons[0]->getX());
                CHECK(buttons[i]->getX() >= buttons[i - 1]->getRight());
                CHECK(buttons[i]->getY() == buttons[0]->getY());
            }
            CHECK(buttons[7]->getName() == "btSynchronize");
            CHECK(buttons[8]->getName() == "btSettings");
        }

        WHEN("the synchronize button is clicked")
        {
            buttons[7]->onClick();
            f.loop->deliverUntilIdle(f.processor->session());
            THEN("the patch is asked for")
            {
                const auto sent = f.backend->sentMessages(SYNTH_OUT);
                CHECK(std::ranges::any_of(sent, [](const auto& message)
                                          { return message.bytes().size() == 7 && message[3] == 0x00; }));
            }
        }
        // For a look at it by the owner.
        if (const auto path = juce::SystemStats::getEnvironmentVariable("XPL_PLUGIN_PICTURE", {}); path.isNotEmpty())
        {
            juce::File(path).deleteFile(); // a stream adds to a file
            juce::FileOutputStream stream{juce::File(path)};
            juce::PNGImageFormat().writeImageToStream(
                window->createComponentSnapshot(window->getLocalBounds(), true, 1.0F), stream);
        }
    }
}

SCENARIO("The window keeps its proportions and its size", "[RQ-VST-019]")
{
    GIVEN("a window made larger")
    {
        constexpr int WIDTH = 1600;
        Fixture f;
        auto window = openWindow(*f.processor);
        const double proportions = static_cast<double>(window->getWidth()) / window->getHeight();
        window->setBoundsConstrained(window->getBounds().withWidth(WIDTH).withHeight(1400));
        CHECK(std::abs(static_cast<double>(window->getWidth()) / window->getHeight() - proportions) < 0.01);
        const auto size = window->getBounds();

        WHEN("it is closed and reopened")
        {
            window.reset();
            window = openWindow(*f.processor);
            THEN("it has the same size")
            {
                CHECK(std::abs(window->getWidth() - size.getWidth()) <= 1);
                CHECK(std::abs(window->getHeight() - size.getHeight()) <= 1);
            }
        }
    }
}

SCENARIO("Closing one window leaves the look of the others", "[RQ-VST-022]")
{
    GIVEN("two plugins and their windows")
    {
        Fixture first;
        Fixture second;
        auto firstWindow = openWindow(*first.processor);
        const auto secondWindow = openWindow(*second.processor);

        WHEN("the first window and its plugin go")
        {
            firstWindow.reset();
            first.processor.reset();
            THEN("the second keeps the look of Xplorer")
            {
                CHECK(dynamic_cast<app::XplorerLookAndFeel*>(&secondWindow->getLookAndFeel()) != nullptr);
            }
        }
    }
}

SCENARIO("The settings of a plugin have neither automation input nor CC table", "[RQ-VST-020]")
{
    GIVEN("the settings window of each product")
    {
        Fixture plugin;
        auto ports = std::make_unique<common::midi::MockMidiBackend>();
        app::Session application(std::move(ports), std::make_unique<settings::InMemorySettingsService>(), nullptr, "TEST");
        const auto isShown = [](app::Session& session, const juce::String& text)
        {
            const std::unique_ptr<juce::DialogWindow> window(app::showSettingsDialog(session, {}, {}));
            return hasText(*window, text);
        };

        THEN("only the application shows them, and both choose the synth output")
        {
            for (const auto* text : {"Automation input", "MIDI automation table"})
            {
                CHECK(isShown(application, text));
                CHECK_FALSE(isShown(plugin.processor->session(), text));
            }
            CHECK(isShown(plugin.processor->session(), "Synth output"));
        }
    }
}

SCENARIO("The default patch number is chosen in the settings of the application", "[RQ-GUI-086]")
{
    constexpr auto CAPTION = "Default patch number";

    GIVEN("the settings window of an application")
    {
        constexpr std::size_t PATCH_DUMP_MIN_SIZE = 100;
        constexpr std::size_t PROGRAM_BYTE = 5;
        const juce::ScopedJuceInitialiser_GUI juceInit;
        auto ports = std::make_unique<common::midi::MockMidiBackend>();
        auto& backend = *ports;
        backend.addOutputDevice(SYNTH_OUT);
        auto service = std::make_unique<settings::InMemorySettingsService>();
        auto chosen = service->allUsersSettings();
        chosen.midiConfig.synthOutputDeviceName = SYNTH_OUT;
        chosen.midiConfig.editingProgramNumber = 12;
        service->saveSettings(chosen);
        app::Session session(std::move(ports), std::move(service), nullptr, "TEST");
        std::unique_ptr<juce::DialogWindow> window(app::showSettingsDialog(session, {}, {}));

        const auto acceptWith = [&](const juce::String& typed)
        {
            juce::TextEditor* field = nullptr;
            visit<juce::Label>(*window,
                               [&](const juce::Label& label)
                               {
                                   if (label.getText() == CAPTION)
                                   {
                                       field = dynamic_cast<juce::TextEditor*>(label.getAttachedComponent());
                                   }
                               });
            REQUIRE(field != nullptr);
            CHECK(field->getText() == "12");
            field->setText(typed);
            visit<juce::TextButton>(*window,
                                    [](juce::TextButton& button)
                                    {
                                        if (button.getButtonText() == "OK")
                                        {
                                            button.onClick();
                                        }
                                    });
            window.reset();
        };

        WHEN("41 is typed and accepted")
        {
            acceptWith("41");
            THEN("it is saved, and a random patch goes to program 41")
            {
                CHECK(session.settingsService().allUsersSettings().midiConfig.editingProgramNumber == 41);
                session.controller().randomizeTone({});
                int dumps = 0;
                for (const auto& message : backend.sentMessages(SYNTH_OUT))
                {
                    if (message.bytes().size() > PATCH_DUMP_MIN_SIZE)
                    {
                        ++dumps;
                        CHECK(message[PROGRAM_BYTE] == 41);
                    }
                }
                CHECK(dumps == 1);
            }
        }

        WHEN("the field is emptied and accepted")
        {
            acceptWith({});
            THEN("the number does not change")
            {
                CHECK(session.settingsService().allUsersSettings().midiConfig.editingProgramNumber == 12);
            }
        }
    }

    GIVEN("the settings window of a plugin")
    {
        Fixture plugin;
        const std::unique_ptr<juce::DialogWindow> window(app::showSettingsDialog(plugin.processor->session(), {}, {}));
        THEN("the field is not there") { CHECK_FALSE(hasText(*window, CAPTION)); }
    }
}

SCENARIO("The settings of the multi mode are chosen in the application", "[RQ-MLT-020][RQ-MLT-022]")
{
    constexpr std::array CAPTIONS{"Default multi patch number", "Multi edit delay (ms)", "Multi voice delay (ms)",
                                  "Multi mode delay (ms)"};

    GIVEN("the settings window of an application")
    {
        const juce::ScopedJuceInitialiser_GUI juceInit;
        auto ports = std::make_unique<common::midi::MockMidiBackend>();
        app::Session session(std::move(ports), std::make_unique<settings::InMemorySettingsService>(), nullptr, "TEST");
        std::unique_ptr<juce::DialogWindow> window(app::showSettingsDialog(session, {}, {}));

        const auto field = [&](const juce::String& caption)
        {
            juce::TextEditor* found = nullptr;
            visit<juce::Label>(*window,
                               [&](const juce::Label& label)
                               {
                                   if (label.getText() == caption)
                                   {
                                       found = dynamic_cast<juce::TextEditor*>(label.getAttachedComponent());
                                   }
                               });
            REQUIRE(found != nullptr);
            return found;
        };

        THEN("the fields show the defaults, and do not cover each other")
        {
            CHECK(field(CAPTIONS[0])->getText() == "0");
            CHECK(field(CAPTIONS[1])->getText() == "50");
            CHECK(field(CAPTIONS[2])->getText() == "100");
            CHECK(field(CAPTIONS[3])->getText() == "250");
            for (std::size_t i = 0; i < CAPTIONS.size(); ++i)
            {
                CHECK_FALSE(field(CAPTIONS[i])->getBounds().isEmpty());
                for (std::size_t j = i + 1; j < CAPTIONS.size(); ++j)
                {
                    CHECK_FALSE(field(CAPTIONS[i])->getBounds().intersects(field(CAPTIONS[j])->getBounds()));
                }
            }
        }

        WHEN("other values are accepted, one of them too small and one emptied")
        {
            field(CAPTIONS[0])->setText("41");
            field(CAPTIONS[1])->setText("5");
            field(CAPTIONS[2])->setText({});
            field(CAPTIONS[3])->setText("300");
            visit<juce::TextButton>(*window,
                                    [](juce::TextButton& button)
                                    {
                                        if (button.getButtonText() == "OK")
                                        {
                                            button.onClick();
                                        }
                                    });
            window.reset();

            THEN("they are saved, the small one brought to 20 and the emptied one kept")
            {
                const auto& midi = session.settingsService().allUsersSettings().midiConfig;
                CHECK(midi.defaultMultiPatchNumber == 41);
                CHECK(midi.multiEditDelay == 20);
                CHECK(midi.multiVoiceDelay == 100);
                CHECK(midi.multiModeDelay == 300);
            }
        }
    }

    GIVEN("the settings window of a plugin")
    {
        Fixture plugin;
        const std::unique_ptr<juce::DialogWindow> window(app::showSettingsDialog(plugin.processor->session(), {}, {}));
        THEN("the fields are not there")
        {
            for (const auto* caption : CAPTIONS)
            {
                CHECK_FALSE(hasText(*window, caption));
            }
        }
    }
}

SCENARIO("A plugin removed while its settings are open closes them", "[RQ-VST-003]")
{
    GIVEN("a plugin window with its settings open")
    {
        Fixture f;
        auto window = openWindow(*f.processor);
        shortcutButtons(*window).back()->onClick();
        const int openWindows = juce::TopLevelWindow::getNumTopLevelWindows();
        REQUIRE(openWindows >= 1);

        WHEN("the host removes the plugin")
        {
            window.reset();
            f.processor.reset();
            THEN("the dialog has gone") { CHECK(juce::TopLevelWindow::getNumTopLevelWindows() == openWindows - 1); }
        }
    }
}
