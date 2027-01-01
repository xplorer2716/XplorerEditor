#include <catch2/catch_test_macros.hpp>

#include "../support/MultiWindow.hpp"

#include "xplorer/app/ControlTable.hpp"

using namespace xplorer;
using testing::MultiWindow;

namespace
{
    bool isShown(MultiWindow& f, const juce::String& shown, const juce::String& other)
    {
        return f.tab(shown).getToggleState() && !f.tab(other).getToggleState();
    }
}

SCENARIO("A tab shows its mode and puts the Xpander in it", "[RQ-MLT-001][DEC-MLT-011]")
{
    GIVEN("the application that starts")
    {
        MultiWindow f;
        THEN("the SINGLE tab is selected") { CHECK(isShown(f, "SINGLE", "MULTI")); }

        WHEN("the MULTI tab is selected")
        {
            f.tab("MULTI").onClick();
            const auto sent = f.deliver();

            THEN("it is shown, one MULTI message was sent, and the Xpander is in multi mode")
            {
                CHECK(isShown(f, "MULTI", "SINGLE"));
                CHECK(MultiWindow::countOf(sent, MultiWindow::modeButton(MultiWindow::MULTI)) == 1);
                CHECK(f.xpander.isMulti());
            }
            AND_WHEN("it is selected again")
            {
                f.tab("MULTI").onClick();
                THEN("nothing is sent") { CHECK(f.deliver().empty()); }
            }
            AND_WHEN("the SINGLE tab is selected")
            {
                f.tab("SINGLE").onClick();
                f.deliver();
                THEN("it is shown and the Xpander is in single mode")
                {
                    CHECK(isShown(f, "SINGLE", "MULTI"));
                    CHECK_FALSE(f.xpander.isMulti());
                }
            }
        }
    }
}

SCENARIO("The tab follows the panel of the Xpander", "[RQ-MLT-002]")
{
    GIVEN("the SINGLE tab")
    {
        MultiWindow f;
        WHEN("MULTI is pressed on the panel")
        {
            f.onPanel(MultiWindow::modeButton(MultiWindow::MULTI));
            const auto sent = f.deliver();

            THEN("the MULTI tab is selected and no mode message is sent")
            {
                CHECK(isShown(f, "MULTI", "SINGLE"));
                CHECK(MultiWindow::countOf(sent, MultiWindow::modeButton(MultiWindow::MULTI)) == 0);
                CHECK(MultiWindow::countOf(sent, MultiWindow::modeButton(MultiWindow::SINGLE)) == 0);
            }
            AND_WHEN("SINGLE is pressed on the panel")
            {
                f.onPanel(MultiWindow::modeButton(MultiWindow::SINGLE));
                THEN("the SINGLE tab is selected and nothing is sent")
                {
                    CHECK(isShown(f, "SINGLE", "MULTI"));
                    CHECK(f.deliver().empty());
                }
            }
        }
    }
}

SCENARIO("The multi mode is refused for a Matrix-12", "[RQ-MLT-015]")
{
    GIVEN("the type Matrix-12")
    {
        MultiWindow f(true);
        THEN("the MULTI tab is disabled and tells why")
        {
            auto& tab = f.tab("MULTI");
            CHECK_FALSE(tab.isEnabled());
            CHECK(tab.getTooltip() == "Multi patches are available for the Xpander only.");
        }
        WHEN("the MULTI tab is chosen all the same")
        {
            f.tab("MULTI").onClick();
            THEN("nothing is sent and the SINGLE tab stays")
            {
                CHECK(f.deliver().empty());
                CHECK(isShown(f, "SINGLE", "MULTI"));
            }
        }
    }
    GIVEN("the MULTI tab of an Xpander")
    {
        MultiWindow f;
        f.chooseMulti();
        CHECK(f.tab("MULTI").getTooltip().isEmpty());

        WHEN("the type becomes Matrix-12")
        {
            auto chosen = f.session.settingsService().allUsersSettings();
            chosen.midiConfig.synthTypeIsMatrix12 = true;
            f.session.settingsService().saveSettings(chosen);
            f.session.applySettings();

            THEN("the SINGLE tab is selected, and the other one is disabled")
            {
                CHECK(isShown(f, "SINGLE", "MULTI"));
                CHECK_FALSE(f.tab("MULTI").isEnabled());
            }
            AND_WHEN("it becomes an Xpander again, and the MULTI tab is selected")
            {
                chosen.midiConfig.synthTypeIsMatrix12 = false;
                f.session.settingsService().saveSettings(chosen);
                f.session.applySettings();
                f.chooseMulti();
                THEN("the Xpander plays its multi patch, without comparing it")
                {
                    CHECK(isShown(f, "MULTI", "SINGLE"));
                    CHECK(f.xpander.isMulti());
                    CHECK_FALSE(f.xpander.isComparing());
                }
            }
        }
    }
}

SCENARIO("The tabs are under the canvas, at its scale", "[RQ-MLT-001][RQ-SCL-001][DEC-MLT-012]")
{
    GIVEN("the window at each scale")
    {
        MultiWindow f;
        for (const float scale : app::WINDOW_SCALE_PRESETS)
        {
            const auto size = app::windowSizeForScale(scale);
            f.window.setSize(size.width, size.height);
            auto* tabs = f.tab("MULTI").getParentComponent();
            const auto place = f.window.getLocalArea(tabs, tabs->getLocalBounds());

            THEN("they go from the left to the right edge, down to the bottom, at " + std::to_string(scale))
            {
                CHECK(std::abs(place.getX()) <= 1);
                CHECK(std::abs(place.getRight() - size.width) <= 1);
                CHECK(std::abs(place.getBottom() - size.height) <= 1);
            }
        }
    }
}
