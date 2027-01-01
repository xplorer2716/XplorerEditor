#include <catch2/catch_test_macros.hpp>

#include "../support/MultiWindow.hpp"

#include "common/midi/SysexStreamIterator.hpp"

#include <fstream>
#include <iterator>

using namespace xplorer;
using model::voiceSetting;
using model::zoneSetting;
using testing::MultiWindow;

namespace
{
    using Bytes = std::vector<std::uint8_t>;

    /// The control of a setting, wherever it is in the window.
    app::MultiControl* controlOf(juce::Component& parent, const std::string& setting)
    {
        for (auto* child : parent.getChildren())
        {
            if (auto* control = dynamic_cast<app::MultiControl*>(child); control != nullptr && control->setting() == setting)
            {
                return control;
            }
            if (auto* found = controlOf(*child, setting); found != nullptr)
            {
                return found;
            }
        }
        return nullptr;
    }

    app::MultiControl& control(MultiWindow& f, const std::string& setting)
    {
        auto* found = controlOf(f.window, setting);
        REQUIRE(found != nullptr);
        return *found;
    }

    juce::Slider& slider(MultiWindow& f, const std::string& setting)
    {
        return dynamic_cast<juce::Slider&>(control(f, setting));
    }

    juce::ComboBox& list(MultiWindow& f, const std::string& setting)
    {
        return dynamic_cast<juce::ComboBox&>(control(f, setting));
    }

    template <typename Wanted>
    Wanted* childOf(juce::Component& parent)
    {
        for (auto* child : parent.getChildren())
        {
            if (auto* wanted = dynamic_cast<Wanted*>(child); wanted != nullptr)
            {
                return wanted;
            }
            if (auto* wanted = childOf<Wanted>(*child); wanted != nullptr)
            {
                return wanted;
            }
        }
        return nullptr;
    }

    /// The first witness patch, under the default number. [FACT-MSR-047]
    Bytes witness()
    {
        std::ifstream stream(std::string(XPL_FIXTURES_DIR) + "/multi_patch_witness_1.syx", std::ios::binary);
        REQUIRE(stream.good());
        const Bytes content((std::istreambuf_iterator<char>(stream)), {});
        auto dump = common::midi::SysexStreamIterator::allMessages(content).front();
        constexpr std::size_t PROGRAM_INDEX = 5;
        dump[PROGRAM_INDEX] = MultiWindow::DEFAULT_NUMBER;
        return dump;
    }

    Bytes singlePatch(int number, const std::string& name)
    {
        model::XpanderTone tone;
        tone.setToneName(name);
        tone.setEditingProgramNumber(number);
        return tone.toByteArray();
    }
}

SCENARIO("The MULTI tab shows the patch read", "[RQ-MLT-003][RQ-MLT-004][RQ-MLT-008][DEC-MLT-013]")
{
    GIVEN("the witness patch in the Xpander")
    {
        MultiWindow f;
        f.xpander.receive(witness());
        f.chooseMulti();

        THEN("the 6 columns show the values of the voices")
        {
            const juce::StringArray transposes{"+1", "+2", "+3", "-1", "-2", "-3"};
            const juce::StringArray sources{"ZONE 1", "ZONE 3", "CV 1", "CV 6", "MIDI 1", "MIDI 16"};
            const juce::StringArray pans{"LEFT", "LF2", "LF1", "MID", "RT1", "RT2"};
            for (int voice = 1; voice <= 6; ++voice)
            {
                CHECK(control(f, voiceSetting(voice, "TRANSPOSE")).text() == transposes[voice - 1]);
                CHECK(control(f, voiceSetting(voice, "VOLUME")).text() == juce::String(10 + voice));
                CHECK(control(f, voiceSetting(voice, "PAN")).text() == pans[voice - 1]);
                CHECK(control(f, voiceSetting(voice, "SOURCE")).text() == sources[voice - 1]);
            }
            CHECK(control(f, voiceSetting(2, "PATCH")).text().startsWith("22"));
            CHECK(control(f, voiceSetting(6, "PATCH")).text().startsWith("26"));
        }
        THEN("the vibrato shows its values")
        {
            CHECK(control(f, "MULTI_VIB_SPEED").text() == "41");
            CHECK(control(f, "MULTI_VIB_LAG").text() == "ON");
            CHECK(control(f, "MULTI_VIB_WAVE").text() == "SQUARE");
            CHECK(control(f, "MULTI_VIB_AMP").text() == "42");
            CHECK(control(f, "MULTI_VIB_SPEED_SOURCE").text() == "LEV2");
            CHECK(control(f, "MULTI_VIB_SPEED_AMOUNT").text() == "20");
            CHECK(control(f, "MULTI_VIB_AMP_SOURCE").text() == "PED2");
            CHECK(control(f, "MULTI_VIB_AMP_AMOUNT").text() == "30");
        }
        THEN("the display shows its number and its name, and the single controls are hidden")
        {
            CHECK(childOf<app::DisplayPanel>(f.window)->lines()[0] == "* M12 ABCDEFGH *");
            CHECK(childOf<app::MultiPanel>(f.window)->isVisible());
            CHECK_FALSE(childOf<app::BoundKnob>(f.window)->isVisible());
        }
        WHEN("the SINGLE tab is selected again")
        {
            f.tab("SINGLE").onClick();
            f.deliver();
            THEN("its controls are back")
            {
                CHECK_FALSE(childOf<app::MultiPanel>(f.window)->isVisible());
                CHECK(childOf<app::BoundKnob>(f.window)->isVisible());
                CHECK(childOf<app::DisplayPanel>(f.window)->lines()[0].startsWith("* S"));
            }
        }
    }
}

