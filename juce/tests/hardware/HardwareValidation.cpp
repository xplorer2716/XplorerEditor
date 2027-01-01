// Validation on a real Xpander, by hand: see RQ-TST-009 for the cases.
//
//   xpl_hardware_validation <output> <input> <saved memory .syx> <case>...
//
// V1 to V8, V11 and V12 write nothing in the memory of the synth. V9 uses program 99,
// then puts it back; V10 rewrites the whole memory with the saved one. Each message is printed to
// <case>.log in the current folder. [RQ-TST-009]

#include "../support/MessageLoop.hpp"
#include "../support/SimulatedXpander.hpp"
#include "MainComponent.hpp"
#include "Processor.hpp"
#include "ProjectState.hpp"
#include "xpl/util/EnumUtils.hpp"

#include "common/midi/JuceMidiBackend.hpp"
#include "common/midi/SysexStreamIterator.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <fstream>
#include <iostream>
#include <map>
#include <mutex>
#include <random>
#include <thread>

using namespace xplorer;
using namespace std::chrono_literals;
using Clock = std::chrono::steady_clock;
using Bytes = std::vector<std::uint8_t>;

namespace
{
    int transmitDelay = 20; // XPL_DELAY changes it
    constexpr std::size_t COMMAND = 3;
    constexpr std::size_t PROGRAM = 5;
    constexpr std::size_t VALUE = 9;
    constexpr std::size_t PATCH_LENGTH = 399;
    constexpr std::uint8_t PARAMETER_EDIT = 0x0A;
    constexpr std::uint8_t PAGE_SELECT = 0x0B;

    std::string outputName;
    std::string inputName;
    std::map<int, Bytes> savedPatches;
    int failureCount = 0;

    void check(bool isRight, const std::string& what)
    {
        std::cout << (isRight ? "  ok    " : "  WRONG ") << what << std::endl;
        failureCount += isRight ? 0 : 1;
    }

    struct Message
    {
        bool isSent = false;
        double milliseconds = 0;
        Bytes bytes;
    };

    /// Every message of a case, with its time.
    class Journal
    {
    public:
        void add(bool isSent, const common::midi::MidiMessage& message)
        {
            auto bytes = message.toBytes();
            const std::lock_guard lock(_mutex);
            _all.push_back({isSent, std::chrono::duration<double, std::milli>(Clock::now() - _start).count(),
                            std::move(bytes)});
        }
        [[nodiscard]] std::vector<Message> messages(bool areSent) const
        {
            const std::lock_guard lock(_mutex);
            std::vector<Message> found;
            std::ranges::copy_if(_all, std::back_inserter(found),
                                 [areSent](const Message& each) { return each.isSent == areSent; });
            return found;
        }
        void clear()
        {
            const std::lock_guard lock(_mutex);
            _all.clear();
        }
        /// When the notes were given to the driver, and given back by it.
        void addNoteTime(const common::midi::MidiMessage& message, Clock::time_point start, Clock::time_point end)
        {
            if (message.toBytes().size() == 3)
            {
                const std::lock_guard lock(_mutex);
                noteTimes.emplace_back(start, end);
            }
        }
        std::vector<std::pair<Clock::time_point, Clock::time_point>> noteTimes;

        void write(const std::string& path) const
        {
            const std::lock_guard lock(_mutex);
            std::ofstream file(path, std::ios::app);
            for (const auto& each : _all)
            {
                file << (each.isSent ? "OUT " : "IN  ") << each.milliseconds << " ms  "
                     << juce::String::toHexString(each.bytes.data(), static_cast<int>(each.bytes.size())) << "\n";
            }
        }

    private:
        mutable std::mutex _mutex;
        std::vector<Message> _all;
        Clock::time_point _start = Clock::now();
    };

    class JournalOutput final : public common::midi::MidiOutputPort
    {
    public:
        JournalOutput(std::unique_ptr<common::midi::MidiOutputPort> port, Journal& journal)
            : _port(std::move(port)), _journal(journal)
        {
        }
        [[nodiscard]] std::string deviceName() const override { return _port->deviceName(); }
        void send(const common::midi::MidiMessage& message) override
        {
            _journal.add(true, message);
            const auto start = Clock::now();
            _port->send(message);
            _journal.addNoteTime(message, start, Clock::now());
        }

    private:
        std::unique_ptr<common::midi::MidiOutputPort> _port;
        Journal& _journal;
    };

