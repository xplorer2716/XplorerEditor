#pragma once

// Main window content: logical canvas scaled uniformly into the window, the
// vector-drawn background (BackgroundRenderer), and the bound controls placed
// from the extracted table. [RQ-GUI-001, RQ-GUI-005, RQ-GUI-037, ADR-JUC-006, ADR-JUC-013]

#include "BoundControls.hpp"
#include "DesignTokens.hpp"
#include "DisplayPanel.hpp"
#include "ModeTabs.hpp"
#include "VfdDisplayHelper.hpp"
#include "ModMatrixPanel.hpp"
#include "MultiPanel.hpp"
#include "PageFamilyBlock.hpp"
#include "PianoWindow.hpp"
#include "XplorerLookAndFeel.hpp"

#include <map>

#include "xplorer/app/KnobPresetValues.hpp"
#include "xplorer/app/ModeCommands.hpp"
#include "xplorer/app/ParameterBindingRegistry.hpp"
#include "xplorer/app/Session.hpp"
#include "xplorer/controller/XpanderController.hpp"
#include "xplorer/settings/SettingsService.hpp"

#include <juce_gui_extra/juce_gui_extra.h>

#include <array>
#include <cmath>
#include <memory>
#include <vector>

namespace xplorer::app
{
    /// Resizes `window` to a View-menu scale and re-centres it. One
    /// implementation, two callers (the launch size in Main.cpp and the menu
    /// handler here), so the size and the centring are stated once.
    /// [RQ-SCL-001, RQ-SCL-002, ADR-JUC-025 (DEC-JUC-063, DEC-JUC-064)]
    void applyWindowScale(juce::ResizableWindow& window, float scale);

    /// Places the logical canvas in `area`, as large as its proportions allow.
    /// [RQ-GUI-005, RQ-VST-019]
    /// @param height the canvas, and what is drawn under it at its scale
    [[nodiscard]] juce::AffineTransform canvasTransform(juce::Rectangle<int> area, int height = LOGICAL_CANVAS_HEIGHT);