SCENARIO("A voice on a zone shows its colour in the source box", "[RQ-MLT-004][DEC-MLT-015]")
{
    GIVEN("the MULTI tab")
    {
        MultiWindow f;
        f.chooseMulti();
        const auto blockOf = [&f](int voice)
        { return dynamic_cast<app::MultiComboBox&>(control(f, voiceSetting(voice, "SOURCE"))).blockId(); };

        WHEN("voice 1 goes to ZONE 2, and voice 2 to MIDI 10")
        {
            list(f, voiceSetting(1, "SOURCE")).setText("ZONE 2", juce::sendNotificationSync);
            list(f, voiceSetting(2, "SOURCE")).setText("MIDI 10", juce::sendNotificationSync);
            f.deliver();

            THEN("the box has the colour of zone 2, the other is grey, and the Xpander has both")
            {
                CHECK(blockOf(1) == app::blockOfZone(2));
                CHECK(blockOf(2) == app::OTHER_SOURCE_BLOCK);
                CHECK(f.xpander.edited.value(voiceSetting(1, "SOURCE")) == 1);
                CHECK(f.xpander.edited.value(voiceSetting(2, "SOURCE")) == 18);
            }
        }
    }
}

SCENARIO("Every control stays within the values of its setting", "[RQ-MLT-004][RQ-MLT-006][RQ-MLT-008]")
{
    GIVEN("the MULTI tab")
    {
        MultiWindow f;
        f.chooseMulti();
        THEN("its ends are those of the setting")
        {
            for (const auto& setting : model::XpanderMultiPatch::settings())
            {
                CAPTURE(setting.name);
                auto* found = controlOf(f.window, setting.name);
                REQUIRE(found != nullptr);
                if (auto* knob = dynamic_cast<juce::Slider*>(found); knob != nullptr)
                {
                    CHECK(juce::roundToInt(knob->getMinimum()) == setting.minValue);
                    CHECK(juce::roundToInt(knob->getMaximum()) == setting.maxValue);
                }
                else
                {
                    CHECK(dynamic_cast<juce::ComboBox&>(*found).getNumItems() == setting.maxValue + 1);
                }
            }
        }
    }
}

SCENARIO("An edit in the MULTI tab is sent and shown", "[RQ-MLT-010][RQ-GUI-020]")
{
    GIVEN("the MULTI tab")
    {
        MultiWindow f;
        f.chooseMulti();

        WHEN("the volume of voice 3 is moved")
        {
            slider(f, voiceSetting(3, "VOLUME")).setValue(48, juce::sendNotificationSync);
            f.deliver();
            THEN("the Xpander has it and the display tells it")
            {
                CHECK(f.xpander.edited.value(voiceSetting(3, "VOLUME")) == 48);
                CHECK(childOf<app::DisplayPanel>(f.window)->lines()[1] == "VOICE3 VOLUME:48");
            }
        }
        WHEN("a knob of the panel moves the same volume")
        {
            const int page = xpl::util::toUnderlying(model::EnumPages::VOLUME);
            f.onPanel({0xF0, 0x10, 0x02, 0x0B, static_cast<std::uint8_t>(page), 0x00, 0xF7});
            f.onPanel({0xF0, 0x10, 0x02, 0x0A, 0x00, 0x1A, 0x00, 0x7B, 0x01, 0x00, 0x00, 0xF7}); // -5
            const auto sent = f.deliver();
            THEN("the fader follows, and nothing is sent back")
            {
                CHECK(control(f, voiceSetting(3, "VOLUME")).text() == "58");
                CHECK(sent.empty());
            }
        }
    }
    GIVEN("a patch selected and not read yet")
    {
        MultiWindow f;
        f.isAnswering = false;
        f.chooseMulti();
        auto& volume = slider(f, voiceSetting(1, "VOLUME"));
        const double before = volume.getValue();

        WHEN("a setting is changed")
        {
            volume.setValue(before - 10, juce::sendNotificationSync);
            THEN("the control goes back to its value")
            {
                CHECK(volume.getValue() == before);
                CHECK_FALSE(f.session.controller().multi().isEdited());
            }
        }
    }
}