    class JournalInput final : public common::midi::MidiInputPort
    {
    public:
        JournalInput(std::unique_ptr<common::midi::MidiInputPort> port, Journal& journal)
            : _port(std::move(port)), _journal(journal)
        {
        }
        [[nodiscard]] std::string deviceName() const override { return _port->deviceName(); }
        void start() override { _port->start(); }
        void stop() override { _port->stop(); }
        [[nodiscard]] bool isStarted() const override { return _port->isStarted(); }
        void setCallbacks(common::midi::MidiInputCallbacks callbacks) override
        {
            for (auto* callback : {&callbacks.onSysExMessage, &callbacks.onChannelMessage})
            {
                *callback = [this, next = *callback](const common::midi::MidiMessage& message)
                {
                    _journal.add(false, message);
                    if (next)
                    {
                        next(message);
                    }
                };
            }
            _port->setCallbacks(std::move(callbacks));
        }

    private:
        std::unique_ptr<common::midi::MidiInputPort> _port;
        Journal& _journal;
    };

    class JournalBackend final : public common::midi::MidiBackend
    {
    public:
        explicit JournalBackend(Journal& journal) : _journal(journal) {}
        [[nodiscard]] std::vector<std::string> inputDeviceNames() const override { return _real.inputDeviceNames(); }
        [[nodiscard]] std::vector<std::string> outputDeviceNames() const override { return _real.outputDeviceNames(); }
        [[nodiscard]] std::unique_ptr<common::midi::MidiInputPort> openInput(const std::string& name) override
        {
            auto port = _real.openInput(name);
            return port == nullptr ? nullptr : std::make_unique<JournalInput>(std::move(port), _journal);
        }
        [[nodiscard]] std::unique_ptr<common::midi::MidiOutputPort> openOutput(const std::string& name) override
        {
            auto port = _real.openOutput(name);
            if (port == nullptr)
            {
                return nullptr;
            }
            auto opened = std::make_unique<JournalOutput>(std::move(port), _journal);
            _output = opened.get();
            return opened;
        }
        /// For what the product never sends by itself.
        void send(const Bytes& bytes) { _output->send(common::midi::MidiMessage::sysEx(bytes)); }

    private:
        JournalOutput* _output = nullptr;
        common::midi::JuceMidiBackend _real;
        Journal& _journal;
    };

    /// One session of a product on the real ports.
    struct Bench
    {
        explicit Bench(app::Product product)
        {
            auto service = std::make_unique<settings::InMemorySettingsService>();
            auto chosen = service->allUsersSettings();
            chosen.midiConfig.synthOutputDeviceName = outputName;
            chosen.midiConfig.synthInputDeviceName = inputName;
            chosen.midiConfig.sysexTransmitDelay = transmitDelay;
            chosen.midiConfig.automationTable.clear();
            service->saveSettings(chosen);
            auto ports = std::make_unique<JournalBackend>(journal);
            backend = ports.get();
            auto made = std::make_unique<app::Session>(std::move(ports), std::move(service), loop, "Xplorer", product);
            if (product == app::Product::Plugin)
            {
                plugin = std::make_unique<app::Processor>(std::move(made)); // starts it, as in a host
                session = &plugin->session();
            }
            else
            {
                application = std::move(made);
                session = application.get();
            }
        }
        [[nodiscard]] controller::XpanderController& controller() { return session->controller(); }

        /// As a host does, from its own thread.
        void automate(const std::string& identifier, int value)
        {
            const auto& all = plugin->hostParameters().descriptions();
            const auto found = std::ranges::find(all, identifier, &app::HostParameterDescription::identifier);
            auto& hosted = plugin->hostParameters().hosted(static_cast<std::size_t>(found - all.begin()));
            hosted.setValue(hosted.convertTo0to1(static_cast<float>(value)));
        }
        void deliverFor(std::chrono::milliseconds time)
        {
            for (const auto end = Clock::now() + time; Clock::now() < end;)
            {
                loop->deliver();
                std::this_thread::sleep_for(1ms);
            }
        }
        /// Until nothing has been sent for half a second.
        void deliverUntilSilent()
        {
            std::size_t before = 0;
            do
            {
                before = journal.messages(true).size();
                deliverFor(500ms);
            } while (before != journal.messages(true).size());
        }

        Journal journal; // first: the ports use it to their end
        std::shared_ptr<testing::MessageLoop> loop = std::make_shared<testing::MessageLoop>();
        JournalBackend* backend = nullptr;
        std::unique_ptr<app::Session> application;
        std::unique_ptr<app::Processor> plugin;
        app::Session* session = nullptr;
    };

    std::vector<int> valuesOf(const std::vector<Message>& sent)
    {
        std::vector<int> values;
        for (const auto& each : sent)
        {
            if (each.bytes.size() > VALUE && each.bytes[COMMAND] == PARAMETER_EDIT)
            {
                values.push_back(each.bytes[VALUE]);
            }
        }
        return values;
    }

    double shortestInterval(const std::vector<Message>& sent)
    {
        double shortest = 1e9;
        for (std::size_t i = 1; i < sent.size(); ++i)
        {
            shortest = std::min(shortest, sent[i].milliseconds - sent[i - 1].milliseconds);
        }
        return shortest;
    }

