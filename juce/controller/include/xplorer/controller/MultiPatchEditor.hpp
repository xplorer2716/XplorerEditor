#pragma once

// The multi patch being edited, and everything sent for it. Owned by
// XpanderController, which keeps the ports and the transmit queue.
// [RQ-MLT-001, RQ-MLT-002, RQ-MLT-003, RQ-MLT-009, RQ-MLT-010, RQ-MLT-011,
//  RQ-MLT-012, RQ-MLT-017, ADR-MLT-001 (DEC-MLT-004 to DEC-MLT-009)]

#include "xplorer/controller/MessageSequence.hpp"
#include "xplorer/controller/PanelState.hpp"
#include "xplorer/model/XpanderMultiPatch.hpp"
#include "xplorer/settings/AllUsersSettings.hpp"

#include <chrono>
#include <deque>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace xplorer::controller
{
    /// Every operation gives its messages to the queue and returns at once. Off
    /// until setEnabled(): a plugin, or an application for a Matrix-12, neither
    /// sends nor follows anything of the multi mode. [RQ-MLT-015]
    class MultiPatchEditor
    {
    public:
        /// What the editor needs of its controller.
        struct Link
        {
            /// Puts an entry at the end of the transmit queue.
            std::function<void(std::unique_ptr<midiapp::model::AbstractParameter>)> enqueue;
            std::function<int()> midiChannel; ///< from 0
            std::function<const settings::AllUsersSettings::MidiConfiguration&()> settings;
            /// Called without any lock, from the thread of the change.
            std::function<void()> modeChanged;  ///< by the panel
            std::function<void()> patchChanged; ///< a dump read, or an edit of the panel
        };

        explicit MultiPatchEditor(Link link) : _link(std::move(link)) {}

        /// What the panel shows is not known any more after it. [RQ-MLT-015]
        void setEnabled(bool isEnabled);
        [[nodiscard]] bool isEnabled() const;
        /// In multi mode: what comes from the synth and from the automation input
        /// is for this patch, and not for the single one. [RQ-MLT-017, DEC-MLT-009]
        [[nodiscard]] bool isActive() const;

        /// Goes to the multi mode. The first time, selects the patch of the
        /// settings; later, the Xpander kept its own. [RQ-MLT-001, RQ-MLT-003]
        void enterMulti();
        /// Goes to the single mode; the edits stay in the Xpander. [RQ-MLT-001]
        void enterSingle();
        [[nodiscard]] PanelState::Mode mode() const;

        /// Selects a stored patch and asks for it. The edits not stored are
        /// lost, here and in the Xpander. Wraps within 0 to 99. [RQ-MLT-003]
        void selectPatch(int number);
        [[nodiscard]] int currentNumber() const;

        [[nodiscard]] const model::XpanderMultiPatch& patch() const { return _patch; }
        /// Edit made by the user. Not stored. False, without any change, while
        /// the patch selected is not read yet. [RQ-MLT-010]
        bool setValue(const std::string& settingName, int value);
        /// From a selection to its answer, or until it will not come. [RQ-MLT-003]
        [[nodiscard]] bool isLoading() const;
        /// True once for an answer that did not come: the former values stay. [RQ-MLT-003]
        [[nodiscard]] bool takeMissingAnswer();
        /// True from an edit to the next storage or selection. [RQ-MLT-013]
        [[nodiscard]] bool isEdited() const;

        /// Writes the whole patch in the memory, by a dump that names its place:
        /// the store message could write a single patch. Then selects it. False,
        /// and nothing is written, while the patch is not read yet. [RQ-MLT-012]
        bool store(int number);
        /// Stores under the current number with this name. [RQ-MLT-009]
        bool rename(std::string_view name);

        // --- what comes from the Xpander, on the thread of its input. None is
        // sent back. [RQ-MLT-002, RQ-MLT-011, DEC-MLT-009]
        void receiveButtons(int buttons);
        /// The single patch of the voices selected, else a multi patch.
        void receiveProgramChange(int number);
        /// The same for the + and - keys, which do not tell the number.
        void receiveProgramStep(int step);
        /// A control of the panel on a page; a page of another kind is ignored.
        void receiveEdit(int page, int subPage, std::span<const std::uint8_t> message);
        /// Taken when it is the patch that was asked. [RQ-MLT-014]
        void receiveDump(std::span<const std::uint8_t> dump);
        /// True for a message of ours that the Xpander sends back, when its ECHO
        /// is on: it must not pass for a button pressed. [FACT-MSR-068]
        [[nodiscard]] bool isEcho(const common::midi::MidiMessage& message);
        /// Called by the sending thread for each message of a sequence.
        void noteSent(const common::midi::MidiMessage& message);

        /// Both called by the sending thread at each tick, before and after its scan
        /// of the single patch. What was asked before the first goes to the queue at
        /// the second, then the changes: an edit of the single patch made before
        /// the multi mode was entered has thus been scanned, and leaves first.
        /// [DEC-MLT-005, DEC-MLT-006]
        void beginTick();
        void scanChanges();
        /// Something asked is not in the queue yet.
        [[nodiscard]] bool isWaitingForTick() const;

    private:
        using Steps = std::vector<MessageSequence::Step>;

        // All with the lock held.
        void addButton(Steps& steps, int button);
        void addWayToMultiPatch(Steps& steps);
        void addSelection(Steps& steps, int number);
        void addRequest(Steps& steps, int number);
        void askSelected(int number);
        void send(Steps steps);
        void collectChanges();
        void ask(std::unique_ptr<midiapp::model::AbstractParameter> entry);
        void emptyOutbox();
        void sendVoicePatch(const model::XpanderVoicePatchParameter& parameter);
        void forgetChanges();
        [[nodiscard]] bool isWaitingForDump() const;

        const Link _link;
        model::XpanderMultiPatch _patch;
        /// Also keeps the order: a selection cannot come between the scan of an
        /// edit and its place in the queue.
        mutable std::mutex _mutex;
        PanelState _panel;
        struct Asked
        {
            std::unique_ptr<midiapp::model::AbstractParameter> entry;
            unsigned tick = 0; ///< during which it was asked
        };
        std::vector<Asked> _outbox;
        unsigned _tick = 0;
        std::optional<int> _number; ///< none before the first selection
        bool _isEdited = false;
        bool _isEnabled = false;

        using Clock = std::chrono::steady_clock;
        struct Awaited
        {
            int number = 0;
            Clock::time_point until;
        };
        std::optional<Awaited> _awaited;
        struct Sent
        {
            std::vector<std::uint8_t> bytes;
            Clock::time_point until;
        };
        std::mutex _sentMutex;
        std::deque<Sent> _sent;
    };
}