SCENARIO("The name of a single patch is beside its number", "[RQ-MLT-005]")
{
    GIVEN("a voice on a single patch whose name is not known")
    {
        MultiWindow f;
        f.xpander.receive(witness());
        f.chooseMulti();
        CHECK(control(f, voiceSetting(2, "PATCH")).text() == "22");

        WHEN("the patch is read")
        {
            f.backend.injectIncoming(MultiWindow::SYNTH_IN, common::midi::MidiMessage::sysEx(singlePatch(22, "SLAPBASS")));
            f.loop->deliver();
            THEN("its number and its name are shown, in the list of each voice")
            {
                CHECK(control(f, voiceSetting(2, "PATCH")).text() == "22 SLAPBASS");
                CHECK(list(f, voiceSetting(1, "PATCH")).getItemText(22) == "22 SLAPBASS");
            }
        }
    }
    GIVEN("one of 12 voices")
    {
        const juce::ScopedJuceInitialiser_GUI juceInit;
        app::VoiceColumn column(1, app::multiLayout(12, 6).voices.front());
        model::XpanderMultiPatch patch;
        patch.setValue(voiceSetting(1, "PATCH"), 22);
        for (auto* each : column.controls())
        {
            each->show(patch);
        }
        column.setPatchName(22, "SLAPBASS");

        THEN("the name is above the number, and its tooltip tells both")
        {
            juce::Label* name = nullptr; // not that inside a list
            for (auto* child : column.getChildren())
            {
                name = name != nullptr ? name : dynamic_cast<juce::Label*>(child);
            }
            REQUIRE(name != nullptr);
            CHECK(name->getText() == "SLAPBASS");
            CHECK(name->getTooltip() == "22 SLAPBASS");
            CHECK(name->getBottom() <= column.controls()[0]->component().getY());
            CHECK(column.controls()[0]->text() == "22");
        }
    }
}

SCENARIO("A value that no control gives is told", "[RQ-MLT-014]")
{
    GIVEN("a patch whose voice 1 has single patch 127")
    {
        MultiWindow f;
        auto dump = witness();
        constexpr std::size_t FIRST_VOICE_PATCH = 6 + 2 * 44;
        dump[FIRST_VOICE_PATCH] = 127;
        f.xpander.receive(dump);
        f.chooseMulti();
        THEN("its list shows a question mark") { CHECK(list(f, voiceSetting(1, "PATCH")).getText() == "?"); }

        WHEN("the user chooses a patch")
        {
            list(f, voiceSetting(1, "PATCH")).setSelectedId(4, juce::sendNotificationSync);
            f.deliver();
            THEN("it is sent and shown")
            {
                CHECK(control(f, voiceSetting(1, "PATCH")).text().startsWith("03"));
                CHECK(f.xpander.edited.value(voiceSetting(1, "PATCH")) == 3);
            }
        }
    }
}

SCENARIO("The zones show their settings and the names of their limits", "[RQ-MLT-006]")
{
    GIVEN("the witness patch in the Xpander")
    {
        MultiWindow f;
        f.xpander.receive(witness());
        f.chooseMulti();
        THEN("the three zones show their values, note 60 being C3")
        {
            CHECK(control(f, zoneSetting(2, "INPUT")).text() == "5");
            CHECK(control(f, zoneSetting(3, "INPUT")).text() == "OMNI");
            CHECK(control(f, zoneSetting(1, "LOW")).text() == "30  F#0");
            CHECK(control(f, zoneSetting(1, "HIGH")).text() == "40  E1");
            CHECK(control(f, zoneSetting(2, "LOW")).text() == "50  D2");
            CHECK(control(f, zoneSetting(2, "HIGH")).text() == "60  C3");
            CHECK(control(f, zoneSetting(3, "HIGH")).text() == "80  G#4");
            const auto& patch = f.session.controller().multi().patch();
            const juce::StringArray modes{"ROTATE", "REASSIGN", "RESET", "UNI-LOW", "UNI-HIGH", "UNI-LAST"};
            for (int zone = 1; zone <= 3; ++zone)
            {
                CHECK(control(f, zoneSetting(zone, "MODE")).text() == modes[patch.value(zoneSetting(zone, "MODE"))]);
            }
        }
    }
}