    std::string textOf(const std::vector<int>& values)
    {
        std::string text;
        for (const int value : values)
        {
            text += std::to_string(value) + " ";
        }
        return text;
    }

    /// The last whole patch received is that of the saved memory, and the model has it.
    void checkReceived(Bench& bench, int program)
    {
        const auto received = bench.journal.messages(false);
        const auto last = std::find_if(received.rbegin(), received.rend(),
                                       [](const Message& each) { return each.bytes.size() == PATCH_LENGTH; });
        const auto name = "program " + std::to_string(program);
        if (last == received.rend())
        {
            check(false, name + ": no patch received");
            return;
        }
        check(last->bytes[PROGRAM] == program, name + ": the synth sent program " + std::to_string(last->bytes[PROGRAM]));
        check(last->bytes == savedPatches[program], name + ": the patch received is that of the saved memory");
        model::XpanderTone expected;
        expected.fromByteArray(last->bytes);
        auto shown = bench.controller().patchBytes();
        auto wanted = expected.toByteArray();
        shown[PROGRAM] = wanted[PROGRAM];
        check(shown == wanted, name + ": the editor holds it, name \"" + bench.controller().toneName() + "\"");
        check(bench.controller().currentProgramNumber() == program, name + ": the editor shows this program");
    }

    void v1(Bench& bench)
    {
        check(bench.controller().hasSynthOutput(), "output open");
        bench.deliverFor(2s);
        check(bench.journal.messages(true).empty(),
              "messages sent: " + std::to_string(bench.journal.messages(true).size()));
    }

    void v2(Bench& bench)
    {
        bench.session->start();
        bench.deliverFor(1500ms);
        const auto sent = bench.journal.messages(true);
        for (const auto& each : sent)
        {
            std::cout << "        sent " << juce::String::toHexString(each.bytes.data(), static_cast<int>(each.bytes.size()))
                      << std::endl;
        }
        const auto isCommand = [&](std::size_t at, std::uint8_t command)
        { return sent.size() > at && (sent[at].bytes.front() & 0xF0) == command; };
        check(isCommand(0, 0xB0) && isCommand(1, 0xC0) && isCommand(2, 0xF0) && isCommand(3, 0xF0),
              "all notes off, program change, page, patch request: as before the VST3 work");
        checkReceived(bench, bench.controller().currentProgramNumber());
    }

    void v3(Bench& bench)
    {
        constexpr int FIRST = 20;
        constexpr int LAST = 60;
        const auto sweep = [&](const std::function<void(int)>& move)
        {
            move(FIRST);
            bench.deliverUntilSilent();
            bench.journal.clear();
            for (const auto start = Clock::now(); Clock::now() - start < 1s;)
            {
                const auto elapsed = std::chrono::duration<double>(Clock::now() - start).count();
                move(FIRST + static_cast<int>(elapsed * (LAST - FIRST)));
                std::this_thread::sleep_for(5ms);
            }
            move(LAST);
            bench.deliverUntilSilent();
            const auto sent = bench.journal.messages(true);
            check(shortestInterval(sent) >= transmitDelay - 1.0,
                  "shortest interval " + std::to_string(shortestInterval(sent)) + " ms");
            return valuesOf(sent);
        };
        const auto knob = sweep([&](int value) { bench.controller().setParameter("VCF_FREQ", value); });
        const auto host = sweep([&](int value) { bench.automate("VCF_FREQ", value); });
        std::cout << "        knob " << textOf(knob) << "\n        host " << textOf(host) << std::endl;
        check(!host.empty() && host.back() == LAST, "last value " + std::to_string(host.empty() ? -1 : host.back()));
        check(std::abs(static_cast<int>(knob.size()) - static_cast<int>(host.size())) <= 1,
              std::to_string(host.size()) + " increments, " + std::to_string(knob.size()) + " with the knob");
        check(std::ranges::is_sorted(host), "increments in order");
    }

    void v4(Bench& bench)
    {
        const auto window = std::unique_ptr<juce::AudioProcessorEditor>(bench.plugin->createEditor());
        const auto picture = [&] { return window->createComponentSnapshot(window->getLocalBounds()).getPixelAt(700, 200); };
        const auto others = [&]
        {
            std::vector<int> values;
            for (const auto* name : {"ENV_1_ATTACK", "ENV_2_ATTACK", "ENV_4_ATTACK", "ENV_5_ATTACK", "LFO_1_SPEED"})
            {
                values.push_back(bench.controller().getParameter(name)->value());
            }
            return values;
        };
        const auto before = others();
        const auto shown = picture();
        bench.automate("ENV_3_ATTACK", 41);
        bench.automate("LFO_2_SPEED", 23);
        bench.deliverUntilSilent();
        const auto sent = bench.journal.messages(true);
        const auto isPair = [&](std::size_t at, model::EnumPages page, int value)
        {
            return sent.size() > at + 1 && sent[at].bytes[COMMAND] == PAGE_SELECT
                   && sent[at].bytes[4] == static_cast<std::uint8_t>(page) && sent[at + 1].bytes[COMMAND] == PARAMETER_EDIT
                   && sent[at + 1].bytes[VALUE] == value;
        };
        check(sent.size() == 4, std::to_string(sent.size()) + " messages sent");
        check(isPair(0, model::EnumPages::ENV_3, 41), "page ENV 3, then attack 41");
        check(isPair(2, model::EnumPages::LFO_2, 23), "page LFO 2, then speed 23");
        check(others() == before, "the other instances are unchanged");
        check(picture() == shown, "the window still shows the same page");
    }

