// Runs the multi patch editor on a real Xpander, by hand. It writes multi patch
// 99, and no other: save the memory before, and put it back after, with
// juce/tools/capture_midi/check_multi.py or a backup.
//
//     xpl_multi_hardware_check "<MIDI output>" "<MIDI input>"
//
// [RQ-TST-012, RQ-MLT-003, RQ-MLT-009, RQ-MLT-010, RQ-MLT-012, RQ-MLT-018, ADR-MLT-001]
#include "common/midi/JuceMidiBackend.hpp"
#include "xplorer/controller/XpanderController.hpp"

#include <atomic>
#include <chrono>
#include <cstdint>
#include <iostream>
#include <string>
#include <thread>
#include <vector>

using namespace xplorer;
using namespace std::chrono_literals;

namespace
{
    constexpr int TEST_NUMBER = 99;

    /// Adds the message that the editor never sends. [FACT-MSR-045]
    class CheckedController final : public controller::XpanderController
    {
    public:
        using XpanderController::XpanderController;

        /// Writes in the memory what the synth plays. No voice must be selected.
        void storeWhatTheSynthPlays(int number)
        {
            sendToSynthOutput(common::midi::MidiMessage::sysEx(std::vector<std::uint8_t>{
                0xF0, 0x10, 0x02, 0x07, static_cast<std::uint8_t>(number), 0xF7}));
            std::this_thread::sleep_for(250ms);
        }
    };

    class Check
    {
    public:
        Check(const std::string& output, const std::string& input)
        {
            auto chosen = _settings.allUsersSettings();
            chosen.midiConfig.defaultMultiPatchNumber = TEST_NUMBER;
            _settings.saveSettings(chosen);
            _controller.setParameterTransmitDelay(chosen.midiConfig.sysexTransmitDelay);
            _isOpen = _controller.setSynthOutputDevice(output) && _controller.setSynthInputDevice(input);
            _multi.setEnabled(true);
            _controller.setMultiPatchChangeHandler([this] { ++_patchesRead; });
        }
        ~Check() { _controller.stop(); }
        Check(const Check&) = delete;
        Check& operator=(const Check&) = delete;

        int run()
        {
            if (!_isOpen)
            {
                std::cout << "The ports cannot be opened.\n";
                return 1;
            }
            _controller.start();
            std::this_thread::sleep_for(500ms); // what the start asks for the single mode
            _multi.enterMulti();
            finish();
            tell("first entry, patch 99 read", _patchesRead == 1);
            if (_failures > 0)
            {
                return 1; // nothing was written
            }
            checkEverySetting(); // while the names are read
            checkNames();
            checkVisitToSingleMode();
            checkVoices();
            checkSelection();
            checkName();
            std::cout << (_failures == 0 ? "ALL RIGHT\n" : "FAILURES: " + std::to_string(_failures) + "\n");
            return _failures;
        }

    private:
        /// Waits until all is sent and the patch selected read.
        void finish()
        {
            const auto end = std::chrono::steady_clock::now() + 30s;
            while (std::chrono::steady_clock::now() < end)
            {
                if (!_controller.isSendingMulti() && !_multi.isLoading())
                {
                    std::this_thread::sleep_for(100ms); // a change can wait for its tick
                    if (!_controller.isSendingMulti())
                    {
                        return;
                    }
                }
                std::this_thread::sleep_for(5ms);
            }
        }

        void tell(const std::string& what, bool isRight)
        {
            std::cout << (isRight ? "right  " : "WRONG  ") << what << std::endl;
            _failures += isRight ? 0 : 1;
        }

        /// Stores in the Xpander what it plays, by its own message: the dump of the
        /// editor would only give back what is shown here. No voice is selected.
        /// [FACT-MSR-045]
        bool isPlayedAsShown()
        {
            finish();
            const auto shown = _multi.patch().toByteArray(TEST_NUMBER);
            _controller.storeWhatTheSynthPlays(TEST_NUMBER);
            const int readBefore = _patchesRead;
            _multi.selectPatch(TEST_NUMBER);
            finish();
            if (_patchesRead != readBefore + 1)
            {
                std::cout << "       no answer\n";
                return false;
            }
            const auto stored = _multi.patch().toByteArray(TEST_NUMBER);
            for (std::size_t i = 0; i < model::XpanderMultiPatch::settings().size(); ++i)
            {
                const auto& setting = model::XpanderMultiPatch::settings()[i];
                const std::size_t at = 6 + 2 * static_cast<std::size_t>(setting.place);
                if (shown[at] != stored[at] || shown[at + 1] != stored[at + 1])
                {
                    std::cout << "       " << setting.name << ": shown " << int{shown[at]} << ", played "
                              << int{stored[at]} << "\n";
                }
            }
            return shown == stored;
        }

