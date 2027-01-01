#include <catch2/catch_test_macros.hpp>

#include "../support/Clicker.hpp"
#include "../support/MessageLoop.hpp"
#include "MainComponent.hpp"
#include "VfdDisplayHelper.hpp"
#include "xplorer/app/MenuIds.hpp"

#include "common/midi/MockMidiBackend.hpp"

#include <chrono>
#include <set>

// The progress of a bank on the VFD, in both products.
// [RQ-GUI-026, RQ-GUI-084, ADR-VST-001 (DEC-VST-014)]

using namespace xplorer;
using Clock = std::chrono::steady_clock;

namespace
{
    constexpr auto SYNTH_IN = "Synth In";
    constexpr auto SYNTH_OUT = "Synth Out";
    constexpr int DISPLAY_WIDTH = 22;
    constexpr int DISPLAY_ROWS = 5;

    struct Fixture
    {
        explicit Fixture(app::Product product)
        {
            auto ports = std::make_unique<common::midi::MockMidiBackend>();
            backend = ports.get();
            backend->addInputDevice(SYNTH_IN);
            backend->addOutputDevice(SYNTH_OUT);
            auto service = std::make_unique<settings::InMemorySettingsService>();
            auto chosen = service->allUsersSettings();
            chosen.midiConfig.synthInputDeviceName = SYNTH_IN;
            chosen.midiConfig.synthOutputDeviceName = SYNTH_OUT;
            chosen.midiConfig.smartAllNotesOff = false;
            service->saveSettings(chosen);
            session = std::make_unique<app::Session>(std::move(ports), std::move(service), loop, "TEST", product);
            window = std::make_unique<app::MainComponent>(*session);
            window->setVisible(true); // else nothing is under the pointer
            session->start();
            loop->deliver();
            backend->clearSentMessages();
            patch = session->controller().patchBytes();
        }

        /// A bank file of `count` patches.
        [[nodiscard]] std::string bankOf(int count)
        {
            for (int i = 0; i < count; ++i)
            {
                bank.getFile().appendData(patch.data(), patch.size());
            }
            return bank.getFile().getFullPathName().toStdString();
        }

        [[nodiscard]] juce::StringArray display() const
        {
            for (auto* child : window->getChildren())
            {
                if (const auto* panel = dynamic_cast<const app::DisplayPanel*>(child))
                {
                    return panel->lines();
                }
            }
            return {};
        }

        const juce::ScopedJuceInitialiser_GUI juceInit;
        std::shared_ptr<testing::MessageLoop> loop = std::make_shared<testing::MessageLoop>();
        common::midi::MockMidiBackend* backend = nullptr;
        std::unique_ptr<app::Session> session;
        std::unique_ptr<app::MainComponent> window;
        std::vector<std::uint8_t> patch;
        juce::TemporaryFile bank{".syx"};
    };

    /// What the synthesizer answers to the request of its whole memory.
    void sendMemory(Fixture& f, int singleCount, int multiCount)
    {
        const std::vector<std::uint8_t> multi{0xF0, 0x10, 0x02, 0x01, 0x01, 0x00, 0xF7};
        for (int i = 0; i < singleCount + multiCount; ++i)
        {
            f.backend->injectIncoming(SYNTH_IN, common::midi::MidiMessage::sysEx(i < singleCount ? f.patch : multi));
        }
    }

    /// The first lines seen on the display until the session is idle.
    std::vector<juce::String> followed(Fixture& f)
    {
        std::vector<juce::String> seen;
        constexpr int ATTEMPTS = 10000;
        for (int i = 0; i < ATTEMPTS && f.session->isBusy(); ++i)
        {
            const auto lines = f.display();
            if (seen.empty() || seen.back() != lines[0])
            {
                seen.push_back(lines[0]);
            }
            // For a look at it by the owner.
            if (const auto picture = juce::SystemStats::getEnvironmentVariable("XPL_PROGRESS_PICTURE", {});
                picture.isNotEmpty() && lines[0].endsWith("2/3"))
            {
                juce::File(picture).deleteFile(); // a stream adds to a file
                juce::FileOutputStream stream{juce::File(picture)};
                juce::PNGImageFormat().writeImageToStream(
                    f.window->createComponentSnapshot({930, 0, 310, 180}, true, 3.0F), stream);
            }
            juce::Thread::sleep(1);
            f.loop->deliver();
        }
        return seen;
    }
}

SCENARIO("The lines of a transfer hold on the display", "[RQ-GUI-084]")
{
    GIVEN("each transfer, from nothing to its end")
    {
        for (const auto* transfer : {"SENDING BANK", "RECEIVING BANK", "RECEIVING"})
        {
            for (const int done : {0, 1, 100, 200})
            {
                const auto lines = app::transferLines(transfer, done, 200, DISPLAY_WIDTH);
                CHECK(lines.size() == DISPLAY_ROWS);
                CHECK(lines[0] == juce::String(transfer) + " " + juce::String(done) + "/200");
                CHECK(lines[1].retainCharacters("=").length() == DISPLAY_WIDTH * done / 200);
                CHECK(lines[1].length() == DISPLAY_WIDTH);
                CHECK((lines[3] == "PLEASE WAIT UNTIL THE" && lines[4] == "END BEFORE EDITING"));
                for (const auto& line : lines)
                {
                    CHECK(line.length() <= DISPLAY_WIDTH);
                }
            }
        }
    }
}