    void goTo(Bench& bench, int program)
    {
        bench.session->run([&bench, program]
                           { bench.controller().sendProgramChangeAndGetSinglePatchFromSynth(program); });
        bench.loop->deliverUntilIdle(*bench.session);
        bench.deliverFor(1s);
    }

    /// Random edits of the matrix during the automation of three parameters and
    /// two amounts, from the patch of `program`.
    void editDuringAutomation(Bench& bench, int program)
    {
        constexpr int EDITS = 40;
        constexpr int LAST_DESTINATION = 3;
        constexpr int LAST_SOURCE = 20;
        auto& editor = bench.controller();
        const int none = static_cast<int>(model::EnumModulationSourcesModMatrix::NONE);
        goTo(bench, program);
        testing::SimulatedXpander synth;
        synth.receive(savedPatches[program]);
        bench.journal.clear();

        std::atomic isPlaying{true};
        std::jthread host(
            [&]
            {
                for (int step = 0; isPlaying; ++step)
                {
                    bench.automate("VCF_FREQ", step * 5 % 120);
                    bench.automate("ENV_3_ATTACK", step * 3 % 60);
                    bench.automate("LFO_2_SPEED", step * 7 % 60);
                    bench.automate("MOD_AMNT_SRC_1", step * 9 % 127 - 63);
                    bench.automate("MOD_AMNT_SRC_2", 63 - step * 9 % 127);
                    std::this_thread::sleep_for(400ms);
                }
            });
        std::mt19937 random(16);
        const auto pick = [&random](int first, int last)
        { return std::uniform_int_distribution<int>(first, last)(random); };
        for (int edit = 0; edit < EDITS; ++edit)
        {
            const int number = pick(1, model::constants::MODENTRIES_COUNT);
            const auto entry = editor.getModulationEntryByNumber(number);
            const int source = static_cast<int>(entry.source);
            const int destination = static_cast<int>(entry.destination);
            const int next = pick(0, LAST_DESTINATION);
            const auto isFull = [&editor](int target)
            { return editor.isMaxSourceCountForDestinationReached(static_cast<model::EnumModulationDestinations>(target)); };
            switch (pick(0, 3))
            {
                case 0:
                    if (source != none || !isFull(destination))
                    {
                        editor.changeModulationSource(pick(0, 4) == 0 ? none : pick(0, LAST_SOURCE), entry.amount(),
                                                      entry.quantize(), destination, number);
                    }
                    break;
                case 1:
                    if (next != destination && !isFull(next))
                    {
                        editor.changeModulationDestination(source, entry.amount(), entry.quantize(), destination, next,
                                                           number);
                    }
                    break;
                case 2: editor.changeModulationSourceAmount(source, pick(-63, 63), destination, number); break;
                default: editor.changeModulationSourceQuantize(source, destination, pick(0, 1), number); break;
            }
            bench.deliverFor(300ms);
        }
        isPlaying = false;
        host.join();
        bench.deliverUntilSilent();
        const auto sent = bench.journal.messages(true);
        for (const auto& each : sent)
        {
            synth.receive(each.bytes);
        }
        check(synth.commandsWithoutSource() == 0, "commands to a missing source: " + std::to_string(synth.commandsWithoutSource()));
        check(synth.matrix() == testing::SimulatedXpander::imageOf(editor), "the messages sent rebuild the matrix of the editor");
        check(shortestInterval(sent) >= transmitDelay - 1.0,
              std::to_string(sent.size()) + " messages, shortest interval " + std::to_string(shortestInterval(sent)) + " ms");
        std::cout << "        received meanwhile: " << bench.journal.messages(false).size() << std::endl;
    }

    void v5(Bench& bench)
    {
        editDuringAutomation(bench, 0);
    }

