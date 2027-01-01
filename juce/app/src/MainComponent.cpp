#include "MainComponent.hpp"

#include "ShortcutIcons.hpp"

#include "SessionFactory.hpp"
#include "BackgroundRenderer.hpp"
#include "BinaryData.h"
#include "DesignTokens.hpp"
#include "Dialogs.hpp"
#include "PianoKeyboardLayoutQuery.hpp"
#include "SettingsDialog.hpp"
#include "midiapp/service/FileUtils.hpp"
#include "midiapp/service/Logger.hpp"
#include "xpl/util/EnumUtils.hpp"
#include "xplorer/app/ControlMetadata.hpp"
#include "xplorer/app/ControlTable.hpp"
#include "xplorer/app/MenuIds.hpp"
#include "xplorer/app/ModulationHighlight.hpp"
#include "xplorer/model/XpanderConstants.hpp"

#include <juce_core/juce_core.h>

#include <algorithm>
#include <stdexcept>

namespace xplorer::app
{
    namespace
    {
        /// A shortcut key. juce::Button already owns the hit testing, the
        /// keyboard handling and the hover/down state machine, so the vector
        /// treatment is exactly one overridden paint — nothing else about the
        /// eight buttons changes when they stop being bitmaps.
        /// [RQ-GUI-063, ADR-GUI-001 (DEC-GUI-001-A, DEC-GUI-001-B)]
        class ShortcutButton final : public juce::Button
        {
        public:
            ShortcutButton(const juce::String& name, ShortcutIcon icon)
                : juce::Button(name), _icon(icon)
            {
            }

            void paintButton(juce::Graphics& g, bool isHovered, bool isDown) override
            {
                // Muted as a whole, without hover. [RQ-MLT-021, RQ-DSN-032]
                g.beginTransparencyLayer(isEnabled() ? 1.0F : tokens::component::disabledAlpha);
                // Read at paint time, not cached: the accent is user-themeable and
                // a live preview mutates the LookAndFeel in place. [ADR-JUC-020]
                const auto* lookAndFeel = dynamic_cast<XplorerLookAndFeel*>(&getLookAndFeel());
                const auto accent = lookAndFeel != nullptr ? lookAndFeel->ledColour()
                                                           : tokens::semantic::indicatorSynthIn;
                paintShortcutButton(g, getLocalBounds().toFloat(), _icon, accent, isHovered && isEnabled(), isDown);
                g.endTransparencyLayer();
            }

        private:
            ShortcutIcon _icon;
        };
    }

    namespace
    {
        // Shortcut-button control ids, from the reference control table. Each
        // is a key into _shortcutActions AND the id matched against the control
        // table for geometry, so a typo at one site yields a
        // default-constructed empty action and a button that silently does
        // nothing. Declared once for all three uses. [RQ-QLT-004]
        constexpr const char* SHORTCUT_ID_PATCH_MINUS = "btPatchMinus";
        constexpr const char* SHORTCUT_ID_PATCH_PLUS = "btPatchPlus";
        constexpr const char* SHORTCUT_ID_PATCH_GOTO = "btPatchGoto";
        constexpr const char* SHORTCUT_ID_PATCH_RANDOM = "btPatchRandom";
        constexpr const char* SHORTCUT_ID_PATCH_LOAD = "btPatchLoad";
        constexpr const char* SHORTCUT_ID_PATCH_SAVE = "btPatchSave";
        constexpr const char* SHORTCUT_ID_PATCH_STORE = "btPatchStore";
        constexpr const char* SHORTCUT_ID_SETTINGS = "btSettings";
        // In a plugin only, which has no menu; not in the control table. [RQ-VST-018]
        constexpr const char* SHORTCUT_ID_SYNCHRONIZE = "btSynchronize";
        constexpr int ABOUT_MENU_ITEM_ID = 1;

        // The command of each button, for the table of the modes. [RQ-MLT-021, ADR-MLT-002 (DEC-MLT-016)]
        constexpr std::array SHORTCUT_COMMANDS{
            std::pair{SHORTCUT_ID_PATCH_MINUS, MenuItem::PatchPrevious},
            std::pair{SHORTCUT_ID_PATCH_PLUS, MenuItem::PatchNext},
            std::pair{SHORTCUT_ID_PATCH_GOTO, MenuItem::PatchGoto},
            std::pair{SHORTCUT_ID_PATCH_RANDOM, MenuItem::PatchRandomize},
            std::pair{SHORTCUT_ID_PATCH_LOAD, MenuItem::FileOpen},
            std::pair{SHORTCUT_ID_PATCH_SAVE, MenuItem::FileSave},
            std::pair{SHORTCUT_ID_PATCH_STORE, MenuItem::PatchStore},
            std::pair{SHORTCUT_ID_SETTINGS, MenuItem::ToolsSettings}};

        // Time between two looks for an answer that does not come. [RQ-MLT-003]
        constexpr int ANSWER_LOOK_MILLISECONDS = 200;
        constexpr const char* MULTI_PATCH_TITLE = "Multi patch";

        // Titles of the two program-number dialogs, each shown from both a
        // shortcut button and a menu item. [RQ-QLT-005]
        constexpr const char* GOTO_PATCH_DIALOG_TITLE = "Go to patch";
        constexpr const char* STORE_PATCH_DIALOG_TITLE = "Store";

        // File-dialog wildcard for sysex files, derived from the extension
        // constant the same file already uses for matching, rather than spelled
        // out again at each of the four chooser sites. [RQ-QLT-006]
        const juce::String SYSEX_FILE_FILTER =
            juce::String("*") + midiapp::service::SYSEX_FILE_EXTENSION_WITH_DOT;

        // juce::AlertWindow::showOkCancelBox reports the first (OK) button as
        // 1 and the cancel button as 0. [RQ-QLT-007]
        constexpr int MODAL_RESULT_FIRST_BUTTON = 1;
        // Without a message of the synth for so long, a reception is given up. [RQ-GUI-084]
        constexpr int RECEPTION_SILENCE_MILLISECONDS = 10000;

        // Base of the JUCE radio-group ids handed to the page-family blocks,
        // one per family. Any value clear of the groups other components use
        // works; 100 is the one in service. [RQ-QLT-007]
        constexpr int PAGE_FAMILY_RADIO_GROUP_BASE = 100;

        // A page-family selector id is the family prefix plus one instance
        // digit ("ENV_1".."ENV_5"), so the suffix is bounded by these.
        // [RQ-GUI-012, RQ-QLT-007]
        constexpr char SELECTOR_FIRST_INSTANCE_DIGIT = '1';
        constexpr char SELECTOR_LAST_INSTANCE_DIGIT = '9';

        // Control-table id of the VFD area, whose spec supplies the display
        // panel's geometry. [RQ-GUI-050, RQ-QLT-007]
        constexpr const char* VFD_DISPLAY_CONTROL_ID = "_vfdDisplay";

        // Fixed (non page-family) blocks handled in TASK-JUC-063.
        constexpr std::array FIXED_BLOCK_TAG_PREFIXES{"VCO1", "VCO2", "FM", "LAG", "VCF"};

        bool isFixedBlockTag(const std::string& tag)
        {
            if (tag.empty() || tag.find("_X") != std::string::npos)
            {
                return false;
            }
            return std::ranges::any_of(FIXED_BLOCK_TAG_PREFIXES,
                                       [&tag](const char* prefix) { return tag.starts_with(prefix); });
        }

        /// A control built for one fixed-block spec, with the handle the
        /// registry binds it by. An empty `component` means the spec yields
        /// nothing to place: no backing parameter, no options to show, or a
        /// kind the fixed block does not place. [RQ-QLT-017, TASK-QLT-013]
        struct FixedBlockControl
        {
            std::unique_ptr<juce::Component> component;
            IBoundControl* bound = nullptr;
        };

        template <typename Control>
        FixedBlockControl asFixedBlockControl(std::unique_ptr<Control> control)
        {
            IBoundControl* bound = control.get();
            return {std::move(control), bound};
        }

        FixedBlockControl buildFixedBlockKnob(ParameterBindingRegistry& registry, const std::string& tag,
                                              const midiapp::model::AbstractParameter& parameter)
        {
            auto knob = std::make_unique<BoundKnob>(registry, tag, parameter.minValue(),
                                                    parameter.maxValue(), parameter.step());
            // The VCO frequency knobs step through harmonic semitones
            // rather than the tenths their 0..63 range would derive
            // (reference MainForm.Overrides.cs). Every other knob is
            // left to derive its own presets from its range, lazily.
            // [RQ-GUI-079, ADR-JUC-037 (DEC-JUC-130)]
            if (const auto* harmonics = harmonicPresetValuesFor(tag))
            {
                knob->setPresetValues(*harmonics);
            }
            return asFixedBlockControl(std::move(knob));
        }

        FixedBlockControl buildFixedBlockComboBox(ParameterBindingRegistry& registry, const std::string& tag)
        {
            std::vector<std::pair<std::string, int>> options;
            const auto labels = comboLabelsForControl(tag);
            for (std::size_t i = 0; i < labels.size(); ++i)
            {
                options.emplace_back(labels[i], static_cast<int>(i));
            }
            if (options.empty())
            {
                return {};
            }
            return asFixedBlockControl(std::make_unique<BoundComboBox>(registry, tag, options));
        }

        FixedBlockControl buildFixedBlockRadioGroup(ParameterBindingRegistry& registry, const std::string& tag)
        {
            const auto options = radioPanelOptions(tag);
            if (options.empty())
            {
                return {};
            }
            // Fixed-block radio panels (FM destination, LAG timing) render
            // as real two-way radio groups, matching the reference form
            // (owner request). [RQ-GUI-038, RQ-GUI-040, ADR-JUC-016]
            return asFixedBlockControl(std::make_unique<BoundRadioGroup>(registry, tag, options));
        }

        FixedBlockControl buildFixedBlockControl(const ControlSpec& spec, const std::string& tag,
                                                 ParameterBindingRegistry& registry,
                                                 const midiapp::model::AbstractParameter* parameter)
        {
            switch (spec.kind)
            {
                using enum ControlKind;
                case KnobControl:
                    if (parameter == nullptr)
                    {
                        return {};
                    }
                    return buildFixedBlockKnob(registry, tag, *parameter);
                case CheckBoxValuedControl:
                    if (parameter == nullptr)
                    {
                        return {};
                    }
                    return asFixedBlockControl(std::make_unique<BoundCheckBox>(
                        registry, tag, juce::String(spec.label))); // [RQ-GUI-032]
                case ComboBoxValuedControl:
                    return buildFixedBlockComboBox(registry, tag);
                case RadioButtonPanel:
                    return buildFixedBlockRadioGroup(registry, tag);
                default:
                    return {};
            }
        }
    }

