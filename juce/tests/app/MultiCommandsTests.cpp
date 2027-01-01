#include <catch2/catch_test_macros.hpp>

#include "../support/Clicker.hpp"
#include "../support/MultiWindow.hpp"

#include "xplorer/app/ModeCommands.hpp"

#include <map>

using namespace xplorer;
using app::MenuItem;
using model::voiceSetting;
using testing::Clicker;
using testing::MultiWindow;

namespace
{
    constexpr int EDITED_VOLUME = 20;

    app::MainComponent& canvas(MultiWindow& f)
    {
        for (auto* child : f.window.getChildren())
        {
            if (auto* found = dynamic_cast<app::MainComponent*>(child); found != nullptr)
            {
                return *found;
            }
        }
        throw std::logic_error("no canvas");
    }

    /// Whether each command of the menus is enabled, by its identifier.
    std::map<int, bool> menuStates(MultiWindow& f)
    {
        std::map<int, bool> states;
        for (const auto top : app::TOP_LEVEL_MENUS)
        {
            auto menu = canvas(f).getMenuForIndex(app::topLevelMenuIndex(top), {});
            for (juce::PopupMenu::MenuItemIterator each(menu, true); each.next();)
            {
                states[each.getItem().itemID] = each.getItem().isEnabled;
            }
        }
        return states;
    }

    void select(MultiWindow& f, MenuItem item) { canvas(f).menuItemSelected(app::menuItemId(item), 0); }

    void editVolume(MultiWindow& f)
    {
        REQUIRE(f.session.controller().multi().setValue(voiceSetting(1, "VOLUME"), EDITED_VOLUME));
        f.deliver();
    }

    int volumeIn(const std::vector<std::uint8_t>& dump)
    {
        model::XpanderMultiPatch patch;
        patch.fromByteArray(dump);
        return patch.value(voiceSetting(1, "VOLUME"));
    }

    std::string nameIn(const std::vector<std::uint8_t>& dump)
    {
        model::XpanderMultiPatch patch;
        patch.fromByteArray(dump);
        return patch.name();
    }
}

SCENARIO("The commands without a multi version are disabled in the MULTI tab", "[RQ-MLT-021][RQ-MLT-017][DEC-MLT-016]")
{
    const std::map<juce::String, MenuItem> buttons{
        {"btPatchMinus", MenuItem::PatchPrevious}, {"btPatchPlus", MenuItem::PatchNext}, {"btPatchGoto", MenuItem::PatchGoto},
        {"btPatchRandom", MenuItem::PatchRandomize}, {"btPatchLoad", MenuItem::FileOpen}, {"btPatchSave", MenuItem::FileSave},
        {"btPatchStore", MenuItem::PatchStore}, {"btSettings", MenuItem::ToolsSettings}};
    GIVEN("the MULTI tab")
    {
        MultiWindow f;
        const auto single = f.session.controller().patchBytes();
        f.chooseMulti();

        THEN("the menus and the buttons follow the table")
        {
            const auto states = menuStates(f);
            for (const auto item : app::ALL_MENU_ITEMS)
            {
                CAPTURE(app::menuItemId(item));
                CHECK(states.at(app::menuItemId(item)) == app::isAvailableInMultiMode(item));
            }
            CHECK(states.at(app::VIEW_SCALE_FIRST_ID));
            CHECK(states.at(app::VIEW_FULL_SCREEN_ID));
            for (const auto& [name, item] : buttons)
            {
                CAPTURE(name);
                CHECK(f.button(name).isEnabled() == app::isAvailableInMultiMode(item));
            }
        }
        WHEN("the keys of the disabled commands are pressed")
        {
            canvas(f).keyPressed(juce::KeyPress(juce::KeyPress::F8Key));  // randomize
            canvas(f).keyPressed(juce::KeyPress(juce::KeyPress::F12Key)); // synchronize
            canvas(f).keyPressed(juce::KeyPress('n', juce::ModifierKeys::commandModifier, 0));
            THEN("nothing is sent and the single patch does not change")
            {
                CHECK(f.deliver().empty());
                CHECK(f.session.controller().patchBytes() == single);
            }
        }
        WHEN("the SINGLE tab is selected again")
        {
            f.tab("SINGLE").onClick();
            f.deliver();
            THEN("all are available")
            {
                for (const auto& [id, isEnabled] : menuStates(f))
                {
                    CAPTURE(id);
                    CHECK((isEnabled || id == 0)); // 0: a separator
                }
                for (const auto& [name, item] : buttons)
                {
                    CHECK(f.button(name).isEnabled());
                }
            }
        }
    }
}