    void v8(Bench& bench)
    {
        goTo(bench, 41);
        bench.automate("VCF_FREQ", 77);
        bench.automate("ENV_2_DECAY", 33);
        bench.deliverUntilSilent();
        // Without the program number, which the editor keeps apart.
        const auto sound = [&]
        {
            auto bytes = bench.controller().patchBytes();
            bytes[PROGRAM] = 0;
            return bytes;
        };
        const auto wanted = sound();
        juce::MemoryBlock project;
        bench.plugin->getStateInformation(project);
        goTo(bench, 42);
        check(sound() != wanted, "another sound before the project is opened");
        bench.journal.clear();
        bench.plugin->setStateInformation(project.getData(), static_cast<int>(project.getSize()));
        bench.deliverFor(2s);
        check(sound() == wanted, "the sound of the project is back in the editor");
        check(bench.controller().currentProgramNumber() == 41, "its program too");
        check(bench.controller().hasSynthOutput(), "its output is open");
        check(bench.journal.messages(true).empty(),
              "messages sent: " + std::to_string(bench.journal.messages(true).size()));
    }

    /// The last patch the synth sent.
    Bytes lastPatch(const Bench& bench)
    {
        Bytes found;
        for (const auto& each : bench.journal.messages(false))
        {
            if (each.bytes.size() == PATCH_LENGTH)
            {
                found = each.bytes;
            }
        }
        return found;
    }

    /// The synth stores what it plays, without a dump of the editor, which would
    /// hide a value lost on the way.
    void v9(Bench& bench)
    {
        constexpr int PROGRAM_USED = 99;
        constexpr std::uint8_t STORE = 0x07;
        const Bytes store{common::midi::SYSEX_START, 0x10, 0x02, STORE, PROGRAM_USED, common::midi::SYSEX_END};
        editDuringAutomation(bench, PROGRAM_USED);
        model::XpanderTone edited;
        edited.fromByteArray(bench.controller().patchBytes());
        const auto image = testing::SimulatedXpander::imageOf(bench.controller());

        bench.backend->send(store);
        bench.deliverFor(500ms);
        goTo(bench, 0); // so that the patch is read from the memory
        bench.journal.clear();
        goTo(bench, PROGRAM_USED);
        const auto stored = lastPatch(bench);
        check(!stored.empty() && stored[PROGRAM] == PROGRAM_USED, "program 99 read back");
        check(stored != savedPatches[PROGRAM_USED], "the synth has stored something else than the saved patch");
        if (!stored.empty())
        {
            model::XpanderTone real;
            real.fromByteArray(stored);
            int different = 0;
            for (const auto& entry : edited.parameterMap())
            {
                const auto isMatrix = entry.name.starts_with("MOD_");
                if (const int value = real.parameterMap().at(entry.name).value();
                    !isMatrix && value != entry.parameter->value())
                {
                    ++different;
                    std::cout << "        " << entry.name << ": editor " << entry.parameter->value() << ", synth " << value
                              << std::endl;
                }
            }
            check(different == 0, "parameters that differ: " + std::to_string(different));
            testing::SimulatedXpander asStored;
            asStored.receive(stored);
            check(asStored.matrix() == image, "the matrix of the synth is that of the editor");
            const auto onSynth = asStored.matrix();
            for (const auto& [page, sources] : image)
            {
                const auto found = onSynth.find(page);
                if (found == onSynth.end() || found->second != sources)
                {
                    std::cout << "        page " << page.first << "/" << page.second << " differs" << std::endl;
                }
            }
        }

        // The dump alone: the synth writes it in the memory. A store command
        // after it would write the sound being played instead.
        goTo(bench, 0);
        bench.backend->send(savedPatches[PROGRAM_USED]);
        bench.deliverFor(500ms);
        goTo(bench, 0);
        bench.journal.clear();
        goTo(bench, PROGRAM_USED);
        check(lastPatch(bench) == savedPatches[PROGRAM_USED], "program 99 has its first content again");
    }

    std::string savedPath;

    void v10(Bench& bench)
    {
        const auto window = std::make_unique<app::MainComponent>(*bench.session);
        const app::DisplayPanel* display = nullptr;
        for (auto* child : window->getChildren())
        {
            display = display == nullptr ? dynamic_cast<const app::DisplayPanel*>(child) : display;
        }
        std::vector<juce::String> seen;
        const auto start = Clock::now();
        window->restoreBank(savedPath);
        while (bench.session->isBusy())
        {
            bench.deliverFor(10ms);
            if (const auto line = display->lines()[0]; seen.empty() || seen.back() != line)
            {
                seen.push_back(line);
            }
        }
        const auto count = std::ranges::count_if(seen, [](const auto& line) { return line.startsWith("SENDING BANK"); });
        const auto isEnd = [](const auto& line) { return line == "SENDING BANK 200/200"; };
        check(count == 200, "steps shown on the display: " + std::to_string(count));
        check(std::ranges::any_of(seen, isEnd), "the last one is 200/200");
        check(!seen.back().startsWith("SENDING"), "the display then shows \"" + seen.back().toStdString() + "\"");
        std::cout << "        " << std::chrono::duration<double>(Clock::now() - start).count() << " s" << std::endl;
        bench.deliverFor(1s);
    }

