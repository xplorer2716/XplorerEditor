#pragma once

// The multi patch being edited, and everything sent for it. Owned by
// XpanderController, which keeps the ports and the transmit queue.
// [RQ-MLT-001, RQ-MLT-003, RQ-MLT-009, RQ-MLT-010, RQ-MLT-012,
//  ADR-MLT-001 (DEC-MLT-004, DEC-MLT-005, DEC-MLT-006, DEC-MLT-008)]

#include "xplorer/controller/MessageSequence.hpp"
#include "xplorer/controller/PanelState.hpp"
#include "xplorer/model/XpanderMultiPatch.hpp"
#include "xplorer/settings/AllUsersSettings.hpp"

#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace xplorer::controller
{
    /// Every operation gives its messages to the queue and returns at once.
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
        };

        explicit MultiPatchEditor(Link link) : _link(std::move(link)) {}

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
        /// Edit made by the user. Not stored. [RQ-MLT-010]
        void setValue(const std::string& settingName, int value);
        /// True from an edit to the next storage or selection. [RQ-MLT-013]
        [[nodiscard]] bool isEdited() const;

        /// Writes the whole patch in the memory, by a dump that names its place:
        /// the store message could write a single patch. Then selects it. [RQ-MLT-012]
        void store(int number);
        /// Stores under the current number with this name. [RQ-MLT-009]
        void rename(std::string_view name);

        /// Called by the sending thread at each tick: gives to the queue what
        /// changed since. [DEC-MLT-005]
        void scanChanges();

    private:
        using Steps = std::vector<MessageSequence::Step>;

        // All with the lock held.
        void addButton(Steps& steps, int button);
        void addWayToMultiPatch(Steps& steps);
        void addSelection(Steps& steps, int number);
        void send(Steps steps);
        void sendVoicePatch(const model::XpanderVoicePatchParameter& parameter);
        void forgetChanges();

        const Link _link;
        model::XpanderMultiPatch _patch;
        /// Also keeps the order: a selection cannot come between the scan of an
        /// edit and its place in the queue.
        mutable std::mutex _mutex;
        PanelState _panel;
        std::optional<int> _number; ///< none before the first selection
        bool _isEdited = false;
    };
}