    class MainComponent final : public juce::Component,
                                public juce::MenuBarModel,
                                private SessionListener
    {
    public:
        /// Shows `session`, which must outlive it. [RQ-VST-003]
        explicit MainComponent(Session& session);
        ~MainComponent() override;

        void paint(juce::Graphics& g) override;

        // MenuBarModel (File / Patch / View / Tools / Help). [RQ-GUI-008,
        // RQ-SCL-002, RQ-SCL-003]
        juce::StringArray getMenuBarNames() override;
        juce::PopupMenu getMenuForIndex(int index, const juce::String& name) override;
        void menuItemSelected(int menuItemId, int topLevelMenuIndex) override;

        /// The reference's menu shortcuts, dispatched to the very same
        /// `menuItemSelected` a click goes through, so a key and a click can
        /// never diverge in what they do. Returns false for anything not in
        /// the table, leaving child components (e.g. PageSelectorButton's own
        /// Ctrl+C/Ctrl+V, RQ-GUI-027) to handle their own keys.
        /// [RQ-GUI-008, ADR-JUC-032 (DEC-JUC-099)]
        bool keyPressed(const juce::KeyPress& key) override;

        /// Double-clicking the VFD opens the rename dialog, the same one the
        /// Patch > Rename menu item opens. DisplayPanel passes clicks through
        /// (setInterceptsMouseClicks(false, false)), so the double click lands
        /// here rather than on the display itself. [RQ-GUI-025]
        void mouseDoubleClick(const juce::MouseEvent& event) override;
        /// About, by a right click on the background of a plugin. [RQ-VST-018]
        void mouseDown(const juce::MouseEvent& event) override;

        /// Loads a .syx file, dispatching by detected type (single tone ->
        /// load & transmit; all-data dump -> confirm then restore with
        /// progress; unknown -> warning). Shared by the File menu and the
        /// drag & drop target. Port of FileOperationsManager.LoadSysexFileByType.
        /// [RQ-MOD-043, RQ-CTL-001]
        void loadSysexFileByType(const juce::String& filePath);

        /// Sends a bank to the synth, whose patches it overwrites: the user has
        /// confirmed. [RQ-GUI-026, RQ-GUI-084]
        void restoreBank(const std::string& path);

        /// Receives the whole memory of the synth into a file. [RQ-CTL-005, RQ-GUI-084]
        void backupBank(const std::string& path);
        /// Receives its single patches, one file each. [RQ-CTL-004, RQ-GUI-084]
        void receiveSinglePatches(const std::string& folder);

        /// Shows the editor of a mode and puts the Xpander in it. Nothing while a
        /// bank is exchanged. [RQ-MLT-001, ADR-MLT-002 (DEC-MLT-011)]
        void chooseMode(EditorMode mode);
        [[nodiscard]] EditorMode shownMode() const { return _shownMode; }
        [[nodiscard]] bool isMultiAvailable() const; // [RQ-MLT-015]
        /// Called after each change of mode, by the tab or by the panel. [RQ-MLT-002]
        std::function<void()> onModeShown;

    private:
        /// What is being received: its events do not say. [RQ-GUI-084]
        struct Reception
        {
            juce::String title = "Single patches"; ///< of its messages
            juce::String transfer = "RECEIVING";   ///< on the VFD
            int total = model::constants::SINGLE_TONES_MAX_COUNT;
            std::string destination;
            int received = 0;
        };
        void receive(Reception reception, const std::function<void(const std::string&)>& request);
        void giveUpReception();
        void placeFixedBlockControls();
        void placeStaticLabels();
        void createPageFamilyBlocks();
        void createShortcutButtonsAndDisplay();
        // SessionListener [RQ-VST-003]
        void onParameterChanged(const std::string& parameterName, int value) override;
        void onFullToneChanged() override;
        void onPageChanged(const controller::PageChangeEvent& event) override;
        void onModulationEntryChanged(const controller::ModulationEntryChangeEvent& event) override;
        void onAllDataDumpProgression(const controller::AllDataDumpProgressionEvent& event) override;
        void onMidiActivity(controller::EnumMidiDevice device) override;
        void onBusyChanged(bool isBusy) override;
        void onNotice(const std::string& text) override;
        void onProjectReplaced() override;
        void onSendingProgress(int done, int total) override;
        void onProjectSoundDiffers(int programNumber) override;
        void onMultiModeChanged() override; // [RQ-MLT-002]
        void onMultiPatchChanged() override; // [RQ-MLT-003, RQ-MLT-011]
        void onSinglePatchNameChanged(int number) override; // [RQ-MLT-005]

        // the commands that have a version for each mode, and the others [RQ-MLT-021]
        [[nodiscard]] bool isAvailable(MenuItem item) const;
        void showAvailableButtons();
        void stepPatch(int step);
        /// Asks before edits are lost. [RQ-MLT-003, RQ-MLT-013]
        void chooseMultiPatch(int number);
        void selectMultiPatch(int number);
        void storeMultiPatch(int number);
        void renameMultiPatch(const std::string& name);
        void tellMultiPatchIsRead(bool isDone);
        void lookForMissingAnswer();

        void createMultiPanel();
        void showEditor(EditorMode mode);

        void openSettingsDialog();
        void showSettingsWindow();
        void spreadShortcutButtons();
        void synchronizeWithSynth();
        void showAbout();
        /// The window's current content width, or 0 when not yet parented —
        /// what DEC-JUC-066 ticks the View menu against.
        [[nodiscard]] int currentWindowWidth() const;
        /// The top-level window, or nullptr before the component is parented.
        [[nodiscard]] juce::ResizableWindow* topLevelWindow() const;
        void updateLedColour(int argb);
        void updateBlockPalette(const BlockPalette& palette); // [RQ-DSN-095, ADR-JUC-020]
        void backupAllData();
        void restoreAllData();
        void getAllSinglePatchesFromSynth();
        void onControlHovered(juce::Component* component); // matrix highlight [RQ-GUI-018]
        /// Sets the knob under the pointer to one of its preset values when
        /// `key` is one of the resolved preset keys. Returns false whenever
        /// the gesture does not apply — no knob hovered, a modifier held, an
        /// unbound key — so the press carries on to the menu shortcuts.
        /// [RQ-GUI-079, RQ-GUI-080, ADR-JUC-037 (DEC-JUC-125)]
        bool applyPresetKeyToHoveredKnob(const juce::KeyPress& key);
        /// Shared by the Patch > Rename menu item and the VFD double-click so
        /// the two triggers can never diverge in what they do. [RQ-GUI-025]
        /// Renames the multi patch in multi mode. [RQ-MLT-009]
        void showRenameDialogForCurrentTone();
        /// Display character test on both Xpander and app VFD: letters and
        /// symbols for visual alignment verification. [RQ-GUI-082]
        void displayCharacterTest();
        /// Shared by the shortcut button and the Patch menu item, following the
        /// rename idiom above: one implementation per action, two triggers.
        /// [RQ-QLT-005]
        void showGotoPatchDialog();
        void showStorePatchDialog();
        void showSavePatchDialog(); // [RQ-QLT-018, TASK-QLT-018]

        // Forwards knob/selector hover to the matrix highlight. A dedicated
        // MouseListener (not MainComponent itself) avoids clashing with the
        // component's own mouseEnter/Exit. [RQ-GUI-018, ADR-JUC-010]
        struct HoverHighlighter final : juce::MouseListener
        {
            std::function<void(juce::Component*)> onEnter;
            std::function<void()> onExit;
            void mouseEnter(const juce::MouseEvent& e) override
            {
                if (onEnter)
                {
                    onEnter(e.eventComponent);
                }
            }
            void mouseExit(const juce::MouseEvent&) override
            {
                if (onExit)
                {
                    onExit();
                }
            }
        };
        HoverHighlighter _hover;
        std::map<juce::Component*, std::string> _selectorSourceId;

        // Which character each preset-key position produces on the layout that
        // was active at startup. Resolved ONCE, like the piano window's
        // mapping and for the same owner decision (DEC-JUC-117): a user
        // switching layout mid-session re-launches. Empty when the platform
        // could not start a query, which disables the gesture rather than
        // binding it to guessed characters. [RQ-GUI-080, ADR-JUC-037]
        std::vector<ResolvedPresetKey> _presetKeys;

        Session& _session;
        controller::XpanderController& _controller;
        settings::ISettingsService& _settingsService;
        std::unique_ptr<ParameterBindingRegistry> _registry;
        std::vector<std::unique_ptr<juce::Component>> _controls;
        std::vector<std::unique_ptr<PageFamilyBlock>> _familyBlocks;
        std::unique_ptr<ModMatrixPanel> _matrixPanel;

        /// One look for the windows of the process, gone with the last one: a
        /// host can show several plugins. [RQ-VST-022, ADR-VST-001 (DEC-VST-011)]
        struct SharedLook
        {
            SharedLook();
            ~SharedLook();
            SharedLook(const SharedLook&) = delete;
            SharedLook& operator=(const SharedLook&) = delete;
            XplorerLookAndFeel lookAndFeel;
        };
        juce::SharedResourcePointer<SharedLook> _sharedLook;
        XplorerLookAndFeel* _lookAndFeel;
        juce::Component::SafePointer<juce::DialogWindow> _settingsDialog;
        juce::ScopedMessageBox _projectQuestion; // goes with the window [RQ-VST-011]
        DisplayPanel _display;
        std::unique_ptr<VfdDisplayHelper> _vfd;
        std::vector<std::unique_ptr<juce::Button>> _shortcutButtons;
        std::map<std::string, std::function<void()>, std::less<>> _shortcutActions;
        std::unique_ptr<juce::FileChooser> _fileChooser;
        std::unique_ptr<PianoWindow> _pianoWindow;
        Reception _reception;
        juce::TimedCallback _receptionSilence{[this] { giveUpReception(); }}; // [RQ-GUI-084]

        // MIDI traffic LED panel (LedPanelControl port): three round lamps —
        // automation-in green, synth-in blue, synth-out red — each holding
        // ~100 ms past the last event of its source, retriggered by traffic.
        // The 30 ms decay timer only runs while a LED is lit. A lit lamp shows
        // a radial glow beneath its body; the extracted panel is only 8 px
        // tall and has no room for one, so this component's bounds are the
        // panel expanded by ledGlowMarginPx() on every side (the one place in
        // the app where a component's bounds differ from its control-table
        // spec) and paint() re-derives the un-inflated panel area from its own
        // bounds so no lamp moves when the margin changes.
        // [RQ-GUI-022, RQ-GUI-056, ADR-JUC-008, ADR-JUC-031 (DEC-JUC-095,
        // DEC-JUC-097)]
        class LedPanelComponent final : public juce::Component, private juce::Timer
        {
        public:
            LedPanelComponent();
            void flash(controller::EnumMidiDevice device);
            void paint(juce::Graphics& g) override;

        private:
            static constexpr int LED_COUNT = 3;
            /// Lamp order, left to right, as the reference LedPanelControl has
            /// it. flash()'s device mapping and paint()'s colour array are both
            /// indexed by these, which is what keeps the two orderings aligned.
            /// [RQ-GUI-022, RQ-GUI-056, RQ-QLT-007]
            static constexpr std::size_t LED_INDEX_AUTOMATION_IN = 0;
            static constexpr std::size_t LED_INDEX_SYNTH_IN = 1;
            static constexpr std::size_t LED_INDEX_SYNTH_OUT = 2;
            static constexpr int HOLD_MILLISECONDS = tokens::semantic::indicatorHoldMs;
            static constexpr int TICK_MILLISECONDS = 30;

            void timerCallback() override;

            std::array<juce::int64, LED_COUNT> _litUntil{}; // 0 = dark
        };
        LedPanelComponent _midiLed;
        EditorMode _shownMode = EditorMode::Single; // [RQ-MLT-001]
        std::unique_ptr<MultiPanel> _multiPanel; ///< none in a plugin [RQ-MLT-015]
        juce::TimedCallback _multiAnswer{[this] { lookForMissingAnswer(); }}; // [RQ-MLT-003]
        std::vector<juce::Component*> _singleControls; ///< those that it replaces [DEC-MLT-013]
        juce::Component _shield; // takes the clicks while the session is busy [RQ-VST-025]
    };