    void v11(Bench& bench)
    {
        struct Follower final : app::SessionListener
        {
            void onParameterChanged(const std::string&, int) override {}
            void onFullToneChanged() override {}
            void onPageChanged(const controller::PageChangeEvent&) override {}
            void onModulationEntryChanged(const controller::ModulationEntryChangeEvent&) override {}
            void onAllDataDumpProgression(const controller::AllDataDumpProgressionEvent& event) override
            {
                steps += 1;
                isDone = !event.isWaitingForAllDataDumpRequest;
            }
            void onMidiActivity(controller::EnumMidiDevice) override {}
            void onBusyChanged(bool) override {}
            void onNotice(const std::string&) override {}
            void onSendingProgress(int, int) override {}
            void onProjectSoundDiffers(int) override {}
            int steps = 0;
            bool isDone = false;
        } follower;
        bench.session->setListener(&follower);
        const juce::TemporaryFile file(".syx");
        bench.controller().backupAllDataDumpToFile(file.getFile().getFullPathName().toStdString());
        constexpr auto LONGEST = 90s;
        for (const auto start = Clock::now(); !follower.isDone && Clock::now() - start < LONGEST;)
        {
            bench.deliverFor(50ms);
        }
        bench.session->setListener(nullptr);
        check(follower.isDone, "steps received: " + std::to_string(follower.steps));
        juce::MemoryBlock now;
        juce::MemoryBlock saved;
        file.getFile().loadFileAsData(now);
        juce::File(savedPath).loadFileAsData(saved);
        std::size_t different = now.getSize() == saved.getSize() ? 0 : saved.getSize();
        for (std::size_t i = 0; different < saved.getSize() && i < saved.getSize(); ++i)
        {
            different += now[i] == saved[i] ? 0 : 1;
        }
        check(different == 0, "bytes that differ from the saved memory: " + std::to_string(different) + " of "
                                  + std::to_string(saved.getSize()));
    }

    /// How long a note of the host waits in the plugin, then in the driver, while
    /// nothing moves, then while the user moves a knob in the window. [RQ-VST-016]
    void v13(Bench& bench)
    {
        constexpr int NOTES = 100;
        constexpr auto PERIOD = 40ms;
        const auto window = std::unique_ptr<juce::AudioProcessorEditor>(bench.plugin->createEditor());
        window->setVisible(true);
        window->addToDesktop(juce::ComponentPeer::windowHasTitleBar);
        // One scene for each run: the message loop of JUCE runs once in a process.
        const auto chosen = juce::SystemStats::getEnvironmentVariable("XPL_SCENE", "0").getIntValue();
        const std::array<std::string, 3> scenes{"nothing moves", "cutoff moves", "knobs of two pages move"};
        const auto scene = scenes[static_cast<std::size_t>(chosen)];
        {
            bench.deliverUntilSilent();
            bench.journal.noteTimes.clear();
            std::vector<Clock::time_point> played;
            std::atomic isPlaying{true};
            std::jthread host(
                [&]
                {
                    juce::AudioBuffer<float> audio(2, 64);
                    for (int i = 0; i < NOTES; ++i)
                    {
                        juce::MidiBuffer midi;
                        midi.addEvent(i % 2 == 0 ? juce::MidiMessage::noteOn(1, 60, juce::uint8{1})
                                                 : juce::MidiMessage::noteOff(1, 60), 0);
                        played.push_back(Clock::now());
                        bench.plugin->processBlock(audio, midi);
                        for (const auto end = played.back() + PERIOD; Clock::now() < end;)
                        {
                            bench.plugin->processBlock(audio, midi);
                            std::this_thread::sleep_for(2ms);
                        }
                    }
                    isPlaying = false;
                    juce::MessageManager::callAsync([] { juce::MessageManager::getInstance()->stopDispatchLoop(); });
                });
            // The movements come from the message thread, as those of the mouse.
            struct Mover final : juce::Timer
            {
                void timerCallback() override { move(++step); }
                std::function<void(int)> move;
                int step = 0;
            } mover;
            mover.move = [&](int step)
            {
                bench.loop->deliver();
                if (scene != "nothing moves")
                {
                    bench.controller().setParameter("VCF_FREQ", 20 + step % 80);
                }
                if (scene == "knobs of two pages move")
                {
                    bench.controller().setParameter("ENV_1_ATTACK", step % 60);
                }
                window->repaint();
            };
            mover.startTimerHz(60);
            while (isPlaying)
            {
                juce::MessageManager::getInstance()->runDispatchLoop();
            }
            mover.stopTimer();
            host.join();
            bench.deliverFor(100ms);
            const auto& times = bench.journal.noteTimes;
            std::vector<double> waits;
            std::vector<double> sends;
            for (std::size_t i = 0; i < std::min(times.size(), played.size()); ++i)
            {
                waits.push_back(std::chrono::duration<double, std::milli>(times[i].first - played[i]).count());
                sends.push_back(std::chrono::duration<double, std::milli>(times[i].second - times[i].first).count());
            }
            const auto summary = [](std::vector<double> values)
            {
                std::ranges::sort(values);
                const auto at = [&](double part)
                { return std::to_string(values[static_cast<std::size_t>(part * static_cast<double>(values.size() - 1))]).substr(0, 6); };
                return "median " + at(0.5) + "  9 of 10 under " + at(0.9) + "  longest " + at(1.0) + " ms";
            };
            std::cout << "    " << scene << ", " << times.size() << " notes\n        in the plugin  " << summary(waits)
                      << "\n        in the driver  " << summary(sends) << std::endl;
        }
    }