        void checkEverySetting()
        {
            for (int round = 1; round <= 3; ++round)
            {
                for (const auto& setting : model::XpanderMultiPatch::settings())
                {
                    const int range = setting.maxValue - setting.minValue + 1;
                    _multi.setValue(setting.name, setting.minValue + (setting.place * 7 + round * 11) % range);
                }
                tell("every setting changed, round " + std::to_string(round), isPlayedAsShown());
            }
        }

        /// [RQ-MLT-005]
        void checkNames()
        {
            constexpr int COUNT = model::constants::SINGLE_TONES_MAX_COUNT;
            const auto& names = _controller.singlePatchNames();
            const auto countKnown = [&]
            {
                int known = 0;
                for (int number = 0; number < COUNT; ++number)
                {
                    known += names.name(number).has_value() ? 1 : 0;
                }
                return known;
            };
            const auto start = std::chrono::steady_clock::now();
            const int before = countKnown();
            while (countKnown() < COUNT && std::chrono::steady_clock::now() < start + 60s)
            {
                std::this_thread::sleep_for(50ms);
            }
            const auto elapsed =
                std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start).count();
            tell("names read: " + std::to_string(before) + " during the edits, then " + std::to_string(countKnown()) + " after "
                     + std::to_string(elapsed) + " ms more", countKnown() == COUNT);
            for (int number = 0; number < COUNT; ++number)
            {
                std::cout << "NAME " << number << " " << names.name(number).value_or("?") << "\n";
            }
        }

        void checkVisitToSingleMode()
        {
            for (int round = 1; round <= 5; ++round)
            {
                _multi.setValue(model::voiceSetting(1, "VOLUME"), 10 + round);
                _multi.enterSingle();
                _multi.enterMulti();
                _multi.setValue(model::voiceSetting(2, "VOLUME"), 20 + round);
                tell("edit, SINGLE, MULTI, edit at once, round " + std::to_string(round), isPlayedAsShown());
            }
        }

        void checkVoices()
        {
            for (int round = 1; round <= 3; ++round)
            {
                for (int voice = 1; voice <= model::XpanderMultiPatch::VOICE_COUNT; ++voice)
                {
                    _multi.setValue(model::voiceSetting(voice, "PATCH"), 10 * round + voice);
                    _multi.setValue(model::voiceSetting(voice, "PAN"), (voice + round) % 8);
                }
                tell("single patch and pan of the 6 voices, round " + std::to_string(round), isPlayedAsShown());
            }
        }

        void checkSelection()
        {
            for (int round = 1; round <= 5; ++round)
            {
                _multi.setValue(model::voiceSetting(3, "VOLUME"), 30 + round);
                finish();
                const bool isStored = _multi.store(TEST_NUMBER);
                const auto shown = _multi.patch().toByteArray(TEST_NUMBER);
                finish();
                tell("edit and storage by the editor, round " + std::to_string(round),
                     isStored && _multi.patch().toByteArray(TEST_NUMBER) == shown && !_multi.isEdited());
            }
        }

        void checkName()
        {
            _multi.rename("check 19");
            finish();
            tell("name CHECK 19 read again", _multi.patch().name() == "CHECK 19");
        }

        settings::InMemorySettingsService _settings;
        common::midi::JuceMidiBackend _backend;
        CheckedController _controller{_backend, _settings, nullptr, "CHECK"};
        controller::MultiPatchEditor& _multi = _controller.multi();
        std::atomic<int> _patchesRead{0};
        bool _isOpen = false;
        int _failures = 0;
    };
}

int main(int argc, char** argv)
{
    if (argc != 3)
    {
        common::midi::JuceMidiBackend backend;
        std::cout << "xpl_multi_hardware_check \"<output>\" \"<input>\"\nOutputs:\n";
        for (const auto& name : backend.outputDeviceNames())
        {
            std::cout << "  " << name << "\n";
        }
        std::cout << "Inputs:\n";
        for (const auto& name : backend.inputDeviceNames())
        {
            std::cout << "  " << name << "\n";
        }
        return 1;
    }
    return Check(argv[1], argv[2]).run();
}