namespace
{
    /// Drags an end of the range of zone 2, which goes from 50 to 60, to a note.
    void dragZone2(MultiWindow& f, int from, bool isRightEnd, int to)
    {
        auto& keyboard = *childOf<app::ZoneKeyboard>(f.window);
        const auto layout = app::multiLayout(6, 3);
        const auto width = static_cast<float>(keyboard.getWidth());
        const auto edges = app::keyEdges(from, width);
        const auto y = static_cast<float>(layout.zones[1].bar.getCentreY() - keyboard.getY());
        const juce::Point<float> start(isRightEnd ? edges.getEnd() - 1.0F : edges.getStart() + 1.0F, y);
        const juce::Point<float> end(app::keyEdges(to, width).getStart() + app::keyEdges(to, width).getLength() / 2.0F, y);
        const auto at = [&](juce::Point<float> place, bool isDragged)
        {
            const auto now = juce::Time::getCurrentTime();
            return juce::MouseEvent(juce::Desktop::getInstance().getMainMouseSource(), place,
                                    juce::ModifierKeys::leftButtonModifier, juce::MouseInputSource::defaultPressure,
                                    juce::MouseInputSource::defaultOrientation, juce::MouseInputSource::defaultRotation,
                                    juce::MouseInputSource::defaultTiltX, juce::MouseInputSource::defaultTiltY, &keyboard,
                                    &keyboard, now, start, now, 1, isDragged);
        };
        keyboard.mouseDown(at(start, false));
        keyboard.mouseDrag(at(end, true));
        keyboard.mouseUp(at(end, true));
    }
}

SCENARIO("An end of the range of a zone is dragged to a note", "[RQ-MLT-006][RQ-MLT-007]")
{
    GIVEN("zone 2 from 50 to 60")
    {
        MultiWindow f;
        f.xpander.receive(witness());
        f.chooseMulti();
        const auto low = [&f] { return f.xpander.edited.value(zoneSetting(2, "LOW")); };
        const auto high = [&f] { return f.xpander.edited.value(zoneSetting(2, "HIGH")); };

        WHEN("its right end is dragged to note 72")
        {
            dragZone2(f, 60, true, 72);
            f.deliver();
            THEN("the high limit is 72, shown and sent")
            {
                CHECK(control(f, zoneSetting(2, "HIGH")).text() == "72  C4");
                CHECK(control(f, zoneSetting(2, "LOW")).text() == "50  D2");
                CHECK(high() == 72);
                CHECK(low() == 50);
            }
        }
        WHEN("its left end is dragged to note 72")
        {
            dragZone2(f, 50, false, 72);
            f.deliver();
            THEN("both limits are 72, shown and sent")
            {
                CHECK(control(f, zoneSetting(2, "LOW")).text() == "72  C4");
                CHECK(control(f, zoneSetting(2, "HIGH")).text() == "72  C4");
                CHECK(low() == 72);
                CHECK(high() == 72);
            }
        }
        WHEN("the limit is changed by its field")
        {
            slider(f, zoneSetting(2, "HIGH")).setValue(65, juce::sendNotificationSync);
            THEN("its end is where the new note is")
            {
                dragZone2(f, 65, true, 70);
                CHECK(control(f, zoneSetting(2, "HIGH")).text() == "70  A#3");
            }
        }
    }
    GIVEN("a patch whose zone 2 goes from 100 to 60")
    {
        MultiWindow f;
        auto dump = witness();
        constexpr std::size_t ZONE_2_LOW = 6 + 2 * 37;
        dump[ZONE_2_LOW] = 100;
        f.xpander.receive(dump);
        f.chooseMulti();
        THEN("both limits are shown as they are, and the bar tells it is empty")
        {
            CHECK(control(f, zoneSetting(2, "LOW")).text() == "100  E6");
            CHECK(control(f, zoneSetting(2, "HIGH")).text() == "60  C3");
            CHECK(childOf<app::ZoneKeyboard>(f.window)->caption(2) == "ZONE 2 EMPTY");
            CHECK(childOf<app::ZoneKeyboard>(f.window)->caption(1) == "ZONE 1");
        }
    }
}

// Hidden: draws the tab, to be looked at. [RQ-MLT-004]
TEST_CASE("Picture of the MULTI tab", "[.picture]")
{
    MultiWindow f;
    f.xpander.receive(witness());
    f.chooseMulti();
    for (const auto& [number, name] : {std::pair{21, "SLAPBASS"}, std::pair{22, "OBSTRING"}, std::pair{26, "SOLOSYNC"}})
    {
        f.backend.injectIncoming(MultiWindow::SYNTH_IN, common::midi::MidiMessage::sysEx(singlePatch(number, name)));
    }
    f.loop->deliver();
    const auto size = app::windowSizeForScale(1.0F);
    f.window.setSize(size.width, size.height);
    const auto picture = f.window.createComponentSnapshot(f.window.getLocalBounds());
    juce::FileOutputStream stream(juce::File::getCurrentWorkingDirectory().getChildFile("multi-tab.png"));
    stream.setPosition(0);
    stream.truncate();
    CHECK(juce::PNGImageFormat().writeImageToStream(picture, stream));
}