    /// Opens a project on program 41, the same as on the synth or not.
    void openProject(bool isSame)
    {
        constexpr int PROGRAM_READ = 41;
        struct Window final : app::SessionListener
        {
            void onParameterChanged(const std::string&, int) override {}
            void onFullToneChanged() override {}
            void onPageChanged(const controller::PageChangeEvent&) override {}
            void onModulationEntryChanged(const controller::ModulationEntryChangeEvent&) override {}
            void onAllDataDumpProgression(const controller::AllDataDumpProgressionEvent&) override {}
            void onMidiActivity(controller::EnumMidiDevice) override {}
            void onBusyChanged(bool) override {}
            void onNotice(const std::string& text) override { std::cout << "        notice: " << text << std::endl; }
            void onSendingProgress(int, int) override {}
            void onProjectSoundDiffers(int) override { ++questions; }
            int questions = 0;
        } window;
        std::cout << (isSame ? "    same sound" : "    another sound") << std::endl;
        Bench bench(app::Product::Plugin);
        bench.session->setListener(&window);
        model::XpanderTone project;
        project.fromByteArray(savedPatches[PROGRAM_READ]);
        auto& cutoff = project.parameterMap().at("VCF_FREQ");
        cutoff.setValue(isSame ? cutoff.value() : (cutoff.value() + 40) % 100);
        app::ProjectState state;
        state.patch = project.toByteArray();
        state.programNumber = PROGRAM_READ;
        state.midi = bench.session->settingsService().allUsersSettings().midiConfig;
        const auto text = app::toText(state);
        bench.plugin->setStateInformation(text.toRawUTF8(), static_cast<int>(text.getNumBytesAsUTF8()));
        bench.loop->deliverUntilIdle(*bench.session);
        bench.deliverFor(500ms);
        const auto sent = bench.journal.messages(true);
        check(std::ranges::none_of(sent, [](const Message& each) { return each.bytes.size() == PATCH_LENGTH; }),
              "no patch among the " + std::to_string(sent.size()) + " messages sent");
        const auto received = bench.journal.messages(false);
        check(std::ranges::any_of(received, [](const Message& each) { return each.bytes == savedPatches[PROGRAM_READ]; }),
              "the synth sent program 41, equal to the saved memory");
        check(window.questions == (isSame ? 0 : 1), "questions: " + std::to_string(window.questions));
        check(bench.controller().getParameter("VCF_FREQ")->value() == cutoff.value(), "the editor keeps the project");
        bench.session->setListener(nullptr);
        bench.journal.write("V12.log");
    }

    void v12(Bench&)
    {
        openProject(true);
        openProject(false);
    }

    /// Heard by a human: a chord, the same held by the pedal alone, then a chord
    /// cut by the closing of the output.
    void v7(Bench& bench)
    {
        constexpr std::uint8_t VELOCITY = 100;
        constexpr int HOLD_PEDAL = 64;
        const std::vector chord{48, 55, 60, 64};
        juce::AudioBuffer<float> audio(2, 64);
        const auto play = [&](const std::vector<juce::MidiMessage>& messages)
        {
            juce::MidiBuffer midi;
            for (const auto& message : messages)
            {
                midi.addEvent(message, 0);
            }
            bench.plugin->processBlock(audio, midi);
        };
        const auto notes = [&](bool isOn)
        {
            std::vector<juce::MidiMessage> all;
            for (const int note : chord)
            {
                all.push_back(isOn ? juce::MidiMessage::noteOn(1, note, VELOCITY) : juce::MidiMessage::noteOff(1, note));
            }
            return all;
        };
        std::cout << "    1. chord held for 3 s" << std::endl;
        play(notes(true));
        bench.deliverFor(3s);
        std::cout << "    2. keys released, pedal down: it goes on for 2 s" << std::endl;
        play({juce::MidiMessage::controllerEvent(1, HOLD_PEDAL, 127)});
        play(notes(false));
        bench.deliverFor(2s);
        std::cout << "    3. pedal up: silence for 2 s" << std::endl;
        play({juce::MidiMessage::controllerEvent(1, HOLD_PEDAL, 0)});
        bench.deliverFor(2s);
        std::cout << "    4. chord held for 3 s, then the output is closed: silence" << std::endl;
        play(notes(true));
        bench.deliverFor(3s);
        auto chosen = bench.session->settingsService().allUsersSettings();
        chosen.midiConfig.synthOutputDeviceName.clear();
        bench.session->settingsService().saveSettings(chosen);
        bench.session->applySettings();
        int held = 0;
        for (const auto& each : bench.journal.messages(true))
        {
            const int command = each.bytes.front() & 0xF0;
            held += command == 0x90 ? 1 : command == 0x80 ? -1 : 0;
        }
        check(held == 0, "notes started and not ended: " + std::to_string(held));
        check(!bench.controller().hasSynthOutput(), "output closed");
    }