SCENARIO("Previous and next select a multi patch", "[RQ-MLT-003]")
{
    GIVEN("multi patch 99")
    {
        MultiWindow f;
        const int single = f.session.controller().currentProgramNumber();
        f.chooseMulti();
        f.session.controller().multi().selectPatch(99);
        f.deliver();

        WHEN("+ is pressed")
        {
            f.button("btPatchPlus").onClick();
            f.deliver();
            THEN("multi patch 0 is selected and read, and the single patch keeps its number")
            {
                CHECK(f.xpander.number == 0);
                CHECK(f.session.controller().multi().patch().toByteArray(0) == f.xpander.stored(0));
                CHECK(f.session.controller().currentProgramNumber() == single);
            }
            AND_WHEN("- is pressed")
            {
                f.button("btPatchMinus").onClick();
                f.deliver();
                THEN("multi patch 99 is back") { CHECK(f.xpander.number == 99); }
            }
        }
    }
}

SCENARIO("A question comes before edits are lost", "[RQ-MLT-013]")
{
    for (const bool isAccepted : {false, true})
    {
        GIVEN(std::string("an edit not stored, and a user who answers ") + (isAccepted ? "Load" : "Cancel"))
        {
            MultiWindow f;
            f.chooseMulti();
            editVolume(f);

            WHEN("another patch is chosen")
            {
                Clicker user(isAccepted ? "Load" : "Cancel");
                f.button("btPatchPlus").onClick();
                const auto sentBefore = f.deliver();
                user.act();
                const auto sent = f.deliver();

                THEN("nothing was sent before the answer, which is followed")
                {
                    CHECK(user.buttonCount == 2);
                    CHECK(sentBefore.empty());
                    CHECK(sent.empty() != isAccepted);
                    CHECK(f.xpander.number == MultiWindow::DEFAULT_NUMBER + (isAccepted ? 1 : 0));
                    CHECK(f.session.controller().multi().isEdited() != isAccepted);
                }
            }
        }
    }
    GIVEN("an edit not stored")
    {
        MultiWindow f;
        f.chooseMulti();
        editVolume(f);
        WHEN("the SINGLE tab is selected")
        {
            f.tab("SINGLE").onClick();
            THEN("no question is asked") { CHECK(juce::ModalComponentManager::getInstance()->getNumModalComponents() == 0); }
        }
    }
}

SCENARIO("The multi patch is stored and renamed from its tab", "[RQ-MLT-009][RQ-MLT-012]")
{
    GIVEN("an edit not stored in multi patch 12")
    {
        MultiWindow f;
        f.chooseMulti();
        editVolume(f);

        WHEN("it is stored under its number")
        {
            Clicker user("OK");
            f.button("btPatchStore").onClick();
            user.act();
            f.deliver();
            THEN("it holds the edit, and nothing else was written")
            {
                CHECK(volumeIn(f.xpander.stored(MultiWindow::DEFAULT_NUMBER)) == EDITED_VOLUME);
                CHECK(f.xpander.written == std::set<int>{MultiWindow::DEFAULT_NUMBER});
                CHECK_FALSE(f.xpander.writeSinglePatch);
                CHECK_FALSE(f.session.controller().multi().isEdited());
            }
        }
        WHEN("it is renamed split")
        {
            Clicker user("OK");
            user.typed = "split";
            select(f, MenuItem::PatchRename);
            user.act();
            f.deliver();
            THEN("its name and its edit are stored, and no edit is left")
            {
                CHECK(nameIn(f.xpander.stored(MultiWindow::DEFAULT_NUMBER)) == "SPLIT   ");
                CHECK(volumeIn(f.xpander.stored(MultiWindow::DEFAULT_NUMBER)) == EDITED_VOLUME);
                CHECK_FALSE(f.session.controller().multi().isEdited());
            }
        }
        WHEN("the rename window is cancelled")
        {
            Clicker user("Cancel");
            select(f, MenuItem::PatchRename);
            user.act();
            THEN("nothing is sent") { CHECK(f.deliver().empty()); }
        }
        WHEN("SINGLE is pressed on the panel while the store window is open")
        {
            Clicker user("OK");
            f.button("btPatchStore").onClick();
            f.onPanel(MultiWindow::modeButton(MultiWindow::SINGLE));
            user.act();
            THEN("nothing is written") { CHECK(f.deliver().empty()); }
        }
    }
}

SCENARIO("A patch that the Xpander does not send is told", "[RQ-MLT-003]")
{
    GIVEN("an Xpander that does not answer")
    {
        constexpr int LONGER_THAN_THE_WAIT = 9000;
        MultiWindow f;
        f.chooseMulti();
        const auto before = f.session.controller().multi().patch().toByteArray(0);
        f.isAnswering = false;

        WHEN("another patch is chosen")
        {
            Clicker user("OK", LONGER_THAN_THE_WAIT);
            f.button("btPatchPlus").onClick();
            f.deliver();
            user.act();
            THEN("the user is told, and the former values stay")
            {
                CHECK(user.text.contains("did not send multi patch 13"));
                CHECK(f.session.controller().multi().patch().toByteArray(0) == before);
                CHECK_FALSE(f.session.controller().multi().isLoading());
            }
        }
    }
}