    // Global skin: covers fixed-block, page-family and matrix controls alike.
    // [RQ-GUI-031, RQ-VST-022, ADR-VST-001 (DEC-VST-011)]
    MainComponent::SharedLook::SharedLook() : lookAndFeel(tokens::semantic::indicatorSynthIn)
    {
        juce::LookAndFeel::setDefaultLookAndFeel(&lookAndFeel);
    }

    MainComponent::SharedLook::~SharedLook()
    {
        juce::LookAndFeel::setDefaultLookAndFeel(nullptr);
    }

    // The session is created and started by the program, which outlives this
    // window. [RQ-VST-003, ADR-VST-001 (DEC-VST-001)]
    MainComponent::MainComponent(Session& session)
        : _session(session),
          _controller(session.controller()),
          _settingsService(session.settingsService()),
          _lookAndFeel(&_sharedLook->lookAndFeel)
    {
        _lookAndFeel->setLedColour(juce::Colour(static_cast<juce::uint32>(
            _settingsService.allUsersSettings().uiConfig.knobLedBorderColor))); // [RQ-GUI-031]
        _registry = std::make_unique<ParameterBindingRegistry>(_controller);
        // Block palette: defaults with the persisted per-block overrides
        // applied. [RQ-DSN-095, RQ-SET-007, ADR-JUC-020]
        _lookAndFeel->setBlockPalette(
            resolveBlockPalette(_settingsService.allUsersSettings().uiConfig));
        _vfd = std::make_unique<VfdDisplayHelper>(_display, _controller);

        // Local panel edits refresh the VFD too, like the reference
        // MainForm.AnyValuedControl_ValueChanged. [RQ-GUI-020]
        _registry->setLocalEditHandler(
            [this](const std::string& name)
            { _vfd->showControlEdit(name, _registry->displayTextFor(name)); });

        setSize(LOGICAL_CANVAS_WIDTH, LOGICAL_CANVAS_HEIGHT);
        placeFixedBlockControls();
        placeStaticLabels();
        createPageFamilyBlocks();
        _matrixPanel = std::make_unique<ModMatrixPanel>(*this, _controller);
        createMultiPanel(); // before the display and the buttons, which stay over it
        createShortcutButtonsAndDisplay();
        _registry->refreshAllFromModel(); // seed all controls with the current tone
        _vfd->showToneInfo();
        _matrixPanel->setEditHandler(
            [this](int entryNumber)
            {
                _vfd->showModulationEntry(_controller.getModulationEntryByNumber(entryNumber),
                                          false); // [RQ-GUI-020]
            });
        _matrixPanel->setMaxSourceReachedHandler(
            [this](int entryNumber)
            {
                // showModulationEntry already carried this exact notice; only
                // the true-passing trigger was missing. [RQ-GUI-020,
                // ADR-JUC-036 (DEC-JUC-123)]
                _vfd->showModulationEntry(_controller.getModulationEntryByNumber(entryNumber), true);
            });

        // Modulation-matrix hover highlight: the colour is derived from the
        // LookAndFeel (single source of truth, ADR-JUC-011); knobs and page-family
        // selectors forward their hover. [RQ-GUI-018]
        // Which characters the preset keys produce on this machine's layout,
        // resolved once at startup through the ADR-JUC-035 seam. Same
        // "resolve once" call the piano window makes (DEC-JUC-117), and the
        // same degradation: no query means no bindings, so the gesture is
        // silently off rather than firing the wrong preset.
        // [RQ-GUI-080, ADR-JUC-037 (DEC-JUC-126)]
        {
            const auto layoutQuery = makeNativeKeyboardLayoutQuery();
            _presetKeys = resolvePresetKeyMapping(layoutQuery.get());
        }

        _hover.onEnter = [this](juce::Component* component) { onControlHovered(component); };
        _hover.onExit = [this]
        {
            if (_matrixPanel != nullptr)
            {
                _matrixPanel->clearHighlight();
            }
        };
        for (auto& block : _familyBlocks)
        {
            block->attachHoverListener(&_hover);
            for (const auto& selector : block->selectors())
            {
                _selectorSourceId[selector.button.get()] = selector.id;
            }
        }

        _session.setListener(this); // last: everything it updates now exists
        onBusyChanged(_session.isBusy());
    }

    MainComponent::~MainComponent()
    {
        _session.setListener(nullptr);
        // The dialog refers to the session: a host can remove the plugin while
        // it is open. [RQ-VST-003]
        _settingsDialog.deleteAndZero();
    }

    // --- what the session reports [RQ-VST-003] ------------------------------

    void MainComponent::onParameterChanged(const std::string& parameterName, int value)
    {
        // Automation from the synth moves the control, then the VFD shows it —
        // the reference updates the display on programmatic value changes too.
        // [RQ-GUI-003]
        _registry->onParameterChanged(parameterName, value);
        _vfd->showControlEdit(parameterName, _registry->displayTextFor(parameterName)); // [RQ-GUI-020]
    }

    void MainComponent::onFullToneChanged()
    {
        _registry->refreshAllFromModel();
        _matrixPanel->refreshAll(); // [RQ-GUI-017]
        _vfd->showToneInfo();       // [RQ-GUI-020]
    }

    void MainComponent::onModulationEntryChanged(const controller::ModulationEntryChangeEvent& event)
    {
        _matrixPanel->refreshRow(event.entryNumber); // [RQ-GUI-017]
    }

    void MainComponent::onMidiActivity(controller::EnumMidiDevice device)
    {
        _midiLed.flash(device); // [RQ-GUI-022]
    }