    /// How far LedPanelComponent's bounds must extend past its extracted
    /// _ledPanelControl rect on every side so a lit lamp's glow is never
    /// clipped by its own component bounds -- the full glow radius, which is
    /// also the largest distance any lamp centre is from that rect's edge in
    /// practice, so this stays generous rather than tightly fitted per lamp.
    /// [RQ-GUI-056, ADR-JUC-031 (DEC-JUC-097)]
    [[nodiscard]] inline int ledGlowMarginPx() noexcept
    {
        const float radius = static_cast<float>(tokens::component::indicatorSize) * 0.5F
                            * tokens::component::indicatorGlowRadius;
        return static_cast<int>(std::ceil(radius));
    }

    /// Resizable host: a menu bar strip on top, the uniformly-scaled canvas
    /// below, and the tabs of the modes under it. [RQ-MLT-001, ADR-MLT-002 (DEC-MLT-011)]
    /// Also the window-wide drop target for .syx files (reference
    /// MainForm AllowDrop). [RQ-GUI-008, RQ-GUI-005]
    class ScaledCanvasComponent final : public juce::Component,
                                        public juce::FileDragAndDropTarget
    {
    public:
        explicit ScaledCanvasComponent(Session& session);
        ~ScaledCanvasComponent() override;

        void resized() override;
        void paint(juce::Graphics& g) override;

        /// Menu shortcuts must work whatever has focus, including nothing.
        /// JUCE routes a key to the focused component and bubbles it UP the
        /// parent chain, so with no focus it stops at this content component
        /// and never reaches `_canvas` below it — hence this forward.
        /// [RQ-GUI-008, ADR-JUC-032 (DEC-JUC-099)]
        bool keyPressed(const juce::KeyPress& key) override;

        bool isInterestedInFileDrag(const juce::StringArray& files) override;
        void filesDropped(const juce::StringArray& files, int x, int y) override;

    private:
        void refreshTabs();

        MainComponent _canvas;
        juce::MenuBarComponent _menuBar;
        ModeTabs _modeTabs;
        juce::TooltipWindow _tooltips{this}; // why a tab is disabled [RQ-MLT-015]
    };
}