    void v6(Bench& bench)
    {
        auto& editor = bench.controller();
        const auto run = [&](const std::string& name, int program, const std::function<void()>& command)
        {
            std::cout << "    " << name << std::endl;
            bench.journal.clear();
            const auto start = Clock::now();
            bench.session->run(command);
            const auto call = std::chrono::duration<double, std::milli>(Clock::now() - start).count();
            check(call < 50.0, "the call returned in " + std::to_string(call) + " ms");
            bench.loop->deliverUntilIdle(*bench.session);
            const auto whole = std::chrono::duration<double, std::milli>(Clock::now() - start).count();
            std::cout << "        command done after " << whole << " ms" << std::endl;
            bench.deliverFor(1s);
            checkReceived(bench, program);
        };
        run("go to 41", 41, [&] { editor.sendProgramChangeAndGetSinglePatchFromSynth(41); });
        run("next", 42, [&] { editor.increaseCurrentProgramNumber(); });
        run("previous", 41, [&] { editor.decreaseCurrentProgramNumber(); });
        run("go to 0", 0, [&] { editor.sendProgramChangeAndGetSinglePatchFromSynth(0); });
    }
}

int main(int count, char** arguments)
{
    constexpr int FIRST_CASE = 4;
    if (count <= FIRST_CASE)
    {
        std::cout << "xpl_hardware_validation <output> <input> <saved memory .syx> <case>..." << std::endl;
        return 1;
    }
    const juce::ScopedJuceInitialiser_GUI juceInit;
    transmitDelay = juce::SystemStats::getEnvironmentVariable("XPL_DELAY", juce::String(transmitDelay)).getIntValue();
    std::cout << "transmit delay " << transmitDelay << " ms" << std::endl;
    outputName = arguments[1];
    inputName = arguments[2];
    savedPath = arguments[3];
    std::ifstream saved(arguments[3], std::ios::binary);
    const Bytes memory(std::istreambuf_iterator<char>(saved), {});
    for (const auto& frame : common::midi::SysexStreamIterator::allMessages(memory))
    {
        if (frame.size() == PATCH_LENGTH)
        {
            savedPatches[frame[PROGRAM]] = frame;
        }
    }
    if (savedPatches.size() != static_cast<std::size_t>(model::constants::SINGLE_TONES_MAX_COUNT))
    {
        std::cout << "The saved memory is not complete: no test runs." << std::endl;
        return 1;
    }
    const std::map<std::string, std::pair<app::Product, void (*)(Bench&)>> cases{
        {"V1", {app::Product::Plugin, v1}}, {"V2", {app::Product::Application, v2}}, {"V3", {app::Product::Plugin, v3}},
        {"V4", {app::Product::Plugin, v4}}, {"V5", {app::Product::Plugin, v5}},      {"V6", {app::Product::Plugin, v6}},
        {"V7", {app::Product::Plugin, v7}},       {"V8", {app::Product::Plugin, v8}},
        {"V9", {app::Product::Plugin, v9}},       {"V10", {app::Product::Plugin, v10}},
        {"V11", {app::Product::Plugin, v11}},     {"V12", {app::Product::Plugin, v12}},
        {"V13", {app::Product::Plugin, v13}}};
    for (int i = FIRST_CASE; i < count; ++i)
    {
        const std::string name = arguments[i];
        const auto found = cases.find(name);
        if (found == cases.end())
        {
            std::cout << name << ": unknown case" << std::endl;
            return 1;
        }
        std::cout << name << std::endl;
        Bench bench(found->second.first);
        found->second.second(bench);
        bench.journal.write(name + ".log");
    }
    std::cout << (failureCount == 0 ? "all right" : std::to_string(failureCount) + " wrong") << std::endl;
    return failureCount == 0 ? 0 : 1;
}