    // [RQ-VST-013, RQ-VST-014, RQ-VST-015]
    void MainComponent::onNotice(const std::string& text)
    {
        juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon, "Xplorer", text);
    }

    // As Cancel does: the ports it shows are those of the former project. [RQ-VST-029]
    void MainComponent::onProjectReplaced()
    {
        _settingsDialog.deleteAndZero();
    }

    // Closing the question, or the window, answers "Later". [RQ-VST-011]
    void MainComponent::onProjectSoundDiffers(int programNumber)
    {
        // What juce::AlertWindow gives for the first and the second button.
        constexpr int USE_SYNTH_SOUND = 1;
        constexpr int SEND_PROJECT_SOUND = 2;
        const auto program = "program " + juce::String(programNumber) + " of the synthesizer";
        const auto options = juce::MessageBoxOptions()
                                 .withIconType(juce::MessageBoxIconType::QuestionIcon)
                                 .withTitle("Project sound")
                                 .withMessage(program.replaceSection(0, 1, "P")
                                              + " differs from the sound of this project.\nSending overwrites " + program
                                              + ".")
                                 .withButton("Use the synthesizer's")
                                 .withButton("Send the project's")
                                 .withButton("Later")
                                 .withAssociatedComponent(this);
        _projectQuestion = juce::AlertWindow::showScopedAsync(
            options,
            [window = juce::Component::SafePointer<MainComponent>(this)](int answer)
            {
                if (window == nullptr)
                {
                    return;
                }
                if (answer == USE_SYNTH_SOUND)
                {
                    window->_session.useSynthSound();
                }
                else if (answer == SEND_PROJECT_SOUND)
                {
                    window->_session.sendProjectSound();
                }
                else
                {
                    window->_session.forgetDifference();
                }
            });
    }

    // The tab first: it goes back to the mode shown when the choice is refused. An
    // answer about a multi patch would be taken for one of the bank being
    // received. [RQ-MLT-001, ADR-MLT-002 (DEC-MLT-011)]
    void MainComponent::chooseMode(EditorMode mode)
    {
        if (!_session.isBusy() && !_controller.isReceivingAllDataDump())
        {
            auto& multi = _controller.multi();
            if (mode == EditorMode::Multi)
            {
                multi.enterMulti();
                _multiAnswer.startTimer(ANSWER_LOOK_MILLISECONDS);
            }
            else
            {
                multi.enterSingle();
            }
        }
        onMultiModeChanged();
    }

    // [RQ-MLT-015]
    bool MainComponent::isMultiAvailable() const
    {
        return _controller.multi().isEnabled();
    }

    // The engine follows both the tab and the panel. [RQ-MLT-001, RQ-MLT-002]
    void MainComponent::onMultiModeChanged()
    {
        const auto mode = _controller.multi().isActive() ? EditorMode::Multi : EditorMode::Single;
        if (mode != _shownMode)
        {
            showEditor(mode);
        }
        if (onModeShown)
        {
            onModeShown();
        }
    }

    // [RQ-MLT-003, RQ-MLT-011]
    void MainComponent::onMultiPatchChanged()
    {
        if (_multiPanel != nullptr)
        {
            _multiAnswer.startTimer(ANSWER_LOOK_MILLISECONDS); // a patch chosen on the panel is asked too
            _multiPanel->refresh();
            _vfd->showToneInfo();
        }
    }

    // [RQ-MLT-005]
    void MainComponent::onSinglePatchNameChanged(int number)
    {
        if (_multiPanel != nullptr)
        {
            _multiPanel->refreshName(number);
        }
    }

    // What was placed so far is of the single patch. [RQ-MLT-004, ADR-MLT-002 (DEC-MLT-013)]
    void MainComponent::createMultiPanel()
    {
        if (_session.product() == Product::Plugin)
        {
            return;
        }
        for (auto* child : getChildren())
        {
            _singleControls.push_back(child);
        }
        _multiPanel = std::make_unique<MultiPanel>(_controller.multi(), _controller.singlePatchNames());
        _multiPanel->onEdited = [this](const juce::String& label, const juce::String& value)
        { _vfd->showMultiEdit(label, value); };
        _multiPanel->addMouseListener(this, false); // the display lets the double click through [RQ-GUI-025]
        addChildComponent(*_multiPanel);
    }

    // The controls of the other mode get neither the clicks nor the keys: a page
    // button with the focus would paste a page in the hidden single patch.
    // [RQ-MLT-001, RQ-MLT-017, ADR-MLT-002 (DEC-MLT-013)]
    void MainComponent::showEditor(EditorMode mode)
    {
        _shownMode = mode;
        const bool isMulti = mode == EditorMode::Multi;
        juce::Component::unfocusAllComponents();
        for (auto* control : _singleControls)
        {
            control->setVisible(!isMulti);
        }
        _multiPanel->refresh();
        _multiPanel->setVisible(isMulti);
        showAvailableButtons();
        _vfd->showToneInfo();
        if (isMulti)
        {
            _multiAnswer.startTimer(ANSWER_LOOK_MILLISECONDS);
        }
    }

    // [RQ-MLT-021, ADR-MLT-002 (DEC-MLT-016)]
    bool MainComponent::isAvailable(MenuItem item) const
    {
        return _shownMode == EditorMode::Single || isAvailableInMultiMode(item);
    }

    // [RQ-MLT-021, ADR-MLT-002 (DEC-MLT-016)]
    void MainComponent::showAvailableButtons()
    {
        for (const auto& button : _shortcutButtons)
        {
            for (const auto& [id, command] : SHORTCUT_COMMANDS)
            {
                if (button->getName() == id)
                {
                    button->setEnabled(isAvailable(command));
                }
            }
        }
    }

    // [RQ-GUI-021, RQ-MLT-003, RQ-MLT-021]
    void MainComponent::stepPatch(int step)
    {
        if (_shownMode == EditorMode::Multi)
        {
            chooseMultiPatch(_controller.multi().currentNumber() + step);
            return;
        }
        _session.run(
            [&controller = _controller, step]
            {
                if (step > 0)
                {
                    controller.increaseCurrentProgramNumber();
                }
                else
                {
                    controller.decreaseCurrentProgramNumber();
                }
            });
    }

    // Nothing is sent before the answer. [RQ-MLT-003, RQ-MLT-013]
    void MainComponent::chooseMultiPatch(int number)
    {
        if (!_controller.multi().isEdited())
        {
            selectMultiPatch(number);
            return;
        }
        juce::AlertWindow::showOkCancelBox(
            juce::MessageBoxIconType::QuestionIcon, MULTI_PATCH_TITLE,
            "Multi patch " + juce::String(_controller.multi().currentNumber())
                + " holds edits that are not stored. Loading a patch loses them.",
            "Load", "Cancel", this,
            juce::ModalCallbackFunction::create(
                [window = juce::Component::SafePointer<MainComponent>(this), number](int result)
                {
                    if (result == MODAL_RESULT_FIRST_BUTTON && window != nullptr
                        && window->_shownMode == EditorMode::Multi)
                    {
                        window->selectMultiPatch(number);
                    }
                }));
    }

    // Not during the reception of a bank, which would take the answer as its own.
    // [RQ-MLT-003]
    void MainComponent::selectMultiPatch(int number)
    {
        if (!_controller.isReceivingAllDataDump())
        {
            _controller.multi().selectPatch(number);
            onMultiPatchChanged();
        }
    }

    // [RQ-MLT-012]
    void MainComponent::storeMultiPatch(int number)
    {
        tellMultiPatchIsRead(!_controller.isReceivingAllDataDump() && _controller.multi().store(number));
    }

    // [RQ-MLT-009]
    void MainComponent::renameMultiPatch(const std::string& name)
    {
        tellMultiPatchIsRead(!_controller.isReceivingAllDataDump() && _controller.multi().rename(name));
    }

    // Else the values shown are not yet those of the patch. [RQ-MLT-009, RQ-MLT-012]
    void MainComponent::tellMultiPatchIsRead(bool isDone)
    {
        if (isDone)
        {
            onMultiPatchChanged();
            return;
        }
        juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon, MULTI_PATCH_TITLE,
                                               "Patches are being read from the synthesizer: nothing was stored. Try again "
                                               "once they are.");
    }

    // [RQ-MLT-003]
    void MainComponent::lookForMissingAnswer()
    {
        auto& multi = _controller.multi();
        if (multi.isLoading())
        {
            return; // looked for again
        }
        _multiAnswer.stopTimer();
        if (multi.takeMissingAnswer())
        {
            juce::AlertWindow::showMessageBoxAsync(
                juce::MessageBoxIconType::WarningIcon, MULTI_PATCH_TITLE,
                "The synthesizer did not send multi patch " + juce::String(multi.currentNumber())
                    + ": the values shown are still the former ones.\nCheck that it is on, its MIDI cables, and that "
                      "SYSTEMX is selected in its MIDI ENABLES page.");
        }
    }

    // [RQ-GUI-084]
    void MainComponent::onSendingProgress(int done, int total)
    {
        _vfd->showTransfer("SENDING BANK", done, total);
    }

    void MainComponent::onBusyChanged(bool isBusy)
    {
        // What a frozen thread does: no edit reaches the sound during a
        // command. [RQ-VST-025, RQ-GUI-084, ADR-VST-001 (DEC-VST-009)]
        if (_pianoWindow != nullptr)
        {
            _pianoWindow->setEnabled(!isBusy);
        }
        if (isBusy)
        {
            _shield.setBounds(getLocalBounds());
            addAndMakeVisible(_shield);
            _shield.toFront(false);
        }
        else
        {
            removeChildComponent(&_shield);
        }
    }

    void MainComponent::placeFixedBlockControls()
    {
        for (const auto& spec : controlTable())
        {
            const std::string tag = spec.tag;
            if (!isFixedBlockTag(tag))
            {
                continue;
            }
            auto built = buildFixedBlockControl(spec, tag, *_registry, _controller.getParameter(tag));
            if (built.component == nullptr)
            {
                continue;
            }

            // Skinned via the default LookAndFeel (set in the ctor). [RQ-GUI-031]
            built.component->setBounds(spec.x, spec.y, spec.width, spec.height);
            addAndMakeVisible(*built.component);
            if (built.bound != nullptr)
            {
                _registry->bind(tag, *built.bound);
            }
            // Fixed knobs forward their hover to the matrix highlight. [RQ-GUI-018]
            if (spec.kind == ControlKind::KnobControl)
            {
                built.component->addMouseListener(&_hover, false);
            }
            _controls.push_back(std::move(built.component));
        }
    }

    void MainComponent::placeStaticLabels()
    {
        // Standalone Label controls carry captions in the resx (e.g. the
        // "VCO1 MOD =" and matrix column headers) that are not baked into the
        // background bitmap. [RQ-GUI-032]
        for (const auto& spec : controlTable())
        {
            if (spec.kind != ControlKind::Label || std::string(spec.label).empty())
            {
                continue;
            }
            auto label = std::make_unique<juce::Label>(juce::String(spec.id), juce::String(spec.label));
            label->setBounds(spec.x, spec.y, spec.width, spec.height);
            label->setJustificationType(juce::Justification::centredLeft);
            label->setColour(juce::Label::textColourId, juce::Colours::white);
            label->setInterceptsMouseClicks(false, false);
            addAndMakeVisible(*label);
            _controls.push_back(std::move(label));
        }
    }

    void MainComponent::createPageFamilyBlocks()
    {
        int radioGroup = PAGE_FAMILY_RADIO_GROUP_BASE;
        for (const auto& family : pageFamilies())
        {
            std::vector<ControlSpec> controlSpecs;
            std::vector<ControlSpec> selectorSpecs;
            const std::string selectorPrefix =
                family.controlTagPrefix.substr(0, family.controlTagPrefix.size() - 1); // "ENV_"
            for (const auto& spec : controlTable())
            {
                const std::string tag = spec.tag;
                const std::string id = spec.id;
                if (tag.rfind(family.controlTagPrefix, 0) == 0)
                {
                    controlSpecs.push_back(spec); // "ENV_X_*"
                }
                else if (spec.kind == ControlKind::RadioButton
                         && id.rfind(selectorPrefix, 0) == 0
                         && id.size() == selectorPrefix.size() + 1
                         && id.back() >= SELECTOR_FIRST_INSTANCE_DIGIT
                         && id.back() <= SELECTOR_LAST_INSTANCE_DIGIT)
                {
                    selectorSpecs.push_back(spec); // "ENV_1".."ENV_5"
                }
            }
            _familyBlocks.push_back(std::make_unique<PageFamilyBlock>(
                *this, *_registry, _controller, family, controlSpecs, selectorSpecs, radioGroup++));
        }
    }

    void MainComponent::onPageChanged(const controller::PageChangeEvent& event)
    {
        // Map the synth page to a family + instance and activate the selector,
        // via the same family/page table selectInstance() uses to send. [RQ-GUI-012, RQ-CTL-028]
        const auto familyPage = familyPageFor(xpl::util::toUnderlying(event.page));
        if (!familyPage)
        {
            return;
        }
        for (const auto& block : _familyBlocks)
        {
            if (block->familyPrefix() == familyPage->familyPrefix)
            {
                block->setActiveInstanceFromSynth(familyPage->instance);
            }
        }
    }

    void MainComponent::createShortcutButtonsAndDisplay()
    {
        // Display panel over the VFD area.
        if (const auto* spec = [&]() -> const ControlSpec*
            {
                for (const auto& s : controlTable())
                {
                    if (std::string(s.id) == VFD_DISPLAY_CONTROL_ID)
                    {
                        return &s;
                    }
                }
                return nullptr;
            }())
        {
            // Owner-arbitrated deviation (ADR-JUC-007): the reference bounds
            // (267x75) only fit 4 glyph rows; grow to 5 rows (82 px) upward —
            // the area above is free artwork — so the MIDI CC line is always
            // visible.
            const int glassHeight = 5 * DisplayPanel::GLYPH_HEIGHT + 2;
            const int glassY = spec->y - (glassHeight - spec->height);

            // The panel's bounds cover the bezel as well as the glass
            // (DEC-JUC-058), so they are the glass expanded by the band's
            // thickness. The band is token-driven, hence computed here rather
            // than baked into the control table: retuning a margin must not
            // require editing coordinates. The *lift* is a layout decision and
            // does live in the table (DEC-JUC-059) — this applies no offset of
            // its own. [RQ-GUI-050, RQ-DSN-098]
            _display.setBounds(juce::Rectangle<int>(spec->x, glassY, spec->width, glassHeight)
                                   .expanded(tokens::component::vfdBezelMarginH,
                                             tokens::component::vfdBezelMarginV));
            addAndMakeVisible(_display);
        }

        // MIDI activity LED. Bounds are the extracted spec expanded by the
        // glow margin (DEC-JUC-097) -- same idiom as the VFD bezel above,
        // applied here because the 8 px-tall panel has no room of its own
        // for a lit lamp's glow. [RQ-GUI-056, ADR-JUC-031]
        for (const auto& spec : controlTable())
        {
            if (spec.kind == ControlKind::LedPanelControl)
            {
                _midiLed.setBounds(juce::Rectangle<int>(spec.x, spec.y, spec.width, spec.height)
                                       .expanded(ledGlowMarginPx()));
                addAndMakeVisible(_midiLed);
            }
        }

        // 8 shortcut buttons using the reference GIF triples (normal/hover/down).
        // [RQ-GUI-021, RQ-GUI-031]
        _shortcutActions[SHORTCUT_ID_PATCH_MINUS] = [this] { stepPatch(-1); };
        _shortcutActions[SHORTCUT_ID_PATCH_PLUS] = [this] { stepPatch(1); };
        // One implementation shared with the Patch menu item, like rename
        // already is. [RQ-QLT-005]
        _shortcutActions[SHORTCUT_ID_PATCH_GOTO] = [this] { showGotoPatchDialog(); };
        _shortcutActions[SHORTCUT_ID_PATCH_RANDOM] = [this]
        { _session.run([&controller = _controller] { controller.randomizeTone(midiapp::controller::RandomizeToneArguments{}); }); };
        _shortcutActions[SHORTCUT_ID_PATCH_LOAD] = [this]
        {
            _fileChooser = std::make_unique<juce::FileChooser>("Load patch", juce::File(), SYSEX_FILE_FILTER);
            _fileChooser->launchAsync(
                juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                [this](const juce::FileChooser& chooser)
                {
                    const auto file = chooser.getResult();
                    if (file.existsAsFile())
                    {
                        loadSysexFileByType(file.getFullPathName()); // classify like the reference
                    }
                });
        };
        // One implementation shared with the File > Save menu item.
        // [RQ-QLT-005, RQ-QLT-018, TASK-QLT-018]
        _shortcutActions[SHORTCUT_ID_PATCH_SAVE] = [this] { showSavePatchDialog(); };
        // One implementation shared with the Patch menu item. [RQ-QLT-005]
        _shortcutActions[SHORTCUT_ID_PATCH_STORE] = [this] { showStorePatchDialog(); };
        _shortcutActions[SHORTCUT_ID_SETTINGS] = [this] { openSettingsDialog(); };

        // Vector keys, replacing the eight .NET ImageButtons and their 24 GIFs.
        // The icon is chosen per control id, the geometry comes from the control
        // table, and the action is the one RQ-GUI-021 already assigned.
        // [RQ-GUI-063, RQ-GUI-065, ADR-GUI-001 (DEC-GUI-001-A)]
        // Size deduced from the initialiser rather than restated. [RQ-QLT-007]
        const std::array shortcutIcons{
            std::pair{SHORTCUT_ID_PATCH_MINUS, ShortcutIcon::PreviousProgram},
            std::pair{SHORTCUT_ID_PATCH_PLUS, ShortcutIcon::NextProgram},
            std::pair{SHORTCUT_ID_PATCH_GOTO, ShortcutIcon::GoToProgram},
            std::pair{SHORTCUT_ID_PATCH_RANDOM, ShortcutIcon::Randomise},
            std::pair{SHORTCUT_ID_PATCH_LOAD, ShortcutIcon::LoadFile},
            std::pair{SHORTCUT_ID_PATCH_SAVE, ShortcutIcon::SaveFile},
            std::pair{SHORTCUT_ID_PATCH_STORE, ShortcutIcon::StoreToSynth},
            std::pair{SHORTCUT_ID_SETTINGS, ShortcutIcon::MidiSettings}};

        const auto addButton = [this](const char* id, ShortcutIcon icon, juce::Rectangle<int> place)
        {
            auto button = std::make_unique<ShortcutButton>(id, icon);
            button->setBounds(place);
            button->onClick = _shortcutActions[id];
            addAndMakeVisible(*button);
            _shortcutButtons.push_back(std::move(button));
        };
        for (const auto& [id, icon] : shortcutIcons)
        {
            for (const auto& spec : controlTable())
            {
                if (std::string(spec.id) == id)
                {
                    addButton(id, icon, {spec.x, spec.y, spec.width, spec.height});
                    break;
                }
            }
        }
        if (_session.product() == Product::Plugin)
        {
            _shortcutActions[SHORTCUT_ID_SYNCHRONIZE] = [this] { synchronizeWithSynth(); };
            // After the "store" key, before the settings: with the others that
            // talk to the synth.
            addButton(SHORTCUT_ID_SYNCHRONIZE, ShortcutIcon::Synchronize, _shortcutButtons.back()->getBounds());
            std::swap(_shortcutButtons.back(), _shortcutButtons[_shortcutButtons.size() - 2]);
            spreadShortcutButtons();
        }
    }

    MainComponent::LedPanelComponent::LedPanelComponent()
    {
        setInterceptsMouseClicks(false, false);
        // Non-opaque: the background artwork shows through between the LEDs,
        // like the reference's transparent panel.
    }

    void MainComponent::LedPanelComponent::flash(controller::EnumMidiDevice device)
    {
        // Port of OnMidiDataSendReceive's device -> LED index mapping. The
        // indices are named because paint()'s colour array is ordered to match
        // them: the two orderings must agree, and neither said so.
        // [RQ-QLT-007]
        std::size_t index = LED_INDEX_SYNTH_OUT;
        if (device == controller::EnumMidiDevice::AutomationInputDevice)
        {
            index = LED_INDEX_AUTOMATION_IN;
        }
        else if (device == controller::EnumMidiDevice::SynthInputDevice)
        {
            index = LED_INDEX_SYNTH_IN;
        }
        _litUntil[index] = juce::Time::currentTimeMillis() + HOLD_MILLISECONDS;
        if (!isTimerRunning())
        {
            startTimer(TICK_MILLISECONDS); // decay tick, only while lit [ADR-JUC-008]
        }
        repaint();
    }

    void MainComponent::LedPanelComponent::timerCallback()
    {
        const auto now = juce::Time::currentTimeMillis();
        bool anyLit = false;
        for (const auto expiry : _litUntil)
        {
            anyLit = anyLit || expiry > now;
        }
        if (!anyLit)
        {
            stopTimer();
        }
        repaint();
    }

    void MainComponent::LedPanelComponent::paint(juce::Graphics& g)
    {
        // This component's bounds are the extracted _ledPanelControl rect
        // expanded by ledGlowMarginPx() (DEC-JUC-097); `area` below undoes
        // that inflation, so every lamp position is derived from the ORIGINAL
        // panel rect and never moves when the margin retunes.
        const auto area = getLocalBounds().reduced(ledGlowMarginPx());

        // Reference LedPanelControl: automation-in / synth-in / synth-out.
        // Round lamp, glow, then rim -- a dedicated indicator treatment, not
        // a control one (DEC-JUC-095): a check box/radio says "you may set
        // this", an LED reports state the user cannot set.
        // [RQ-GUI-056, ADR-JUC-031]
        // Indexed by the LED_INDEX_* constants, so this ordering and flash()'s
        // device mapping stay tied together. [RQ-QLT-007]
        static const std::array<juce::Colour, LED_COUNT> onColours = [] {
            std::array<juce::Colour, LED_COUNT> colours{};
            colours[LED_INDEX_AUTOMATION_IN] = tokens::semantic::indicatorAutomation;
            colours[LED_INDEX_SYNTH_IN] = tokens::semantic::indicatorSynthIn;
            colours[LED_INDEX_SYNTH_OUT] = tokens::semantic::indicatorSynthOut;
            return colours;
        }();
        const auto offColour = tokens::semantic::indicatorOffFill;
        const auto borderColour = tokens::semantic::indicatorOffBorder;

        const int size = tokens::component::indicatorSize;
        const auto now = juce::Time::currentTimeMillis();
        const int horizontalSpace = (area.getWidth() - LED_COUNT * size) / (LED_COUNT + 1);
        const auto y = static_cast<float>(area.getY() + (area.getHeight() - size) / 2);

        for (int i = 0; i < LED_COUNT; ++i)
        {
            const auto index = static_cast<std::size_t>(i);
            const bool lit = _litUntil[index] > now;
            const juce::Rectangle<float> lamp(
                static_cast<float>(area.getX() + horizontalSpace * (i + 1) + i * size), y,
                static_cast<float>(size), static_cast<float>(size));

            if (lit)
            {
                // Glow beneath the body, only while lit, so a lit LED reads
                // as emitting rather than as a colour swap. Radius is a
                // MULTIPLE OF THE LAMP'S OWN RADIUS, verified clear of the
                // VFD glass and the button row (ADR-JUC-031, DEC-JUC-095).
                const auto centre = lamp.getCentre();
                const float glowRadius =
                    static_cast<float>(size) * 0.5F * tokens::component::indicatorGlowRadius;
                const auto& onColour = onColours[index];
                juce::ColourGradient glow(
                    onColour.withAlpha(tokens::component::indicatorGlowAlpha), centre,
                    onColour.withAlpha(0.0F), centre.translated(glowRadius, 0.0F), true);
                g.setGradientFill(glow);
                g.fillEllipse(juce::Rectangle<float>(glowRadius * 2.0F, glowRadius * 2.0F)
                                  .withCentre(centre));
            }

            g.setColour(lit ? onColours[index] : offColour);
            g.fillEllipse(lamp);
            g.setColour(borderColour);
            g.drawEllipse(lamp, tokens::semantic::strokeBorder);
        }
    }

    void MainComponent::paint(juce::Graphics& g)
    {
        g.fillAll(juce::Colours::black);
        // Live palette from the single runtime authority. [RQ-GUI-037, RQ-DSN-095,
        // ADR-JUC-013, ADR-JUC-020 (DEC-JUC-036)]
        paintVectorBackground(g, _lookAndFeel->blockPalette());
    }

    // --- menu bar [RQ-GUI-008] ---------------------------------------------

    void applyWindowScale(juce::ResizableWindow& window, float scale)
    {
        const auto size = windowSizeForScale(scale);

        // If the preset does not fit the display the window is on, full
        // screen is the closest equivalent to "as large as this preset asks
        // for" — an oversized window that spills off-screen serves the user
        // worse than the largest size the screen actually has. [RQ-SCL-002]
        const auto* display = juce::Desktop::getInstance().getDisplays().getDisplayForRect(
            window.getScreenBounds());
        if (display != nullptr
            && (size.width > display->userArea.getWidth() || size.height > display->userArea.getHeight()))
        {
            window.setFullScreen(true);
            return;
        }

        if (window.isFullScreen())
        {
            window.setFullScreen(false);
        }
        window.centreWithSize(size.width, size.height);
    }

    namespace
    {
        // Menu item ids, the top-level order and the View id constants all come
        // from MenuIds.hpp: one declaration for the three sites below (the
        // shortcut table, getMenuForIndex and menuItemSelected) that used to
        // repeat the same raw integers with only a comment relating them.
        // [RQ-QLT-001, RQ-QLT-003, ADR-QLT-001 (DEC-QLT-001)]

        // The three URLs the reference's Help menu opens, verbatim from its
        // XplorerConstants. Opened in the system browser, no networking of our
        // own -- same as the reference's OpenBrowserWithUrl.
        // [RQ-GUI-008, ADR-JUC-032 (DEC-JUC-101)]
        constexpr const char* USER_MANUAL_URL =
            "https://github.com/xplorer2716/XplorerEditor/blob/main/docs/manual/XplorerUserManual.md";
        constexpr const char* RELEASES_URL = "https://github.com/xplorer2716/XplorerEditor/releases/latest";
        constexpr const char* WEBSITE_URL = "https://xplorer2716.github.io/XplorerEditor.site/";

        // The default patch File > New loads, embedded in the executable as
        // BinaryData rather than shipped as a sibling file -- immune to being
        // edited or deleted between download and launch. "New" means "load
        // this patch", not "blank the editor", matching the reference.
        // [RQ-GUI-008, ADR-BLD-005 (DEC-BLD-027, DEC-BLD-028) -- supersedes
        // ADR-JUC-032 (DEC-JUC-100)]
        constexpr const char* DEFAULT_TONE_FILENAME = "oberheim.syx";

        // Rewritten from the embedded bytes on every call, never cached: the
        // existing tone-loading API (IToneReader::readTone) takes a filesystem
        // path with no in-memory overload, so the temp file is the bounce that
        // keeps that API untouched -- and always overwriting it, rather than
        // reusing a path written once, means a tampered temp copy cannot
        // survive to the next File > New. [ADR-BLD-005 (DEC-BLD-028)]
        [[nodiscard]] juce::File defaultToneFile()
        {
            auto file = juce::File::getSpecialLocation(juce::File::tempDirectory)
                            .getChildFile(DEFAULT_TONE_FILENAME);
            file.replaceWithData(BinaryData::oberheim_syx,
                                  static_cast<size_t>(BinaryData::oberheim_syxSize));
            return file;
        }

        // The reference's sixteen menu shortcuts (MainForm.resx
        // ToolStripMenuItem.ShortcutKeys -- NOT ShortcutKeyDisplayString, which
        // is blank everywhere: WinForms derives the shown text from ShortcutKeys
        // itself). ONE table feeds two independent JUCE mechanisms -- the item's
        // displayed shortcut text and MainComponent::keyPressed's dispatch -- so
        // pressing a key and clicking its item cannot drift apart.
        //
        // commandModifier, not ctrlModifier: Ctrl on Windows/Linux, Cmd on
        // macOS, matching PageSelectorButton::keyPressed (RQ-GUI-027) so a
        // future macOS build needs no revisit here.
        //
        // Items absent from this table have NO shortcut in the reference (Exit,
        // About, the Single-patches/Backup-Restore submenus) and get none here.
        // [RQ-GUI-008, ADR-JUC-032 (DEC-JUC-099)]
        // Keyed by MenuItem rather than by a raw id: the key and modifier
        // fields are juce:: types and cannot cross into the UI-framework-free
        // layer, so the binding stays here while the identity lives in
        // MenuIds.hpp. [RQ-QLT-001, ADR-QLT-001 (DEC-QLT-003)]
        struct MenuShortcut
        {
            MenuItem item;
            int keyCode;
            juce::ModifierKeys::Flags modifiers;
            const char* displayText;
        };

        constexpr auto NO_MODIFIER = juce::ModifierKeys::noModifiers;
        constexpr auto CMD = juce::ModifierKeys::commandModifier;
        constexpr auto CMD_SHIFT =
            static_cast<juce::ModifierKeys::Flags>(juce::ModifierKeys::commandModifier
                                                   | juce::ModifierKeys::shiftModifier);

        // `const`, not `constexpr`: JUCE's KeyPress::F*Key are `static const int`
        // defined in a translation unit, so they are not constant expressions.
        // The size is deduced, not restated, so adding a row cannot desync it.
        // [RQ-QLT-007]
        const std::array MENU_SHORTCUTS = {
            MenuShortcut{MenuItem::FileNew, 'n', CMD, "Ctrl+N"},
            MenuShortcut{MenuItem::FileOpen, 'o', CMD, "Ctrl+O"},
            MenuShortcut{MenuItem::FileSave, 's', CMD, "Ctrl+S"},
            MenuShortcut{MenuItem::PatchPrevious, juce::KeyPress::F5Key, NO_MODIFIER, "F5"},
            MenuShortcut{MenuItem::PatchNext, juce::KeyPress::F6Key, NO_MODIFIER, "F6"},
            MenuShortcut{MenuItem::PatchGoto, juce::KeyPress::F7Key, NO_MODIFIER, "F7"},
            MenuShortcut{MenuItem::PatchRandomize, juce::KeyPress::F8Key, NO_MODIFIER, "F8"},
            MenuShortcut{MenuItem::PatchRename, juce::KeyPress::F9Key, NO_MODIFIER, "F9"},
            MenuShortcut{MenuItem::PatchStore, juce::KeyPress::F10Key, NO_MODIFIER, "F10"},
            MenuShortcut{MenuItem::PatchSynchronize, juce::KeyPress::F12Key, NO_MODIFIER, "F12"},
            MenuShortcut{MenuItem::ToolsSettings, 'g', CMD, "Ctrl+G"},
            MenuShortcut{MenuItem::ToolsTuneRequest, juce::KeyPress::F4Key, NO_MODIFIER, "F4"},
            MenuShortcut{MenuItem::HelpUserManual, juce::KeyPress::F1Key, NO_MODIFIER, "F1"},
        };

        [[nodiscard]] const MenuShortcut* shortcutForItem(MenuItem item)
        {
            for (const auto& entry : MENU_SHORTCUTS)
            {
                if (entry.item == item)
                {
                    return &entry;
                }
            }
            return nullptr;
        }

        /// Adds a menu item carrying the reference's shortcut text and, for the
        /// three File items that have one, its reference icon. The explicit
        /// PopupMenu::Item form is required: addItem(id, text) cannot express
        /// either. [RQ-GUI-008, ADR-JUC-032 (DEC-JUC-098, DEC-JUC-099)]
        void addReferenceItem(juce::PopupMenu& menu, MenuItem itemId, const juce::String& text,
                              const char* iconData = nullptr, int iconSize = 0) // [RQ-QLT-013]
        {
            juce::PopupMenu::Item item(text);
            item.itemID = menuItemId(itemId);
            if (const auto* shortcut = shortcutForItem(itemId))
            {
                item.shortcutKeyDescription = shortcut->displayText;
            }
            if (iconData != nullptr)
            {
                item.image = juce::Drawable::createFromImageData(iconData, static_cast<size_t>(iconSize));
            }
            menu.addItem(std::move(item));
        }

        juce::String scaleItemName(float scale)
        {
            // "1x", "1.25x", ... — trailing zeros trimmed so 1.5 does not read
            // as "1.50x".
            auto text = juce::String(scale, 2).trimCharactersAtEnd("0").trimCharactersAtEnd(".");
            return text + "x";
        }
    }

    namespace
    {
        /// The displayed name of a top-level menu. Built by iterating
        /// TOP_LEVEL_MENUS so the name list and getMenuForIndex's dispatch come
        /// from one declaration of the order, rather than being coupled by
        /// position alone. [RQ-QLT-003, ADR-QLT-001 (DEC-QLT-004)]
        [[nodiscard]] const char* topLevelMenuName(TopLevelMenu menu)
        {
            using enum TopLevelMenu;
            switch (menu)
            {
                case File:
                    return "File";
                case Patch:
                    return "Patch";
                case View:
                    return "View";
                case Tools:
                    return "Tools";
                case Help:
                    return "Help";
            }
            return "";
        }
    }

    juce::StringArray MainComponent::getMenuBarNames()
    {
        juce::StringArray names;
        for (const auto menu : TOP_LEVEL_MENUS)
        {
            names.add(topLevelMenuName(menu));
        }
        return names;
    }

    int MainComponent::currentWindowWidth() const
    {
        // The content component is what carries the size RQ-SCL-001/002 state;
        // the DocumentWindow's own bounds equal it only because the port uses a
        // native title bar, so ask the content rather than rely on that.
        if (const auto* canvas = findParentComponentOfClass<ScaledCanvasComponent>())
        {
            return canvas->getWidth();
        }
        return 0;
    }

    juce::ResizableWindow* MainComponent::topLevelWindow() const
    {
        return dynamic_cast<juce::ResizableWindow*>(getTopLevelComponent());
    }

    juce::PopupMenu MainComponent::getMenuForIndex(int index, const juce::String&)
    {
        using enum MenuItem;
        juce::PopupMenu menu;
        switch (static_cast<TopLevelMenu>(index))
        {
            // Order, wording and grouping are the reference's own, read from
            // MainForm.Designer.cs's DropDownItems.AddRange calls and the
            // matching .resx strings -- not an approximation.
            // [RQ-GUI-008, ADR-JUC-032]
            case TopLevelMenu::File: // the only three icons in the whole reference
                addReferenceItem(menu, FileNew, "New", BinaryData::menu_new_png,
                                 BinaryData::menu_new_pngSize);
                addReferenceItem(menu, FileOpen, "Open", BinaryData::menu_open_png,
                                 BinaryData::menu_open_pngSize);
                menu.addSeparator();
                // The reference's "Save as" is deliberately absent: our Save
                // already always prompts for a destination (no current-file
                // path is tracked), so it IS the reference's Save as.
                // [RQ-GUI-008, owner-confirmed deviation]
                addReferenceItem(menu, FileSave, "Save", BinaryData::menu_save_png,
                                 BinaryData::menu_save_pngSize);
                menu.addSeparator();
                addReferenceItem(menu, FileExit, "Exit"); // no shortcut in the reference
                break;
            case TopLevelMenu::Patch:
                addReferenceItem(menu, PatchPrevious, "Previous");
                addReferenceItem(menu, PatchNext, "Next");
                addReferenceItem(menu, PatchGoto, "Go to patch...");
                menu.addSeparator();
                addReferenceItem(menu, PatchRandomize, "Randomize");
                addReferenceItem(menu, PatchRename, "Rename");
                addReferenceItem(menu, PatchStore, "Store");
                addReferenceItem(menu, PatchSynchronize, "Synchronize");
                break;
            case TopLevelMenu::View: // [RQ-SCL-002, RQ-SCL-003]
            {
                // Ticked from the window's ACTUAL width, never from a memory of
                // the last click: a dragged or OS-clamped window then correctly
                // shows nothing ticked. [DEC-JUC-066]
                const auto width = currentWindowWidth();
                for (std::size_t i = 0; i < WINDOW_SCALE_PRESETS.size(); ++i)
                {
                    const auto scale = WINDOW_SCALE_PRESETS[i];
                    menu.addItem(VIEW_SCALE_FIRST_ID + static_cast<int>(i), scaleItemName(scale),
                                 true, windowSizeForScale(scale).width == width);
                }
                menu.addSeparator();
                const auto* window = topLevelWindow();
                menu.addItem(VIEW_FULL_SCREEN_ID, "Full screen", true,
                             window != nullptr && window->isFullScreen());
                break;
            }
            case TopLevelMenu::Tools:
            {
                addReferenceItem(menu, ToolsSettings, "Settings");
                juce::PopupMenu singlePatches;
                singlePatches.addItem(menuItemId(ToolsGetAllSinglePatches),
                                      "Get all single patches from synth");
                singlePatches.addItem(menuItemId(ToolsExtractSinglePatches),
                                      "Extract all single patches from file");
                menu.addSubMenu("Single patches...", singlePatches);
                juce::PopupMenu allDataDump;
                allDataDump.addItem(menuItemId(ToolsBackupAllData), "Backup all data");
                allDataDump.addItem(menuItemId(ToolsRestoreAllData), "Restore all data");
                menu.addSubMenu("Backup/Restore...", allDataDump);                
                addReferenceItem(menu, ToolsTuneRequest, "Tune Request");
                // No reference counterpart -- the second sanctioned JUCE-only
                // item after the View menu, kept at the owner's decision. No
                // shortcut, since the reference has none to match.
                // [RQ-GUI-028, RQ-GUI-008]
                menu.addItem(menuItemId(ToolsPianoKeyboard), "Piano keyboard");
                // Third sanctioned JUCE-only departure, no reference
                // counterpart, no shortcut. [RQ-GUI-082, RQ-GUI-008]
                menu.addItem(menuItemId(ToolsTestDisplay), "Test display");
                break;
            }
            case TopLevelMenu::Help:
                addReferenceItem(menu, HelpUserManual, "Xplorer help");
                menu.addSeparator();
                addReferenceItem(menu, HelpReleases, "Check for new releases");
                addReferenceItem(menu, HelpWebsite, "Go to website");
                addReferenceItem(menu, HelpAbout, "About...");
                break;
        }
        // The items of the View menu are not of this list. [RQ-MLT-021, ADR-MLT-002 (DEC-MLT-016)]
        constexpr bool SUBMENUS_TOO = true;
        for (juce::PopupMenu::MenuItemIterator each(menu, SUBMENUS_TOO); each.next();)
        {
            const auto item = static_cast<MenuItem>(each.getItem().itemID);
            if (std::ranges::find(ALL_MENU_ITEMS, item) != ALL_MENU_ITEMS.end())
            {
                each.getItem().isEnabled = isAvailable(item);
            }
        }
        return menu;
    }

    bool MainComponent::applyPresetKeyToHoveredKnob(const juce::KeyPress& key)
    {
        // An unmodified press is the whole gesture, so the modifier test comes
        // first: it keeps every Ctrl/Alt/Shift combination free for the menu
        // table below and for anything a child handles, before this even looks
        // at what is under the pointer. [RQ-GUI-079]
        if (key.getModifiers().isAnyModifierKeyDown())
        {
            return false;
        }
        // The hovered component is READ LIVE from the mouse source rather than
        // cached on enter/exit — the same "read, never cache" rule the LookAndFeel
        // follows for hover (RQ-DSN-062). A cached pointer would outlive the
        // knob it names when a page-family block retargets its controls, and
        // would miss every exit the OS does not report.
        // [RQ-GUI-079, ADR-JUC-037 (DEC-JUC-125)]
        auto* knob = dynamic_cast<NumericEntryKnob*>(
            juce::Desktop::getInstance().getMainMouseSource().getComponentUnderMouse());
        if (knob == nullptr)
        {
            return false;
        }
        // getKeyCode() carries the character the pressed POSITION produces on
        // the active layout — the very value the KeyboardLayoutQuery resolved
        // for that position — so this comparison is layout-independent without
        // either side knowing which layout is active. [RQ-GUI-080]
        const auto index = presetIndexForCharacter(_presetKeys, static_cast<char32_t>(key.getKeyCode()));
        if (!index)
        {
            return false;
        }
        return knob->applyPresetValue(*index);
    }

    bool MainComponent::keyPressed(const juce::KeyPress& key)
    {
        if (_session.isBusy())
        {
            return true; // [RQ-VST-025]
        }
        // A knob under the pointer claims the number row first. No menu
        // shortcut is an unmodified character key (they are all Ctrl+letter or
        // F-keys), so the two tables cannot contend -- and this one declines
        // whenever no knob is hovered, which is every press elsewhere.
        // [RQ-GUI-079, ADR-JUC-037 (DEC-JUC-125)]
        if (applyPresetKeyToHoveredKnob(key))
        {
            return true;
        }
        // The menus, and their keys, belong to the application. [RQ-VST-018]
        if (_session.product() == Product::Plugin)
        {
            return juce::Component::keyPressed(key);
        }
        // Same dispatcher a menu click uses, so the two cannot diverge. Keys
        // outside the table return false and keep travelling -- that is what
        // leaves PageSelectorButton's Ctrl+C/Ctrl+V (RQ-GUI-027) and any
        // focused editor's own keys working. [RQ-GUI-008, ADR-JUC-032]
        for (const auto& entry : MENU_SHORTCUTS)
        {
            if (key == juce::KeyPress(entry.keyCode, entry.modifiers, 0))
            {
                menuItemSelected(menuItemId(entry.item), 0);
                return true;
            }
        }
        return juce::Component::keyPressed(key);
    }

    void MainComponent::mouseDoubleClick(const juce::MouseEvent& event)
    {
        // DisplayPanel opts out of hit-testing (setInterceptsMouseClicks(false,
        // false)), so a double click over the VFD lands here; _display's
        // bounds cover bezel and glass alike. [RQ-GUI-025]
        if (_display.getBounds().contains(event.getPosition()))
        {
            showRenameDialogForCurrentTone();
        }
    }

    // One button more than the control table: all of them, of the same size, over
    // the width of the display. [RQ-VST-018]
    void MainComponent::spreadShortcutButtons()
    {
        const auto glass = _display.getBounds().reduced(tokens::component::vfdBezelMarginH, 0);
        const auto count = static_cast<int>(_shortcutButtons.size());
        const int pitch = (glass.getWidth() - _shortcutButtons.front()->getWidth()) / (count - 1);
        for (int i = 0; i < count; ++i)
        {
            auto& button = *_shortcutButtons[static_cast<std::size_t>(i)];
            button.setTopLeftPosition(glass.getX() + i * pitch, button.getY());
        }
    }

    // Shared by the Patch menu and the button of the plugin. [RQ-GUI-008, RQ-VST-018]
    void MainComponent::synchronizeWithSynth()
    {
        // Re-fetch the current patch from the synth, the same call
        // Go to / Store already make. [ADR-JUC-032 (DEC-JUC-101)]
        _session.run([&controller = _controller]
                     { controller.sendProgramChangeAndGetSinglePatchFromSynth(controller.currentProgramNumber()); });
    }

    // Shared by the Help menu and the right click of the plugin. [RQ-VST-018]
    void MainComponent::showAbout()
    {
        // Name and version from the build, not from a literal: this
        // call site is the RQ-GUI-025 defect RQ-BLD-016 closes at its
        // root. [RQ-BLD-015, RQ-BLD-016]
        showAboutDialog(productNameAndVersion());
        // Reference AboutForm.OnLoad() greets the synth the moment the
        // About window is shown (XpanderController.cs:756, called from
        // AboutForm.cs:90). [RQ-GUI-076, RQ-CTL-061]
        _session.run([&controller = _controller] { controller.sendGreetingsToSynth(); });
    }

    // A plugin has no Help menu: a right click on the background offers About.
    // The controls take their own clicks. [RQ-VST-018]
    void MainComponent::mouseDown(const juce::MouseEvent& event)
    {
        if (_session.product() != Product::Plugin || !event.mods.isPopupMenu())
        {
            return;
        }
        juce::PopupMenu menu;
        menu.addItem(ABOUT_MENU_ITEM_ID, "About Xplorer...");
        menu.showMenuAsync(juce::PopupMenu::Options().withMousePosition().withDeletionCheck(*this),
                           [window = juce::Component::SafePointer<MainComponent>(this)](int chosen)
                           {
                               if (chosen == ABOUT_MENU_ITEM_ID && window != nullptr)
                               {
                                   window->showAbout();
                               }
                           });
    }

    // Each dialog acts in the mode it was opened in: the panel can change it
    // meanwhile. [RQ-GUI-025, RQ-MLT-009]
    void MainComponent::showRenameDialogForCurrentTone()
    {
        if (_shownMode == EditorMode::Multi)
        {
            showRenameDialog(_controller.multi().patch().name(),
                             [window = juce::Component::SafePointer<MainComponent>(this)](const std::string& name)
                             {
                                 if (window != nullptr && window->_shownMode == EditorMode::Multi)
                                 {
                                     window->renameMultiPatch(name);
                                 }
                             });
            return;
        }
        showRenameDialog(_controller.toneName(),
                         [window = juce::Component::SafePointer<MainComponent>(this)](const std::string& name)
                         {
                             if (window == nullptr || window->_shownMode != EditorMode::Single)
                             {
                                 return; // closed by its host meanwhile [RQ-VST-003]
                             }
                             auto& session = window->_session;
                             session.run([&controller = session.controller(), name] { controller.setToneName(name); });
                             session.whenIdle(
                                 [window]
                                 {
                                     if (window != nullptr)
                                     {
                                         window->_vfd->showToneInfo();
                                     }
                                 });
                         });
    }

    // [RQ-GUI-025, RQ-MLT-003]
    void MainComponent::showGotoPatchDialog()
    {
        if (_shownMode == EditorMode::Multi)
        {
            showStoreOrGotoDialog(GOTO_PATCH_DIALOG_TITLE, _controller.multi().currentNumber(),
                                  [window = juce::Component::SafePointer<MainComponent>(this)](int number)
                                  {
                                      if (window != nullptr && window->_shownMode == EditorMode::Multi)
                                      {
                                          window->chooseMultiPatch(number);
                                      }
                                  });
            return;
        }
        showStoreOrGotoDialog(GOTO_PATCH_DIALOG_TITLE, _controller.currentProgramNumber(),
                              [window = juce::Component::SafePointer<MainComponent>(this)](int program)
                              {
                                  // else closed by its host meanwhile [RQ-VST-003]
                                  if (window != nullptr && window->_shownMode == EditorMode::Single)
                                  {
                                      window->_session.run(
                                          [&controller = window->_controller, program]
                                          { controller.sendProgramChangeAndGetSinglePatchFromSynth(program); });
                                  }
                              });
    }

    // [RQ-GUI-025, RQ-MLT-012]
    void MainComponent::showStorePatchDialog()
    {
        if (_shownMode == EditorMode::Multi)
        {
            showStoreOrGotoDialog(STORE_PATCH_DIALOG_TITLE, _controller.multi().currentNumber(),
                                  [window = juce::Component::SafePointer<MainComponent>(this)](int number)
                                  {
                                      if (window != nullptr && window->_shownMode == EditorMode::Multi)
                                      {
                                          window->storeMultiPatch(number);
                                      }
                                  });
            return;
        }
        showStoreOrGotoDialog(STORE_PATCH_DIALOG_TITLE, _controller.currentProgramNumber(),
                              [window = juce::Component::SafePointer<MainComponent>(this)](int program)
                              {
                                  // else closed by its host meanwhile [RQ-VST-003]
                                  if (window != nullptr && window->_shownMode == EditorMode::Single)
                                  {
                                      window->_session.run([&controller = window->_controller, program]
                                                           { controller.storeSinglePatchToSynth(program); });
                                  }
                              });
    }

    void MainComponent::showSavePatchDialog()
    {
        // Default the file name to the tone's own name, sanitized and
        // made unique the same way RQ-CTL-003's bank extraction already
        // does — one sanitizer, not a second implementation of the same
        // rule. [RQ-GUI-077]
        //
        // Trailing spaces are trimmed first: the model pads tone names to
        // a fixed width with spaces (XPANDER's own on-synth storage
        // format), which are meaningless trailing characters in a file
        // name and not caught by the sanitizer (space is a legal file-name
        // character everywhere else in a name).
        const auto trimmedToneName = midiapp::service::trimTrailingSpaces(_controller.toneName());
        const auto documentsDirectory = juce::File::getSpecialLocation(juce::File::userDocumentsDirectory);
        const auto defaultFileName = midiapp::service::makeUniqueFilenameFromString(
            trimmedToneName, midiapp::service::SYSEX_FILE_EXTENSION_WITH_DOT,
            documentsDirectory.getFullPathName().toStdString());
        _fileChooser = std::make_unique<juce::FileChooser>(
            "Save patch", documentsDirectory.getChildFile(defaultFileName), SYSEX_FILE_FILTER);
        _fileChooser->launchAsync(
            juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles,
            [this](const juce::FileChooser& chooser)
            {
                const auto file = chooser.getResult();
                if (file != juce::File())
                {
                    _session.savePatch(file.getFullPathName().toStdString());
                }
            });
    }

    // `selectedId`, not `menuItemId`: the latter is the free function that maps
    // a MenuItem to the int JUCE hands back here, and a parameter of that name
    // would shadow it throughout the dispatch below. [RQ-QLT-001]
    void MainComponent::menuItemSelected(int selectedId, int)
    {
        using enum MenuItem;
        if (_session.isBusy())
        {
            return; // a bank is being sent [RQ-GUI-084]
        }
        if (const auto item = static_cast<MenuItem>(selectedId);
            std::ranges::find(ALL_MENU_ITEMS, item) != ALL_MENU_ITEMS.end() && !isAvailable(item))
        {
            return; // a keyboard shortcut [RQ-MLT-021]
        }
        // View menu, handled before the switch because its scale items are a
        // contiguous id range rather than individual cases. [RQ-SCL-002]
        const auto scaleIndex = selectedId - VIEW_SCALE_FIRST_ID;
        if (scaleIndex >= 0 && scaleIndex < static_cast<int>(WINDOW_SCALE_PRESETS.size()))
        {
            if (auto* window = topLevelWindow())
            {
                applyWindowScale(*window, WINDOW_SCALE_PRESETS[static_cast<std::size_t>(scaleIndex)]);
            }
            return;
        }
        if (selectedId == VIEW_FULL_SCREEN_ID) // [RQ-SCL-003, DEC-JUC-067]
        {
            if (auto* window = topLevelWindow())
            {
                // JUCE keeps the pre-fullscreen bounds itself and restores them
                // on the way back, so no geometry is remembered here.
                window->setFullScreen(!window->isFullScreen());
            }
            return;
        }

        switch (static_cast<MenuItem>(selectedId))
        {
            case FileNew:
                // Load the bundled default patch, like the reference's
                // FileOperationsManager.NewPatch(). Not a blank editor: the
                // program number comes from the file's own sysex data.
                // [RQ-GUI-008, ADR-JUC-032 (DEC-JUC-100)]
            {
                const auto file = defaultToneFile();
                if (!file.existsAsFile())
                {
                    juce::AlertWindow::showMessageBoxAsync(
                        juce::MessageBoxIconType::WarningIcon, "New patch",
                        "Unable to create a new patch: " + file.getFullPathName() + " is missing.");
                    break;
                }
                _session.run([&controller = _controller, path = file.getFullPathName().toStdString()]
                             { controller.loadXplorerTone(path); },
                             [](const std::string& reason)
                             {
                                 juce::AlertWindow::showMessageBoxAsync(
                                     juce::MessageBoxIconType::WarningIcon, "New patch",
                                     "Unable to create a new patch: " + juce::String(reason));
                             });
                break;
            }
            case FileOpen: // reuse the load action
                _shortcutActions[SHORTCUT_ID_PATCH_LOAD]();
                break;
            case FileSave:
                _shortcutActions[SHORTCUT_ID_PATCH_SAVE]();
                break;
            case FileExit:
                juce::JUCEApplication::getInstance()->systemRequestedQuit();
                break;
            case PatchNext:
                _shortcutActions[SHORTCUT_ID_PATCH_PLUS]();
                break;
            case PatchPrevious:
                _shortcutActions[SHORTCUT_ID_PATCH_MINUS]();
                break;
            case PatchGoto:
                showGotoPatchDialog();
                break;
            case PatchStore:
                showStorePatchDialog();
                break;
            case PatchRename:
                showRenameDialogForCurrentTone();
                break;
            case PatchRandomize:
                _shortcutActions[SHORTCUT_ID_PATCH_RANDOM]();
                break;
            case PatchSynchronize:
                synchronizeWithSynth(); // [RQ-GUI-008, ADR-JUC-032 (DEC-JUC-101)]
                break;
            case ToolsSettings:
                openSettingsDialog();
                break;
            case ToolsTuneRequest:
                _controller.sendTuneRequestToSynth();
                break;
            case ToolsPianoKeyboard: // [RQ-GUI-028]
                if (_pianoWindow == nullptr)
                {
                    _pianoWindow = std::make_unique<PianoWindow>(_controller);
                }
                else
                {
                    _pianoWindow->setVisible(true);
                    _pianoWindow->toFront(true);
                }
                break;
            case ToolsTestDisplay: // [RQ-GUI-082]
                displayCharacterTest();
                break;
            case HelpAbout:
                showAbout();
                break;
            // The three Help URLs, opened in the system browser exactly as the
            // reference's OpenBrowserWithUrl does — no update check of our own.
            // [RQ-GUI-008, ADR-JUC-032 (DEC-JUC-101)]
            case HelpUserManual:
                juce::URL(USER_MANUAL_URL).launchInDefaultBrowser();
                break;
            case HelpReleases:
                juce::URL(RELEASES_URL).launchInDefaultBrowser();
                break;
            case HelpWebsite:
                juce::URL(WEBSITE_URL).launchInDefaultBrowser();
                break;
            case ToolsGetAllSinglePatches:
                getAllSinglePatchesFromSynth();
                break;
            case ToolsExtractSinglePatches:
                showExtractSingleTonesDialog(_controller);
                break;
            case ToolsBackupAllData:
                backupAllData();
                break;
            case ToolsRestoreAllData:
                restoreAllData();
                break;
            // Ids outside the enumeration reach here only if JUCE reports an
            // item this component never added; ignored, as before.
            default:
                break;
        }
    }

    void MainComponent::openSettingsDialog()
    {
        // The dialog stops the controller: never during a command. [RQ-VST-025]
        _session.whenIdle(
            [window = juce::Component::SafePointer<MainComponent>(this)]
            {
                if (window != nullptr && window->_settingsDialog == nullptr)
                {
                    window->showSettingsWindow();
                }
            });
    }

    // [RQ-GUI-025, RQ-GUI-046]
    void MainComponent::showSettingsWindow()
    {
        const auto window = juce::Component::SafePointer<MainComponent>(this);
        _settingsDialog = showSettingsDialog(
            _session,
            [window](int argb) // [RQ-GUI-025]
            {
                if (window != nullptr)
                {
                    window->updateLedColour(argb);
                }
            },
            [window](const BlockPalette& palette) // [RQ-GUI-046]
            {
                if (window != nullptr)
                {
                    window->updateBlockPalette(palette);
                }
            });
    }

    void MainComponent::updateBlockPalette(const BlockPalette& palette)
    {
        // Live preview / accept / cancel-restore all land here: mutate the
        // palette in place and repaint the tree — no LookAndFeel rebuild.
        // [RQ-DSN-095, ADR-JUC-020 (DEC-JUC-038)]
        _lookAndFeel->setBlockPalette(palette);
        if (auto* top = getTopLevelComponent())
        {
            top->sendLookAndFeelChange();
        }
    }

    void MainComponent::updateLedColour(int argb)
    {
        // Live preview / accept / cancel-restore all land here, exactly as they
        // do for the block palette above: retune the colour in place and
        // repaint the tree — no LookAndFeel rebuild, so a customised block
        // palette survives with nothing to carry across.
        // [RQ-GUI-031, RQ-GUI-073, RQ-DSN-095, ADR-JUC-011, ADR-JUC-020 (DEC-JUC-113)]
        _lookAndFeel->setLedColour(juce::Colour(static_cast<juce::uint32>(argb)));
        if (auto* top = getTopLevelComponent())
        {
            top->sendLookAndFeelChange();
        }
    }

    void MainComponent::backupAllData()
    {
        _fileChooser = std::make_unique<juce::FileChooser>("Backup all data", juce::File(), SYSEX_FILE_FILTER);
        _fileChooser->launchAsync(
            juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles,
            [this](const juce::FileChooser& chooser)
            {
                const auto file = chooser.getResult();
                if (file == juce::File())
                {
                    return;
                }
                backupBank(file.getFullPathName().toStdString());
            });
    }

    void MainComponent::restoreAllData()
    {
        _fileChooser = std::make_unique<juce::FileChooser>("Restore all data", juce::File(), SYSEX_FILE_FILTER);
        _fileChooser->launchAsync(
            juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
            [this](const juce::FileChooser& chooser)
            {
                const auto file = chooser.getResult();
                if (file.existsAsFile())
                {
                    restoreBank(file.getFullPathName().toStdString());
                }
            });
    }

    // [RQ-GUI-026, RQ-GUI-084]
    void MainComponent::restoreBank(const std::string& path)
    {
        _session.sendBank(path,
                          [](const std::string& reason)
                          {
                              juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon,
                                                                    "All data dump restore", reason);
                          });
        // Done or not, the display goes back to the patch.
        _session.whenIdle(
            [window = juce::Component::SafePointer<MainComponent>(this)]
            {
                if (window != nullptr)
                {
                    window->_vfd->showToneInfo();
                }
            });
    }

    void MainComponent::onControlHovered(juce::Component* component)
    {
        if (_matrixPanel == nullptr)
        {
            return;
        }
        // A knob that is a modulation destination highlights matching dest rows.
        if (const auto* bound = dynamic_cast<BoundControl*>(component))
        {
            if (const auto destination = modulationDestinationForParameter(bound->parameterName()))
            {
                _matrixPanel->highlightDestinations(xpl::util::toUnderlying(*destination));
            }
            return;
        }
        // A page-family selector that is a modulation source highlights matching
        // source rows.
        if (const auto found = _selectorSourceId.find(component); found != _selectorSourceId.end())
        {
            if (const auto source = modulationSourceForSelector(found->second))
            {
                _matrixPanel->highlightSources(xpl::util::toUnderlying(*source));
            }
        }
    }

    void MainComponent::loadSysexFileByType(const juce::String& filePath)
    {
        if (_session.isBusy())
        {
            return; // a file dropped while a bank is being sent [RQ-GUI-084]
        }
        const auto path = filePath.toStdString();
        switch (_controller.determineSysexFileType(path))
        {
            case model::SysexFileType::SingleTone:
                if (!isAvailable(MenuItem::FileOpen)) // dropped on the window [RQ-MLT-021]
                {
                    juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::InfoIcon, "Load patch",
                                                           "Select the SINGLE tab to load a single patch.");
                    break;
                }
                _session.run([&controller = _controller, path] { controller.loadXplorerTone(path); }, // [RQ-CTL-001]
                             [](const std::string& reason)
                             {
                                 juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon,
                                                                       "Load patch", reason);
                             });
                break;

            case model::SysexFileType::AllDataDump:
                // A bank file overwrites every patch in the synth: confirm first,
                // as the reference does. [RQ-CTL-001, RQ-GUI-026]
                juce::AlertWindow::showOkCancelBox(
                    juce::MessageBoxIconType::WarningIcon, "Confirm All Data Dump Restore",
                    "The selected file is a bank file that may overwrite ALL patches "
                    "in the synth's memory. Proceed?",
                    "Restore", "Cancel", nullptr,
                    juce::ModalCallbackFunction::create(
                        [window = juce::Component::SafePointer<MainComponent>(this), path](int result)
                        {
                            if (result == MODAL_RESULT_FIRST_BUTTON && window != nullptr)
                            {
                                window->restoreBank(path);
                            }
                        }));
                break;

            case model::SysexFileType::Unknown:
            default:
                juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon,
                                                      "Warning", "Unable to determine sysex file type.");
                break;
        }
    }

    void MainComponent::getAllSinglePatchesFromSynth()
    {
        _fileChooser = std::make_unique<juce::FileChooser>(
            "Destination folder for single patch sysex files", juce::File(), juce::String());
        _fileChooser->launchAsync(
            juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
            [this](const juce::FileChooser& chooser)
            {
                const auto folder = chooser.getResult();
                if (folder == juce::File())
                {
                    return;
                }
                receiveSinglePatches(folder.getFullPathName().toStdString());
            });
    }

    /// @brief Sends a character test to the synth and displays it on the app's VFD.
    void MainComponent::displayCharacterTest()
    {
        const auto line1="ABCDEFGHIJKLMNOPQRSTUVWXYZ";
        const auto line2="0123456789<>()[]/+-*$'";
        // Send to Xpander hardware. [RQ-GUI-082]
        _session.run([&controller = _controller, line1, line2] { controller.sendDisplayCharacterTestToSynth(line1, line2); });
        // Display on app VFD for alignment verification. [RQ-GUI-082]
        _vfd->displayCharacters(line1, line2);
    }

    // [RQ-CTL-005, RQ-GUI-084]
    void MainComponent::backupBank(const std::string& path)
    {
        receive({"All data dump backup", "RECEIVING BANK",
                 model::constants::SINGLE_TONES_MAX_COUNT + model::constants::MULTI_PATCHES_MAX_COUNT, path},
                [this](const std::string& file) { _controller.backupAllDataDumpToFile(file); });
    }

    // [RQ-CTL-004, RQ-GUI-084]
    void MainComponent::receiveSinglePatches(const std::string& folder)
    {
        receive({"Single patches", "RECEIVING", model::constants::SINGLE_TONES_MAX_COUNT, folder},
                [this](const std::string& destination) { _controller.getSingleTonesFromSynth(destination); });
    }

    // The display tells the request at once: the synth can take its time, or
    // never answer. [RQ-GUI-026, RQ-GUI-084]
    void MainComponent::receive(Reception reception, const std::function<void(const std::string&)>& request)
    {
        try
        {
            request(reception.destination);
        }
        catch (const std::exception& e)
        {
            juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon, reception.title, e.what());
            return;
        }
        _reception = std::move(reception);
        _vfd->showTransfer(_reception.transfer, 0, _reception.total);
        _receptionSilence.startTimer(RECEPTION_SILENCE_MILLISECONDS);
    }

    // A bank being received, message after message. The panel stays usable: the
    // synth can stop answering. [RQ-GUI-026, RQ-GUI-084]
    void MainComponent::onAllDataDumpProgression(const controller::AllDataDumpProgressionEvent& event)
    {
        if (event.isWaitingForAllDataDumpRequest)
        {
            if (_controller.isReceivingAllDataDump()) // else ended or given up since
            {
                _reception.received = event.singlePatchCount + event.multiPatchCount;
                _vfd->showTransfer(_reception.transfer, _reception.received, _reception.total);
                _receptionSilence.startTimer(RECEPTION_SILENCE_MILLISECONDS);
            }
            return;
        }
        _receptionSilence.stopTimer();
        _vfd->showToneInfo();
        const juce::String destination(juce::CharPointer_UTF8(_reception.destination.c_str()));
        juce::AlertWindow::showMessageBoxAsync(
            event.isWritten ? juce::MessageBoxIconType::InfoIcon : juce::MessageBoxIconType::WarningIcon,
            _reception.title,
            event.isWritten ? juce::String(_reception.total) + " patches saved in:\n" + destination
                            : "The patches were received but could not be written in:\n" + destination);
    }

    // [RQ-GUI-084]
    void MainComponent::giveUpReception()
    {
        _receptionSilence.stopTimer();
        if (!_controller.isReceivingAllDataDump())
        {
            return; // its last patch came meanwhile
        }
        _controller.cancelAllDataDump();
        _vfd->showToneInfo();
        juce::AlertWindow::showMessageBoxAsync(
            juce::MessageBoxIconType::WarningIcon, _reception.title,
            "The synthesizer sends nothing more: " + juce::String(_reception.received) + "/"
                + juce::String(_reception.total)
                + " patches received, nothing was saved.\nCheck that it is on, its MIDI cables, and that SYSTEMX is "
                  "selected in its MIDI ENABLES page.");
    }

    // Uniform scale, aspect ratio preserved, canvas centred. [RQ-GUI-005, RQ-VST-019, RQ-MLT-001]
    juce::AffineTransform canvasTransform(juce::Rectangle<int> area, int height)
    {
        const auto scale = juce::jmin(static_cast<float>(area.getWidth()) / LOGICAL_CANVAS_WIDTH,
                                      static_cast<float>(area.getHeight()) / static_cast<float>(height));
        const auto scaledWidth = LOGICAL_CANVAS_WIDTH * scale;
        const auto scaledHeight = static_cast<float>(height) * scale;
        return juce::AffineTransform::scale(scale).translated(
            static_cast<float>(area.getX()) + (static_cast<float>(area.getWidth()) - scaledWidth) * 0.5F,
            static_cast<float>(area.getY()) + (static_cast<float>(area.getHeight()) - scaledHeight) * 0.5F);
    }

    ScaledCanvasComponent::ScaledCanvasComponent(Session& session)
        : _canvas(session), _menuBar(&_canvas)
    {
        addAndMakeVisible(_menuBar);
        addAndMakeVisible(_canvas);
        addAndMakeVisible(_modeTabs);
        _modeTabs.onChosen = [this](EditorMode mode) { _canvas.chooseMode(mode); };
        _canvas.onModeShown = [this] { refreshTabs(); };
        refreshTabs();
        // So the menu shortcuts still arrive when no control holds focus --
        // this is where an unfocused key event stops. [ADR-JUC-032 (DEC-JUC-099)]
        setWantsKeyboardFocus(true);
        // No setSize here: the window states the size (windowSizeForScale) and
        // this component is laid out to it. Setting it here too would be a
        // second place declaring what the launch size is. [DEC-JUC-064]
    }

    ScaledCanvasComponent::~ScaledCanvasComponent()
    {
        _menuBar.setModel(nullptr);
    }

    void ScaledCanvasComponent::resized()
    {
        auto area = getLocalBounds();
        _menuBar.setBounds(area.removeFromTop(MENU_BAR_HEIGHT));

        const auto transform = canvasTransform(area, LOGICAL_CANVAS_HEIGHT + MODE_TABS_HEIGHT);
        _canvas.setTransform(transform); // [RQ-GUI-005]
        _modeTabs.setBounds(0, LOGICAL_CANVAS_HEIGHT, LOGICAL_CANVAS_WIDTH, MODE_TABS_HEIGHT);
        _modeTabs.setTransform(transform); // [RQ-MLT-001]
    }

    // [RQ-MLT-001, RQ-MLT-002, RQ-MLT-015]
    void ScaledCanvasComponent::refreshTabs()
    {
        _modeTabs.show(_canvas.shownMode(), _canvas.isMultiAvailable());
    }

    void ScaledCanvasComponent::paint(juce::Graphics& g)
    {
        g.fillAll(juce::Colours::black); // letterbox bars when aspect differs
    }

    bool ScaledCanvasComponent::keyPressed(const juce::KeyPress& key)
    {
        // Forward DOWN to the menu owner: bubbling only goes up, so a key
        // pressed with nothing focused would otherwise die here.
        // [RQ-GUI-008, ADR-JUC-032 (DEC-JUC-099)]
        return _canvas.keyPressed(key);
    }

    bool ScaledCanvasComponent::isInterestedInFileDrag(const juce::StringArray& files)
    {
        // Reference OnDragEnter: accept a file drop; the drop handler keeps
        // only the first .syx. [reference MainForm AllowDrop]
        for (const auto& file : files)
        {
            if (file.endsWithIgnoreCase(midiapp::service::SYSEX_FILE_EXTENSION_WITH_DOT))
            {
                return true;
            }
        }
        return false;
    }

    void ScaledCanvasComponent::filesDropped(const juce::StringArray& files, int, int)
    {
        // Reference OnDragDrop: act on files[0] only, when it is an existing .syx.
        if (files.isEmpty())
        {
            return;
        }
        const auto& first = files[0];
        if (juce::File(first).existsAsFile()
            && first.endsWithIgnoreCase(midiapp::service::SYSEX_FILE_EXTENSION_WITH_DOT))
        {
            _canvas.loadSysexFileByType(first);
        }
    }
}
