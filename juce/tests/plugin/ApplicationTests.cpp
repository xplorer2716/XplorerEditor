#include <catch2/catch_test_macros.hpp>

#include "../support/Clicker.hpp"
#include "../support/MessageLoop.hpp"
#include "Application.hpp"
#include "MainComponent.hpp"

#include "common/midi/MockMidiBackend.hpp"

#include <algorithm>

// How the application ends. [RQ-GUI-085]

using namespace xplorer;

namespace
{
    constexpr auto SYNTH_OUT = "Synth Out";
    constexpr auto SYNTH_IN = "Synth In";
    constexpr int PATCHES = 3;

    class TestedApplication final : public app::XplorerApplication
    {
    public:
        using XplorerApplication::window;

        std::shared_ptr<testing::MessageLoop> loop = std::make_shared<testing::MessageLoop>();
        common::midi::MockMidiBackend* backend = nullptr;
        app::Session* session = nullptr;

        [[nodiscard]] static bool isQuitting() { return juce::MessageManager::getInstance()->hasStopMessageBeenSent(); }

        int endings = 0; ///< the answer to a question also stops the loop of the test

    private:
        void end() override
        {
            ++endings;
            XplorerApplication::end();
        }
        std::unique_ptr<app::ProcessLog> makeLog() override { return nullptr; }
        std::unique_ptr<app::Session> makeSession() override
        {
            auto ports = std::make_unique<common::midi::MockMidiBackend>();
            backend = ports.get();
            backend->addOutputDevice(SYNTH_OUT);
            backend->addInputDevice(SYNTH_IN); // a reception needs it [RQ-GUI-084]
            auto service = std::make_unique<settings::InMemorySettingsService>();
            auto chosen = service->allUsersSettings();
            chosen.midiConfig.synthOutputDeviceName = SYNTH_OUT;
            chosen.midiConfig.synthInputDeviceName = SYNTH_IN;
            service->saveSettings(chosen);
            auto made = std::make_unique<app::Session>(std::move(ports), std::move(service), loop, "TEST");
            session = made.get();
            return made;
        }
    };
}

SCENARIO("The application does not close while it sends a bank", "[RQ-GUI-085]")
{
    GIVEN("an application that sends a bank")
    {
        const juce::ScopedJuceInitialiser_GUI juceInit;
        TestedApplication application;
        application.initialise({});
        const auto patch = application.session->controller().patchBytes();
        const juce::TemporaryFile bank(".syx");
        for (int i = 0; i < PATCHES; ++i)
        {
            bank.getFile().appendData(patch.data(), patch.size());
        }
        application.session->sendBank(bank.getFile().getFullPathName().toStdString(), {});

        WHEN("its window is closed, then again after the transfer")
        {
            application.window()->closeButtonPressed();
            const bool isQuittingMeanwhile = TestedApplication::isQuitting();
            application.loop->deliverUntilIdle(*application.session);
            const bool isQuittingByItself = TestedApplication::isQuitting();
            const auto sent = application.backend->sentMessages(SYNTH_OUT);
            application.window()->closeButtonPressed();

            THEN("the bank is whole, and only the second request closes")
            {
                CHECK_FALSE(isQuittingMeanwhile);
                CHECK_FALSE(isQuittingByItself);
                CHECK(std::ranges::count_if(sent, [&](const auto& message) { return message.toBytes() == patch; })
                      == PATCHES);
                CHECK(TestedApplication::isQuitting());
            }
        }
        application.shutdown();
    }
}

SCENARIO("The application closes during a reception", "[RQ-GUI-085]")
{
    GIVEN("an application that waits for the patches of a synth that does not answer")
    {
        const juce::ScopedJuceInitialiser_GUI juceInit;
        TestedApplication application;
        application.initialise({});
        const juce::TemporaryFile folder;
        REQUIRE(folder.getFile().createDirectory());
        application.session->controller().getSingleTonesFromSynth(folder.getFile().getFullPathName().toStdString());

        WHEN("its window is closed")
        {
            application.window()->closeButtonPressed();
            THEN("it quits") { CHECK(TestedApplication::isQuitting()); }
        }
        application.shutdown();
        folder.getFile().deleteRecursively();
    }
}

SCENARIO("The application asks before the edits of the multi patch are lost", "[RQ-MLT-013]")
{
    for (const bool isAccepted : {false, true})
    {
        GIVEN(std::string("an edit not stored, and a user who answers ") + (isAccepted ? "Quit" : "Cancel"))
        {
            const juce::ScopedJuceInitialiser_GUI juceInit;
            TestedApplication application;
            application.initialise({});
            auto& multi = application.session->controller().multi();
            REQUIRE(multi.setValue(model::voiceSetting(1, "VOLUME"), 20));

            WHEN("its window is closed")
            {
                testing::Clicker user(isAccepted ? "Quit" : "Cancel");
                application.window()->closeButtonPressed();
                const int endingsBefore = application.endings;
                user.act();
                THEN("it follows the answer")
                {
                    CHECK(endingsBefore == 0);
                    CHECK(application.endings == (isAccepted ? 1 : 0));
                    CHECK(user.buttonCount == 2);
                    CHECK(user.text.contains("Quit without storing"));
                }
            }
            application.shutdown();
        }
    }
}