SCENARIO("A bank sent is followed on the display, without a window nor an edit", "[RQ-GUI-084]")
{
    for (const auto product : {app::Product::Application, app::Product::Plugin})
    {
        const std::string name = product == app::Product::Plugin ? "the plugin" : "the application";
        GIVEN(name + " and a bank of three patches")
        {
            Fixture f(product);
            const auto idle = f.display();
            const int windowCount = juce::TopLevelWindow::getNumTopLevelWindows();

            WHEN("its restoration is confirmed, and menus and a file are tried meanwhile")
            {
                const auto path = f.bankOf(3);
                f.window->restoreBank(path);
                CHECK(f.session->isBusy());
                CHECK(juce::TopLevelWindow::getNumTopLevelWindows() == windowCount);
                auto* under = f.window->getComponentAt(app::LOGICAL_CANVAS_WIDTH / 2, app::LOGICAL_CANVAS_HEIGHT / 2);
                CHECK(under == f.window->getChildren().getLast());
                f.window->menuItemSelected(app::menuItemId(app::MenuItem::PatchNext), 0);
                f.window->loadSysexFileByType(path);
                const auto seen = followed(f);

                THEN("1/3, 2/3 and 3/3 are shown, then the patch, and only the bank was sent")
                {
                    std::set<juce::String> all(seen.begin(), seen.end());
                    for (const auto* line : {"SENDING BANK 1/3", "SENDING BANK 2/3", "SENDING BANK 3/3"})
                    {
                        CHECK(all.contains(line));
                    }
                    CHECK(f.display() == idle);
                    int patches = 0;
                    int programChanges = 0;
                    for (const auto& message : f.backend->sentMessages(SYNTH_OUT))
                    {
                        patches += message.toBytes() == f.patch ? 1 : 0;
                        programChanges += (message.toBytes().front() & 0xF0) == 0xC0 ? 1 : 0;
                    }
                    CHECK(patches == 3);
                    CHECK(programChanges == 1); // the resynchronization at the end
                }
            }
        }
    }
}

SCENARIO("A session that ends gives up the bank it sends", "[RQ-GUI-084]")
{
    GIVEN("a long bank being sent")
    {
        constexpr int PATCHES = 100;
        Fixture f(app::Product::Plugin);
        f.window->restoreBank(f.bankOf(PATCHES));
        juce::Thread::sleep(200);

        WHEN("the host removes the plugin")
        {
            const auto before = Clock::now();
            f.window.reset();
            f.session.reset();
            THEN("it goes within a second") { CHECK((Clock::now() - before < std::chrono::seconds(1))); }
        }
    }
}

SCENARIO("A bank received is followed on the display, and the panel stays usable", "[RQ-GUI-084]")
{
    GIVEN("an application that has asked for the single patches")
    {
        Fixture f(app::Product::Application);
        const juce::TemporaryFile folder;
        REQUIRE(folder.getFile().createDirectory());
        f.session->controller().getSingleTonesFromSynth(folder.getFile().getFullPathName().toStdString());

        WHEN("two patches arrive, then nothing more")
        {
            for (int i = 0; i < 2; ++i)
            {
                f.backend->injectIncoming(SYNTH_IN, common::midi::MidiMessage::sysEx(f.patch));
            }
            f.loop->deliver();
            THEN("the count is shown and no edit is blocked")
            {
                CHECK(f.display()[0] == "RECEIVING 2/100");
                CHECK_FALSE(f.session->isBusy());
            }
        }
        folder.getFile().deleteRecursively();
    }
}

SCENARIO("A backup is followed from its request to its file", "[RQ-GUI-084]")
{
    GIVEN("an application that has asked for the whole memory")
    {
        Fixture f(app::Product::Application);
        const auto idle = f.display();
        const auto file = f.bank.getFile();
        f.window->backupBank(file.getFullPathName().toStdString());
        CHECK(f.display()[0] == "RECEIVING BANK 0/200");

        WHEN("every patch arrives")
        {
            sendMemory(f, 100, 99);
            f.loop->deliver();
            CHECK(f.display()[0] == "RECEIVING BANK 199/200");
            CHECK_FALSE(file.exists());
            sendMemory(f, 0, 1);
            f.loop->deliver();
            testing::Clicker user("OK");
            user.act();

            THEN("the file holds them, a message names it, and the patch is shown again")
            {
                CHECK(file.getSize() == static_cast<juce::int64>(100 * f.patch.size() + 100 * 7));
                CHECK(user.text.contains("200"));
                CHECK(user.text.contains(file.getFullPathName()));
                CHECK(f.display() == idle);
            }
        }
    }
}

SCENARIO("A backup without answer is given up", "[RQ-GUI-084]")
{
    GIVEN("a synthesizer that stops after three patches")
    {
        constexpr int LONGER_THAN_THE_SILENCE = 15000;
        Fixture f(app::Product::Application);
        const auto idle = f.display();
        const auto file = f.bank.getFile();
        f.window->backupBank(file.getFullPathName().toStdString());
        sendMemory(f, 3, 0);
        f.loop->deliver();

        WHEN("the silence lasts")
        {
            testing::Clicker user("OK", LONGER_THAN_THE_SILENCE);
            user.act();

            THEN("a message says it, no file is written, and a new backup can be asked")
            {
                CHECK(user.text.contains("3/200"));
                CHECK_FALSE(file.exists());
                CHECK(f.display() == idle);
                CHECK_NOTHROW(f.session->controller().backupAllDataDumpToFile(file.getFullPathName().toStdString()));
            }
        }
    }
}

SCENARIO("A backup that cannot be written is not said complete", "[RQ-GUI-084]")
{
    GIVEN("a file in a folder that does not exist")
    {
        Fixture f(app::Product::Application);
        f.window->backupBank(f.bank.getFile().getChildFile("bank.syx").getFullPathName().toStdString());

        WHEN("every patch arrives")
        {
            sendMemory(f, 100, 100);
            f.loop->deliver();
            testing::Clicker user("OK");
            user.act();
            THEN("the message says that it is not written") { CHECK(user.text.contains("could not be written")); }
        }
    }
}
