// The Settings dialog: three tabbed pages (MIDI, User interface, Randomizer)
// in one modal window. [RQ-GUI-025]
//
// LIFETIME AND OWNERSHIP -- the part that surprises people. The dialog is
// launched ASYNCHRONOUSLY (juce::DialogWindow::LaunchOptions::launchAsync at
// the bottom of this file), so showSettingsDialog returns immediately, long
// before the user has decided anything. The window owns its content
// (content.setOwned), which means SettingsContent's DESTRUCTOR is the only
// place guaranteed to run on every close path -- OK, Cancel, Escape and the
// title-bar close alike.
//
// That destructor is therefore this file's `finally`, and it carries three
// obligations, none of which can live after the launchAsync call:
//   * restart the controller that the constructor stopped  [ADR-BUG-002]
//   * resynchronize with the synth, but only if the dialog was accepted
//   * restore the colour snapshots if it was not          [DEC-JUC-038/113]
//
// LIVE PREVIEW. Colour changes apply to the real window while the picker is
// open, so the user judges them on the actual interface rather than on a
// swatch. The snapshots taken in the constructor are what makes Cancel able to
// undo that. Accepting simply commits what is already applied -- which is why
// accept() sets _accepted before closing and the destructor keys off it.
#include "SettingsDialog.hpp"

#include "BlockPalette.hpp"
#include "DesignTokens.hpp"
#include "DialogIcons.hpp"
#include "Dialogs.hpp"

#include "midiapp/service/Logger.hpp"
// PortableFormat.hpp, not <format>: see its header comment and
// [RQ-BLD-025, ADR-BLD-004 (DEC-BLD-021)] for why.
#include "midiapp/service/PortableFormat.hpp"
#include "xpl/util/EnumUtils.hpp"
#include "xplorer/app/ControlMetadata.hpp"
#include "xplorer/app/LoggingConfigResolver.hpp"
#include "xplorer/app/MidiAutomationTable.hpp"
#include "xplorer/app/Session.hpp"
#include "xplorer/model/XpanderTone.hpp"
#include "xplorer/settings/AllUsersSettings.hpp"

#include <juce_gui_extra/juce_gui_extra.h>

#include <array>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace xplorer::app
{
    namespace
    {
        // Layout grid: TASK-JUC-098, RQ-DSN-020 (audited from this file's own
        // pre-existing layout, value-preserving — every gap already divided
        // evenly into a 4px base unit).
        constexpr int LABEL_WIDTH = tokens::semantic::dialogLabelWidth;
        constexpr int ROW_HEIGHT = tokens::semantic::dialogRowHeight;
        constexpr int MARGIN = tokens::semantic::layoutMargin;
        constexpr int MIDI_CC_COLUMN_MIN_WIDTH = tokens::semantic::midiCcColumnMinWidth;

        // Shared by every row-caption Label across the MIDI/UI/Randomizer
        // pages; the matching combo-box and checkbox/radio-caption size is
        // resolved by XplorerLookAndFeel's dialog-context branch instead, so
        // a row's label and its control read as one family. Muted hint text
        // (setupHint) deliberately keeps its own smaller size.
        // [RQ-GUI-061, ADR-JUC-033 (DEC-JUC-105)]
        juce::Font dialogControlFont()
        {
            return juce::Font{juce::FontOptions{tokens::semantic::textTitle}};
        }

        // Editable CC automation table (reference MidiPage LvAutomation): one
        // row per parameter, CC picked from the reference CC-name list.
        // [RQ-GUI-036, ADR-JUC-012]
        // Backs the MIDI page's CC-assignment table. juce::TableListBoxModel is
        // a pull model: the table asks for cell contents on demand rather than
        // being populated, so this class holds the rows and the widget holds
        // nothing. Editing a mapping mutates the rows here and repaints.
        // [RQ-GUI-036, ADR-JUC-012]
        class AutomationTableModel final : public juce::TableListBoxModel
        {
        public:
            struct Row
            {
                std::string tag;
                juce::String friendly;
                int cc;
            };
            std::vector<Row> rows;
            int hoveredRow = -1; // updated by TableHoverListener; -1 = none [RQ-GUI-041]

            int getNumRows() override { return static_cast<int>(rows.size()); }

            void paintRowBackground(juce::Graphics& g, int rowNumber, int, int, bool selected) override
            {
                // Selection takes visual precedence over hover (RQ-DSN-062 ordering);
                // an unselected hovered row brightens by the shared factor. [RQ-GUI-041, ADR-JUC-017]
                if (selected)
                {
                    g.fillAll(tokens::semantic::surfaceSelected);
                }
                else if (rowNumber == hoveredRow)
                {
                    g.fillAll(tokens::semantic::surfaceRecessed.brighter(tokens::semantic::hoverBrighten));
                }
                else
                {
                    g.fillAll(tokens::semantic::surfaceRecessed);
                }
            }

            void paintCell(juce::Graphics& g, int row, int column, int width, int height, bool) override
            {
                if (column == 1 && row < static_cast<int>(rows.size()))
                {
                    g.setColour(tokens::semantic::textPrimary);
                    g.setFont(tokens::semantic::textSubtitle);
                    g.drawText(rows[static_cast<std::size_t>(row)].friendly, 4, 0, width - 6, height,
                               juce::Justification::centredLeft, true);
                }
                g.setColour(tokens::semantic::borderDefault);
                g.fillRect(width - 1, 0, 1, height);
            }

            struct CcCombo final : juce::ComboBox
            {
                AutomationTableModel& model;
                int row = -1;
                explicit CcCombo(AutomationTableModel& owner) : model(owner)
                {
                    // Number-first, owner-curated short label — RQ-GUI-059,
                    // ADR-JUC-012 DEC-JUC-102/103.
                    for (int i = 0; i < controlChangeNameCount(); ++i)
                    {
                        addItem(controlChangeDisplayLabel(i), i + 1);
                    }
                    onChange = [this]
                    {
                        if (row >= 0 && row < static_cast<int>(model.rows.size()))
                        {
                            model.rows[static_cast<std::size_t>(row)].cc = getSelectedId() - 1;
                        }
                    };
                }
                void setRow(int r)
                {
                    row = r;
                    setSelectedId(model.rows[static_cast<std::size_t>(r)].cc + 1, juce::dontSendNotification);
                }
            };

            juce::Component* refreshComponentForCell(int row, int column, bool,
                                                     juce::Component* existing) override
            {
                if (column != 2)
                {
                    delete existing;
                    return nullptr;
                }
                auto* combo = dynamic_cast<CcCombo*>(existing);
                if (combo == nullptr)
                {
                    combo = new CcCombo(*this);
                }
                combo->setRow(row);
                return combo;
            }

            void resetAll()
            {
                for (auto& r : rows)
                {
                    r.cc = unassignedControlChange();
                }
            }
        };

        // TableListBoxModel has no built-in per-row hover callback, so hover is
        // tracked manually: this listener (attached to the TableListBox, nested
        // children included so events over the CC combos still count) resolves
        // the row under the pointer and repaints only the rows whose hover state
        // changed. [RQ-GUI-041, ADR-JUC-017 (DEC-JUC-023)]
        struct TableHoverListener final : juce::MouseListener
        {
            juce::TableListBox& table;
            AutomationTableModel& model;
            TableHoverListener(juce::TableListBox& t, AutomationTableModel& m) : table(t), model(m) {}

            void mouseMove(const juce::MouseEvent& e) override { setRow(rowAt(e)); }
            void mouseEnter(const juce::MouseEvent& e) override { setRow(rowAt(e)); }
            void mouseExit(const juce::MouseEvent&) override { setRow(-1); }

            [[nodiscard]] int rowAt(const juce::MouseEvent& e) const
            {
                const auto p = e.getEventRelativeTo(&table).getPosition();
                return table.getRowContainingPosition(p.x, p.y);
            }
            void setRow(int row)
            {
                if (row == model.hoveredRow)
                {
                    return;
                }
                const int previous = model.hoveredRow;
                model.hoveredRow = row;
                if (previous >= 0)
                {
                    table.repaintRow(previous);
                }
                if (row >= 0)
                {
                    table.repaintRow(row);
                }
            }
        };

        /// Lays a "caption: control" row and returns the control's bounds.
        juce::Rectangle<int> rowBounds(juce::Rectangle<int>& area)
        {
            return area.removeFromTop(ROW_HEIGHT).reduced(0, tokens::semantic::layoutHairline);
        }

        // ---- MIDI page -----------------------------------------------------
        // Ports, channel, SysEx delay, default patch number, synth type, smart
        // all-notes-off, and the CC automation table.
        //
        // Nothing here is applied as it is edited: every page in this dialog is
        // a pure editing surface over a COPY of the settings, and only
        // SettingsContent::accept() writes them back through the service. The
        // one exception is the colour live preview on the page below, which is
        // visual only and reverted on a non-accept close.
        class MidiSettingsPage final : public juce::Component
        {
        public:
            /// A plugin is automated by its host: neither the automation input
            /// nor the CC table. [RQ-VST-020]
            MidiSettingsPage(settings::ISettingsService& settingsService, common::midi::MidiBackend& backend,
                             bool hasControllers)
                : _hasControllers(hasControllers)
            {
                const auto& midi = settingsService.allUsersSettings().midiConfig;

                const auto outputDeviceNames = backend.outputDeviceNames();
                const auto inputDeviceNames = backend.inputDeviceNames();
                addDeviceCombo(_synthOut, _synthOutLabel, "Synth output", outputDeviceNames,
                               midi.synthOutputDeviceName);
                addDeviceCombo(_synthIn, _synthInLabel, "Synth input", inputDeviceNames,
                               midi.synthInputDeviceName);
                if (_hasControllers)
                {
                    addDeviceCombo(_autoIn, _autoInLabel, "Automation input", inputDeviceNames,
                                   midi.automationInputDeviceName);
                }
                // Reference: MidiPage.Initialize()/DumpInputDevice/DumpOutputDevice logged each
                // enumerated device's capabilities; MidiBackend only exposes names, not per-device
                // capability structs, so the closest live equivalent is a count summary.
                // [RQ-FMW-074, ADR-FMW-001 (DEC-FMW-002, DEC-FMW-004)]
                XPL_LOG(midiapp::service::LogDomain::Midi, midiapp::service::TraceLevel::Verbose,
                        "MIDI devices found: " + std::to_string(outputDeviceNames.size()) + " output, "
                            + std::to_string(inputDeviceNames.size()) + " input");

                addCombo(_channel, _channelLabel, "MIDI channel");
                for (int ch = 1; ch <= 16; ++ch)
                {
                    _channel.addItem(juce::String(ch), ch);
                }
                _channel.setSelectedId(juce::jlimit(1, 16, midi.midiChannel), juce::dontSendNotification);

                addLabelledEditor(_delay, _delayLabel, "SysEx transmit delay (ms)",
                                  juce::String(midi.sysexTransmitDelay));

                addCombo(_synthType, _synthTypeLabel, "Synth type");
                _synthType.addItem("Xpander", 1);
                _synthType.addItem("Matrix-12", 2);
                _synthType.setSelectedId(midi.synthTypeIsMatrix12 ? 2 : 1, juce::dontSendNotification);

                _smartNotesOff.setButtonText("Smart all notes off");
                _smartNotesOff.setToggleState(midi.smartAllNotesOff, juce::dontSendNotification);
                addAndMakeVisible(_smartNotesOff);

                if (!_hasControllers)
                {
                    return;
                }
                addLabelledEditor(_defaultPatch, _defaultPatchLabel, "Default patch number",
                                  juce::String(midi.editingProgramNumber), DEFAULT_PATCH_MAX_DIGITS); // [RQ-GUI-086]
                // [RQ-MLT-020, RQ-MLT-022]
                addLabelledEditor(_defaultMulti, _defaultMultiLabel, "Default multi patch number",
                                  juce::String(midi.defaultMultiPatchNumber), DEFAULT_PATCH_MAX_DIGITS);
                addLabelledEditor(_multiEditDelay, _multiEditDelayLabel, "Multi edit delay (ms)",
                                  juce::String(midi.multiEditDelay), MULTI_DELAY_MAX_DIGITS);
                addLabelledEditor(_multiVoiceDelay, _multiVoiceDelayLabel, "Multi voice delay (ms)",
                                  juce::String(midi.multiVoiceDelay), MULTI_DELAY_MAX_DIGITS);
                addLabelledEditor(_multiModeDelay, _multiModeDelayLabel, "Multi mode delay (ms)",
                                  juce::String(midi.multiModeDelay), MULTI_DELAY_MAX_DIGITS);
                // CC automation table editor. [RQ-GUI-036]
                for (const auto& entry : midi.automationTable)
                {
                    if (const auto parsed = parseAutomationEntry(entry))
                    {
                        _automationModel.rows.push_back(
                            {parsed->first, juce::String(parameterDisplayName(parsed->first)), parsed->second});
                    }
                }
                _automationLabel.setText("MIDI automation table", juce::dontSendNotification);
                _automationLabel.setJustificationType(juce::Justification::centredLeft);
                _automationLabel.setFont(dialogControlFont());
                addAndMakeVisible(_automationLabel);
                _automationTable.setModel(&_automationModel);
                // "Parameter" is pinned at LABEL_WIDTH (min==max); "MIDI CC" is
                // the only flexible column, so stretch-to-fit hands it 100% of
                // any width the dialog gains or loses on resize — leaving no
                // unclaimed header area. TableListBox already fits columns to
                // the viewport width (excluding the vertical scrollbar) when
                // stretch-to-fit is active. [RQ-GUI-060, ADR-JUC-012 DEC-JUC-104]
                _automationTable.getHeader().addColumn("Parameter", 1, LABEL_WIDTH, LABEL_WIDTH, LABEL_WIDTH);
                _automationTable.getHeader().addColumn("MIDI CC", 2, MIDI_CC_COLUMN_MIN_WIDTH,
                                                       MIDI_CC_COLUMN_MIN_WIDTH, -1);
                _automationTable.getHeader().setStretchToFitActive(true);
                _automationTable.setRowHeight(ROW_HEIGHT);
                _automationTable.addMouseListener(&_tableHover, true); // nested = CC combos too [RQ-GUI-041]
                addAndMakeVisible(_automationTable);
                _resetAutomation.setButtonText("Reset all to unassigned");
                _resetAutomation.onClick = [this]
                {
                    _automationModel.resetAll();
                    _automationTable.updateContent();
                    _automationTable.repaint();
                };
                addAndMakeVisible(_resetAutomation);

                _exportHtml.setButtonText("Export as HTML");
                _exportHtml.onClick = [this] { exportMappingAsHtml(); };
                addAndMakeVisible(_exportHtml);
            }

            void applyTo(settings::AllUsersSettings::MidiConfiguration& midi) const
            {
                auto text = [](const juce::ComboBox& c)
                {
                    return c.getText() == "(none)" ? juce::String() : c.getText();
                };
                midi.synthOutputDeviceName = text(_synthOut).toStdString();
                midi.synthInputDeviceName = text(_synthIn).toStdString();
                midi.midiChannel = juce::jlimit(1, 16, _channel.getSelectedId());
                midi.sysexTransmitDelay = juce::jmax(0, _delay.getText().getIntValue());
                midi.synthTypeIsMatrix12 = _synthType.getSelectedId() == 2;
                midi.smartAllNotesOff = _smartNotesOff.getToggleState();

                if (!_hasControllers)
                {
                    return;
                }
                if (_defaultPatch.getText().isNotEmpty()) // else the former number stays [RQ-GUI-086]
                {
                    midi.editingProgramNumber = _defaultPatch.getText().getIntValue();
                }
                // An emptied field keeps the former value. [RQ-MLT-020, RQ-MLT-022]
                if (_defaultMulti.getText().isNotEmpty())
                {
                    midi.defaultMultiPatchNumber = _defaultMulti.getText().getIntValue();
                }
                const auto readDelay = [](const juce::TextEditor& field, int& delay)
                {
                    if (field.getText().isNotEmpty())
                    {
                        delay = juce::jmax(settings::AllUsersSettings::MidiConfiguration::MULTI_DELAY_MIN,
                                           field.getText().getIntValue());
                    }
                };
                readDelay(_multiEditDelay, midi.multiEditDelay);
                readDelay(_multiVoiceDelay, midi.multiVoiceDelay);
                readDelay(_multiModeDelay, midi.multiModeDelay);
                midi.automationInputDeviceName = text(_autoIn).toStdString();
                // Persist the automation rows as "NAME;CC" (reference format).
                midi.automationTable.clear();
                for (const auto& row : _automationModel.rows)
                {
                    midi.automationTable.push_back(midiapp::service::formatStr("{};{}", row.tag, row.cc));
                }
            }

            void resized() override
            {
                auto area = getLocalBounds().reduced(MARGIN);
                for (auto* combo : {&_synthOut, &_synthIn, &_autoIn, &_channel, &_synthType})
                {
                    if (_hasControllers || combo != &_autoIn)
                    {
                        place(*combo, rowBounds(area));
                    }
                }
                place(_delay, rowBounds(area));
                if (_hasControllers)
                {
                    place(_defaultPatch, rowBounds(area)); // [RQ-GUI-086]
                    // Two fields in a row, for the table to keep its height. [RQ-MLT-020, RQ-MLT-022]
                    placePair(_defaultMulti, _multiEditDelay, rowBounds(area));
                    placePair(_multiModeDelay, _multiVoiceDelay, rowBounds(area));
                }
                _smartNotesOff.setBounds(area.removeFromTop(ROW_HEIGHT).withTrimmedLeft(LABEL_WIDTH));

                area.removeFromTop(MARGIN);
                _automationLabel.setBounds(area.removeFromTop(ROW_HEIGHT));
                auto buttonRow = area.removeFromBottom(ROW_HEIGHT).reduced(0, tokens::semantic::layoutHairline);
                _resetAutomation.setBounds(buttonRow.removeFromLeft(200));
                buttonRow.removeFromLeft(tokens::semantic::layoutButtonGap);
                _exportHtml.setBounds(buttonRow.removeFromLeft(140));
                area.removeFromBottom(tokens::semantic::layoutFieldGap);
                _automationTable.setBounds(area);
            }

        private:
            void exportMappingAsHtml()
            {
                std::vector<std::pair<std::string, std::string>> rows;
                rows.reserve(_automationModel.rows.size());
                for (const auto& row : _automationModel.rows)
                {
                    rows.emplace_back(row.friendly.toStdString(), controlChangeDisplayLabel(row.cc));
                }
                const auto generatedOn =
                    juce::Time::getCurrentTime().toString(true, true).toStdString();
                const auto html = buildMidiMappingHtml(rows, generatedOn);

                _htmlChooser = std::make_unique<juce::FileChooser>(
                    "Export MIDI mapping", juce::File(), "*.html");
                _htmlChooser->launchAsync(
                    juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles,
                    [html](const juce::FileChooser& fc)
                    {
                        auto file = fc.getResult();
                        if (file == juce::File())
                        {
                            return;
                        }
                        if (file.getFileExtension().isEmpty())
                        {
                            file = file.withFileExtension("html");
                        }
                        if (file.replaceWithText(html))
                        {
                            file.startAsProcess(); // open in the default browser
                        }
                        else
                        {
                            // [RQ-FMW-076, ADR-FMW-001 (DEC-FMW-002, DEC-FMW-004)]
                            XPL_LOG(midiapp::service::LogDomain::UiEvents, midiapp::service::TraceLevel::Warning,
                                    "Unable to export automation table: "
                                        + file.getFullPathName().toStdString());
                            juce::AlertWindow::showMessageBoxAsync(
                                juce::MessageBoxIconType::WarningIcon, "Export MIDI mapping",
                                "Unable to write " + file.getFullPathName());
                        }
                    });
            }

            void place(juce::Component& control, juce::Rectangle<int> row)
            {
                control.setBounds(row.withTrimmedLeft(LABEL_WIDTH));
            }

            void placePair(juce::Component& left, juce::Component& right, juce::Rectangle<int> row)
            {
                place(left, row.removeFromLeft(row.getWidth() / 2));
                place(right, row);
            }

            void addCombo(juce::ComboBox& combo, juce::Label& label, const juce::String& caption)
            {
                label.setText(caption, juce::dontSendNotification);
                label.attachToComponent(&combo, true);
                label.setJustificationType(juce::Justification::centredRight);
                label.setFont(dialogControlFont());
                addAndMakeVisible(label);
                addAndMakeVisible(combo);
            }

            void addDeviceCombo(juce::ComboBox& combo, juce::Label& label, const juce::String& caption,
                                const std::vector<std::string>& names, const std::string& current)
            {
                addCombo(combo, label, caption);
                combo.addItem("(none)", 1);
                for (int i = 0; i < static_cast<int>(names.size()); ++i)
                {
                    combo.addItem(names[static_cast<std::size_t>(i)], i + 2);
                }
                combo.setSelectedId(1, juce::dontSendNotification);
                for (int i = 0; i < static_cast<int>(names.size()); ++i)
                {
                    if (names[static_cast<std::size_t>(i)] == current)
                    {
                        combo.setSelectedId(i + 2, juce::dontSendNotification);
                    }
                }
            }

            void addLabelledEditor(juce::TextEditor& editor, juce::Label& label, const juce::String& caption,
                                   const juce::String& value, int maxDigits = DELAY_MAX_DIGITS)
            {
                label.setText(caption, juce::dontSendNotification);
                label.attachToComponent(&editor, true);
                label.setJustificationType(juce::Justification::centredRight);
                label.setFont(dialogControlFont());
                editor.setText(value);
                editor.setInputRestrictions(maxDigits, "0123456789");
                addAndMakeVisible(label);
                addAndMakeVisible(editor);
            }

            static constexpr int DELAY_MAX_DIGITS = 6;
            static constexpr int DEFAULT_PATCH_MAX_DIGITS = 2; // 0 to 99 [RQ-GUI-086, RQ-MLT-020]
            static constexpr int MULTI_DELAY_MAX_DIGITS = 4;

            const bool _hasControllers;
            juce::ComboBox _synthOut;
            juce::ComboBox _synthIn;
            juce::ComboBox _autoIn;
            juce::ComboBox _channel;
            juce::ComboBox _synthType;
            juce::Label _synthOutLabel;
            juce::Label _synthInLabel;
            juce::Label _autoInLabel;
            juce::Label _channelLabel;
            juce::Label _synthTypeLabel;
            juce::Label _delayLabel;
            juce::TextEditor _delay;
            juce::Label _defaultPatchLabel;
            juce::TextEditor _defaultPatch;
            juce::Label _defaultMultiLabel;
            juce::TextEditor _defaultMulti;
            juce::Label _multiEditDelayLabel;
            juce::TextEditor _multiEditDelay;
            juce::Label _multiVoiceDelayLabel;
            juce::TextEditor _multiVoiceDelay;
            juce::Label _multiModeDelayLabel;
            juce::TextEditor _multiModeDelay;
            juce::ToggleButton _smartNotesOff;
            juce::Label _automationLabel;
            AutomationTableModel _automationModel; // declared before the table it backs
            juce::TableListBox _automationTable;
            TableHoverListener _tableHover{_automationTable, _automationModel};
            juce::TextButton _resetAutomation;
            juce::TextButton _exportHtml;
            std::unique_ptr<juce::FileChooser> _htmlChooser;
        };

        // ---- User interface page ------------------------------------------
        // COLOURS group (knob LED + the eight block colours + Reset to
        // defaults, presented as one coherent set) and KNOB BEHAVIOUR group
        // (movement/style radios) — owner-validated mockup layout. Every
        // colour in the group — knob LED included — previews live through the
        // LookAndFeel; the dialog owns the cancel-restore snapshots.
        // [RQ-GUI-046, RQ-GUI-073, RQ-DSN-095, ADR-JUC-020 (DEC-JUC-038/039/113)]
        // The knob LED colour and the eight functional-block colours.
        //
        // Inherits ChangeListener to follow juce::ColourSelector, which reports
        // continuously as the user drags -- that stream is what drives the live
        // preview through the two callbacks this page is constructed with.
        //
        // A block left at its default stores NO entry rather than its literal
        // colour, so a user who never customised keeps following future palette
        // revisions instead of being frozen on today's values.
        // [RQ-GUI-046, RQ-GUI-073, RQ-SET-007, ADR-JUC-020 (DEC-JUC-039)]
        class UiSettingsPage final : public juce::Component, private juce::ChangeListener
        {
        public:
            UiSettingsPage(settings::ISettingsService& settingsService,
                           std::function<void(const BlockPalette&)> onPalettePreview,
                           std::function<void(int)> onLedPreview)
                : _onPalettePreview(std::move(onPalettePreview)), _onLedPreview(std::move(onLedPreview))
            {
                const auto& ui = settingsService.allUsersSettings().uiConfig;
                _ledColour = juce::Colour(static_cast<juce::uint32>(ui.knobLedBorderColor));
                _palette = resolveBlockPalette(ui);

                _coloursGroup.setText("Colours");
                addAndMakeVisible(_coloursGroup);

                // The unity message the owner asked for: one set, one reset.
                setupHint(_unityHint,
                          "Knob and functional-block colours form one set - "
                          "Reset to defaults restores every colour below.");
                setupHint(_blockHint,
                          "Functional blocks - each colours its frame, fill, section "
                          "header and instance-selector buttons.");

                _ledLabel.setText("Knob LED colour", juce::dontSendNotification);
                _ledLabel.setFont(dialogControlFont());
                addAndMakeVisible(_ledLabel);
                _ledSwatch.colour = _ledColour;
                addAndMakeVisible(_ledSwatch);
                _ledChoose.setButtonText(CHOOSE_BUTTON_TEXT);
                _ledChoose.onClick = [this] { openColourSelector(LED_TARGET, _ledColour, _ledChoose); };
                addAndMakeVisible(_ledChoose);

                for (std::size_t i = 0; i < BLOCK_COLOUR_COUNT; ++i)
                {
                    const auto& descriptor = blockColourDescriptors()[i];
                    auto& row = _blockRows[i];
                    row.label.setText(descriptor.displayName, juce::dontSendNotification);
                    row.label.setFont(dialogControlFont());
                    addAndMakeVisible(row.label);
                    row.swatch.colour = _palette.*(descriptor.member);
                    addAndMakeVisible(row.swatch);
                    row.choose.setButtonText(CHOOSE_BUTTON_TEXT);
                    const auto target = static_cast<int>(i);
                    row.choose.onClick = [this, target]
                    {
                        const auto index = static_cast<std::size_t>(target);
                        openColourSelector(target,
                                           _palette.*(blockColourDescriptors()[index].member),
                                           _blockRows[index].choose);
                    };
                    addAndMakeVisible(row.choose);
                }

                _resetDefaults.setButtonText("Reset to defaults");
                _resetDefaults.onClick = [this] { resetToDefaults(); };
                addAndMakeVisible(_resetDefaults);
            }

            void applyTo(settings::AllUsersSettings::UiConfiguration& ui) const
            {
                ui.knobLedBorderColor = static_cast<int>(_ledColour.getARGB());

                // A block equal to its default stores NO entry, so users who
                // never customised (or who reset) keep following future palette
                // revisions. [RQ-SET-007, DEC-JUC-039]
                const auto defaults = defaultBlockPalette();
                for (std::size_t i = 0; i < BLOCK_COLOUR_COUNT; ++i)
                {
                    const auto member = blockColourDescriptors()[i].member;
                    const auto colour = _palette.*member;
                    ui.blockColours[i] = colour == defaults.*member
                                             ? std::nullopt
                                             : std::make_optional(static_cast<int>(colour.getARGB()));
                }
            }

            [[nodiscard]] int ledColourArgb() const { return static_cast<int>(_ledColour.getARGB()); }

            void paint(juce::Graphics& g) override
            {
                // Separator between the knob-LED row and the block grid.
                g.setColour(tokens::semantic::borderDefault);
                g.fillRect(_separator);
            }

            void resized() override
            {
                auto area = getLocalBounds().reduced(MARGIN);
                const int gap = tokens::semantic::layoutSectionGap;
                const int header = tokens::semantic::dialogGroupHeaderHeight;

                // ---- COLOURS group: hint, LED row, separator, block hint,
                //      2x4 grid, reset row.
                const int gridRows = static_cast<int>(BLOCK_COLOUR_COUNT) / GRID_COLUMNS;
                const int coloursHeight = header + (3 + gridRows + 1) * ROW_HEIGHT + gap + 2 * MARGIN;
                auto coloursArea = area.removeFromTop(coloursHeight);
                _coloursGroup.setBounds(coloursArea);
                auto inner = coloursArea.reduced(MARGIN).withTrimmedTop(header);
                _unityHint.setBounds(inner.removeFromTop(ROW_HEIGHT));

                auto ledRow = rowBounds(inner);
                _ledLabel.setBounds(ledRow.removeFromLeft(LABEL_WIDTH));
                _ledSwatch.setBounds(ledRow.removeFromLeft(tokens::semantic::dialogSwatchWidth)
                                         .reduced(tokens::semantic::layoutHairline));
                _ledChoose.setBounds(ledRow.removeFromLeft(tokens::semantic::dialogChooseWidth));

                auto sepArea = inner.removeFromTop(gap);
                _separator = sepArea.withSizeKeepingCentre(sepArea.getWidth(), 1);

                _blockHint.setBounds(inner.removeFromTop(ROW_HEIGHT));
                for (int r = 0; r < gridRows; ++r)
                {
                    auto row = rowBounds(inner);
                    auto left = row.removeFromLeft(row.getWidth() / GRID_COLUMNS);
                    layoutBlockCell(_blockRows[static_cast<std::size_t>(r)], left);
                    layoutBlockCell(_blockRows[static_cast<std::size_t>(r + gridRows)], row);
                }
                _resetDefaults.setBounds(
                    rowBounds(inner).removeFromRight(tokens::semantic::dialogResetWidth));
            }

        private:
            static constexpr int GRID_COLUMNS = 2;    // block-colour grid, mockup 2x4
            static constexpr int LED_TARGET = -1;     // openColourSelector target: knob LED
            static constexpr int SELECTOR_SIZE = 300; // ColourSelector call-out edge
            static constexpr const char* CHOOSE_BUTTON_TEXT = "Choose..."; // uniform per mockup

            /// A colour cell: repaints itself, so previews stay cheap.
            struct Swatch final : juce::Component
            {
                juce::Colour colour;
                void paint(juce::Graphics& g) override
                {
                    g.setColour(colour);
                    g.fillRect(getLocalBounds());
                    g.setColour(tokens::semantic::borderDefault);
                    g.drawRect(getLocalBounds());
                }
            };

            struct BlockRow
            {
                juce::Label label;
                Swatch swatch;
                juce::TextButton choose;
            };

            void setupHint(juce::Label& hint, const juce::String& text)
            {
                hint.setText(text, juce::dontSendNotification);
                hint.setColour(juce::Label::textColourId, tokens::semantic::textHint);
                hint.setFont(juce::Font{juce::FontOptions{tokens::semantic::textCaption}});
                addAndMakeVisible(hint);
            }

            void layoutBlockCell(BlockRow& row, juce::Rectangle<int> cell)
            {
                row.label.setBounds(cell.removeFromLeft(tokens::semantic::dialogBlockLabelWidth));
                row.swatch.setBounds(cell.removeFromLeft(tokens::semantic::dialogSwatchWidth)
                                         .reduced(tokens::semantic::layoutHairline));
                row.choose.setBounds(cell.removeFromLeft(tokens::semantic::dialogChooseWidth));
            }

            void openColourSelector(int target, juce::Colour current, juce::Component& anchor)
            {
                _editTarget = target;
                auto selector = std::make_unique<juce::ColourSelector>(
                    juce::ColourSelector::showColourAtTop | juce::ColourSelector::showSliders
                    | juce::ColourSelector::showColourspace);
                selector->setCurrentColour(current);
                selector->setSize(SELECTOR_SIZE, SELECTOR_SIZE);
                selector->addChangeListener(this);
                juce::CallOutBox::launchAsynchronously(std::move(selector), anchor.getScreenBounds(),
                                                       nullptr);
            }

            void changeListenerCallback(juce::ChangeBroadcaster* source) override
            {
                auto* selector = dynamic_cast<juce::ColourSelector*>(source);
                if (selector == nullptr)
                {
                    return;
                }
                const auto colour = selector->getCurrentColour();
                if (_editTarget == LED_TARGET)
                {
                    _ledColour = colour;
                    _ledSwatch.colour = colour;
                    _ledSwatch.repaint();
                    if (_onLedPreview) // live preview [DEC-JUC-113]
                    {
                        _onLedPreview(ledColourArgb());
                    }
                    return;
                }
                const auto index = static_cast<std::size_t>(_editTarget);
                _palette.*(blockColourDescriptors()[index].member) = colour;
                _blockRows[index].swatch.colour = colour;
                _blockRows[index].swatch.repaint();
                if (_onPalettePreview) // live preview [DEC-JUC-038]
                {
                    _onPalettePreview(_palette);
                }
            }

            void resetToDefaults()
            {
                // One coherent set: knob LED + all eight blocks. [RQ-GUI-046]
                _ledColour = juce::Colour(static_cast<juce::uint32>(
                    settings::defaultAllUsersSettings().uiConfig.knobLedBorderColor));
                _ledSwatch.colour = _ledColour;
                _palette = defaultBlockPalette();
                for (std::size_t i = 0; i < BLOCK_COLOUR_COUNT; ++i)
                {
                    _blockRows[i].swatch.colour = _palette.*(blockColourDescriptors()[i].member);
                }
                repaint();
                if (_onPalettePreview)
                {
                    _onPalettePreview(_palette);
                }
                if (_onLedPreview) // one set, one preview [RQ-GUI-073]
                {
                    _onLedPreview(ledColourArgb());
                }
            }

            std::function<void(const BlockPalette&)> _onPalettePreview;
            std::function<void(int)> _onLedPreview;
            juce::Colour _ledColour;
            BlockPalette _palette;
            int _editTarget = LED_TARGET;

            juce::GroupComponent _coloursGroup;
            juce::Label _unityHint;
            juce::Label _blockHint;
            juce::Label _ledLabel;
            Swatch _ledSwatch;
            juce::TextButton _ledChoose;
            juce::TextButton _resetDefaults;
            std::array<BlockRow, BLOCK_COLOUR_COUNT> _blockRows;
            juce::Rectangle<int> _separator;
        };

        // ---- Randomizer page ----------------------------------------------
        // Constraints for the Randomize command. These do not randomize
        // anything: they decide what the randomizer is ALLOWED to change, which
        // matters because an unconstrained random patch on this instrument is
        // usually silent. In particular the VCA2 envelope option is what
        // guarantees an audible result. [RQ-CTL-050, RQ-MOD-033]
        class RandomizerSettingsPage final : public juce::Component
        {
        public:
            explicit RandomizerSettingsPage(settings::ISettingsService& settingsService)
            {
                fillCombos();
                setFromConfig(settingsService.allUsersSettings().randomizerConfig);

                for (auto* toggle : {&_fm, &_noise, &_sync, &_amount, &_quantize, &_srcDest})
                {
                    addAndMakeVisible(*toggle);
                }
                _fm.setButtonText("FM");
                _noise.setButtonText("Noise");
                _sync.setButtonText("Sync");
                _amount.setButtonText("Amount");
                _quantize.setButtonText("Quantize");
                _srcDest.setButtonText("source & dest.");

                _vco2Label.setText("VCO2 random", juce::dontSendNotification);
                _matrixLabel.setText("Matrix random", juce::dontSendNotification);
                for (auto* label : {&_vco2Label, &_matrixLabel})
                {
                    label->setFont(dialogControlFont());
                    addAndMakeVisible(*label);
                }

                _randomizeAll.setButtonText("Randomize all");
                _randomizeAll.onClick = [this]
                { setFromConfig(settings::defaultRandomizerConfiguration()); };
                addAndMakeVisible(_randomizeAll);
            }

            void applyTo(settings::AllUsersSettings::RandomizerConfiguration& cfg) const
            {
                using model::EnumRandomModMatrix;
                using model::EnumRandomVCO2;
                cfg.vcoFreq = static_cast<model::EnumRandomVCOFreq>(_freq.getSelectedId() - 1);
                cfg.vcoDetune = static_cast<model::EnumRandomVCODetune>(_detune.getSelectedId() - 1);
                cfg.vca2Env = static_cast<model::EnumRandomVCAEnv>(_env.getSelectedId() - 1);

                unsigned vco2 = 0;
                if (_fm.getToggleState()) vco2 |= xpl::util::toUnderlying(EnumRandomVCO2::EnableFM);
                if (_noise.getToggleState()) vco2 |= xpl::util::toUnderlying(EnumRandomVCO2::EnableNoise);
                if (_sync.getToggleState()) vco2 |= xpl::util::toUnderlying(EnumRandomVCO2::EnableSync);
                cfg.vco2FmNoiseSync = static_cast<EnumRandomVCO2>(vco2);

                unsigned matrix = 0;
                if (_amount.getToggleState()) matrix |= xpl::util::toUnderlying(EnumRandomModMatrix::EnableAmount);
                if (_quantize.getToggleState())
                    matrix |= xpl::util::toUnderlying(EnumRandomModMatrix::EnableQuantize);
                if (_srcDest.getToggleState())
                    matrix |= xpl::util::toUnderlying(EnumRandomModMatrix::EnableSourcesAndDestinations);
                cfg.modulationMatrix = static_cast<EnumRandomModMatrix>(matrix);
            }

            void resized() override
            {
                auto area = getLocalBounds().reduced(MARGIN);
                for (auto* combo : {&_freqPair(), &_detunePair(), &_envPair()})
                {
                    auto row = rowBounds(area);
                    _labelFor(*combo).setBounds(row.removeFromLeft(LABEL_WIDTH));
                    combo->setBounds(row.removeFromLeft(200));
                }
                // Shared column widths across the two rows -- not each row's own
                // widest label -- so a checkbox aligns with its counterpart below
                // it (FM/Amount, Noise/Quantize, Sync/source & dest.). Owner
                // report 2026-08-15: only column 1 aligned before this, by
                // accident of both rows starting at the same x.
                // [RQ-GUI-069, ADR-JUC-033]
                area.removeFromTop(tokens::semantic::layoutSectionGap);
                auto vco2Row = rowBounds(area);
                _vco2Label.setBounds(vco2Row.removeFromLeft(LABEL_WIDTH));
                _fm.setBounds(vco2Row.removeFromLeft(tokens::semantic::dialogRandomizerCol1Width));
                _noise.setBounds(vco2Row.removeFromLeft(tokens::semantic::dialogRandomizerCol2Width));
                _sync.setBounds(vco2Row.removeFromLeft(tokens::semantic::dialogRandomizerCol3Width));

                auto matrixRow = rowBounds(area);
                _matrixLabel.setBounds(matrixRow.removeFromLeft(LABEL_WIDTH));
                _amount.setBounds(matrixRow.removeFromLeft(tokens::semantic::dialogRandomizerCol1Width));
                _quantize.setBounds(matrixRow.removeFromLeft(tokens::semantic::dialogRandomizerCol2Width));
                _srcDest.setBounds(matrixRow.removeFromLeft(tokens::semantic::dialogRandomizerCol3Width));

                area.removeFromTop(tokens::semantic::layoutSectionGap);
                _randomizeAll.setBounds(rowBounds(area).removeFromLeft(140).withTrimmedLeft(0));
            }

        private:
            juce::ComboBox& _freqPair() { return _freq; }
            juce::ComboBox& _detunePair() { return _detune; }
            juce::ComboBox& _envPair() { return _env; }
            juce::Label& _labelFor(juce::ComboBox& combo)
            {
                if (&combo == &_freq) return _freqLabel;
                if (&combo == &_detune) return _detuneLabel;
                return _envLabel;
            }

            void fillCombos()
            {
                addCombo(_freq, _freqLabel, "VCO frequency",
                         {"Free", "SameNote", "Third", "Fifth", "Seventh", "Octave", "Ninth", "Eleventh",
                          "Thirteenth"});
                addCombo(_detune, _detuneLabel, "VCO detune", {"Free", "Digital", "Analog"});
                addCombo(_env, _envLabel, "VCA2 envelope",
                         {"Free", "Organ", "Strings", "Percusive", "Percusive with release"});
            }

            void addCombo(juce::ComboBox& combo, juce::Label& label, const juce::String& caption,
                          const juce::StringArray& items)
            {
                label.setText(caption, juce::dontSendNotification);
                label.setFont(dialogControlFont());
                addAndMakeVisible(label);
                for (int i = 0; i < items.size(); ++i)
                {
                    combo.addItem(items[i], i + 1);
                }
                addAndMakeVisible(combo);
            }

            void setFromConfig(const settings::AllUsersSettings::RandomizerConfiguration& cfg)
            {
                using model::EnumRandomModMatrix;
                using model::EnumRandomVCO2;
                _freq.setSelectedId(xpl::util::toUnderlying(cfg.vcoFreq) + 1, juce::dontSendNotification);
                _detune.setSelectedId(xpl::util::toUnderlying(cfg.vcoDetune) + 1, juce::dontSendNotification);
                _env.setSelectedId(xpl::util::toUnderlying(cfg.vca2Env) + 1, juce::dontSendNotification);

                const auto vco2 = xpl::util::toUnderlying(cfg.vco2FmNoiseSync);
                _fm.setToggleState((vco2 & xpl::util::toUnderlying(EnumRandomVCO2::EnableFM)) != 0,
                                   juce::dontSendNotification);
                _noise.setToggleState((vco2 & xpl::util::toUnderlying(EnumRandomVCO2::EnableNoise)) != 0,
                                      juce::dontSendNotification);
                _sync.setToggleState((vco2 & xpl::util::toUnderlying(EnumRandomVCO2::EnableSync)) != 0,
                                     juce::dontSendNotification);

                const auto matrix = xpl::util::toUnderlying(cfg.modulationMatrix);
                _amount.setToggleState((matrix & xpl::util::toUnderlying(EnumRandomModMatrix::EnableAmount)) != 0,
                                       juce::dontSendNotification);
                _quantize.setToggleState(
                    (matrix & xpl::util::toUnderlying(EnumRandomModMatrix::EnableQuantize)) != 0,
                    juce::dontSendNotification);
                _srcDest.setToggleState(
                    (matrix & xpl::util::toUnderlying(EnumRandomModMatrix::EnableSourcesAndDestinations)) != 0,
                    juce::dontSendNotification);
            }

            juce::ComboBox _freq;
            juce::ComboBox _detune;
            juce::ComboBox _env;
            juce::Label _freqLabel;
            juce::Label _detuneLabel;
            juce::Label _envLabel;
            juce::Label _vco2Label;
            juce::Label _matrixLabel;
            juce::ToggleButton _fm;
            juce::ToggleButton _noise;
            juce::ToggleButton _sync;
            juce::ToggleButton _amount;
            juce::ToggleButton _quantize;
            juce::ToggleButton _srcDest;
            juce::TextButton _randomizeAll;
        };

        // ---- Logging page ---------------------------------------------------
        // Severity threshold, the three independent domain gates, and an
        // optional log-directory override. [RQ-GUI-083, RQ-FMW-070,
        // RQ-FMW-073, RQ-SET-008, ADR-FMW-001 (DEC-FMW-003)]
        class LoggingSettingsPage final : public juce::Component
        {
        public:
            explicit LoggingSettingsPage(settings::ISettingsService& settingsService)
            {
                const auto& logging = settingsService.allUsersSettings().loggingConfig;

                _severityLabel.setText("Log severity", juce::dontSendNotification);
                _severityLabel.attachToComponent(&_severity, true);
                _severityLabel.setJustificationType(juce::Justification::centredRight);
                _severityLabel.setFont(dialogControlFont());
                addAndMakeVisible(_severityLabel);
                for (std::size_t i = 0; i < SEVERITY_LABELS.size(); ++i)
                {
                    _severity.addItem(SEVERITY_LABELS[i], static_cast<int>(i) + SEVERITY_ID_OFFSET);
                }
                // Clamped the same way the wiring at startup clamps a
                // possibly-out-of-range persisted value (LoggingConfigResolver,
                // ADR-FMW-001 DEC-FMW-003), so a hand-edited settings file
                // cannot select a non-existent combo item.
                _severity.setSelectedId(
                    xpl::util::toUnderlying(resolveSeverityLevel(logging.severityLevel)) + SEVERITY_ID_OFFSET,
                    juce::dontSendNotification);
                addAndMakeVisible(_severity);

                _midiDomain.setButtonText("Log MIDI I/O");
                _midiDomain.setToggleState(logging.midiDomainEnabled, juce::dontSendNotification);
                addAndMakeVisible(_midiDomain);

                _controllerDomain.setButtonText("Log controller calls");
                _controllerDomain.setToggleState(logging.controllerDomainEnabled, juce::dontSendNotification);
                addAndMakeVisible(_controllerDomain);

                _uiDomain.setButtonText("Log UI events");
                _uiDomain.setToggleState(logging.uiDomainEnabled, juce::dontSendNotification);
                addAndMakeVisible(_uiDomain);

                _directoryLabel.setText("Log directory", juce::dontSendNotification);
                // Right-justified and attached to _directoryPath, exactly like
                // _severityLabel above -- both labels then end at the same x
                // (flush against their control's left edge). [RQ-GUI-083]
                _directoryLabel.attachToComponent(&_directoryPath, true);
                _directoryLabel.setJustificationType(juce::Justification::centredRight);
                _directoryLabel.setFont(dialogControlFont());
                addAndMakeVisible(_directoryLabel);

                _directoryOverride = logging.logDirectoryOverride;
                _directoryPath.setFont(juce::Font{juce::FontOptions{tokens::semantic::textSubtitle}});
                _directoryPath.setColour(juce::Label::textColourId, tokens::semantic::textHint);
                addAndMakeVisible(_directoryPath);

                _browse.setButtonText("Browse...");
                _browse.onClick = [this] { browseForDirectory(); };
                addAndMakeVisible(_browse);
            }

            void applyTo(settings::AllUsersSettings::LoggingConfiguration& logging) const
            {
                logging.severityLevel = _severity.getSelectedId() - SEVERITY_ID_OFFSET;
                logging.midiDomainEnabled = _midiDomain.getToggleState();
                logging.controllerDomainEnabled = _controllerDomain.getToggleState();
                logging.uiDomainEnabled = _uiDomain.getToggleState();
                logging.logDirectoryOverride = _directoryOverride;
            }

            void resized() override
            {
                auto area = getLocalBounds().reduced(MARGIN);
                auto severityRow = rowBounds(area);
                _severity.setBounds(severityRow.withTrimmedLeft(LABEL_WIDTH));

                _midiDomain.setBounds(rowBounds(area).withTrimmedLeft(LABEL_WIDTH));
                _controllerDomain.setBounds(rowBounds(area).withTrimmedLeft(LABEL_WIDTH));
                _uiDomain.setBounds(rowBounds(area).withTrimmedLeft(LABEL_WIDTH));

                area.removeFromTop(tokens::semantic::layoutSectionGap);
                // Trimmed the same LABEL_WIDTH off the left as every row
                // above (not removeFromLeft into _directoryLabel): the label
                // now attaches to _directoryPath (ctor) and right-justifies
                // itself flush against it, so both labels' text ends at the
                // same x as _severity's own left edge. [RQ-GUI-083]
                auto dirRow = rowBounds(area).withTrimmedLeft(LABEL_WIDTH);
                _browse.setBounds(dirRow.removeFromRight(tokens::semantic::dialogChooseWidth));
                dirRow.removeFromRight(tokens::semantic::layoutButtonGap);
                _directoryPath.setBounds(dirRow);
                updateDirectoryDisplay();
            }

        private:
            // juce::ComboBox item ids are 1-based (0 means "no selection"),
            // so a TraceLevel's underlying value (0..4) is offset by this to
            // become its item id.
            static constexpr int SEVERITY_ID_OFFSET = 1;
            static constexpr std::array<const char*, 5> SEVERITY_LABELS{
                "Off", "Error", "Warning", "Info", "Verbose"};

            void updateDirectoryDisplay()
            {
                const juce::String fullText = _directoryOverride.empty()
                    ? juce::String("(default: next to the settings file)")
                    : juce::String(_directoryOverride);

                // juce::Label has no built-in ellipsis mode (unlike the combo
                // box overflow handling this app already relies on elsewhere,
                // ADR-JUC-022) -- truncate by hand when the path is wider than
                // the space Browse now leaves it. [RQ-GUI-083]
                const auto& font = _directoryPath.getFont();
                const int maxWidth = _directoryPath.getWidth();
                juce::String displayText = fullText;
                if (maxWidth > 0 && juce::GlyphArrangement::getStringWidth(font, displayText) > maxWidth)
                {
                    const juce::String ellipsis = "...";
                    while (displayText.isNotEmpty()
                           && juce::GlyphArrangement::getStringWidth(font, displayText + ellipsis) > maxWidth)
                    {
                        displayText = displayText.dropLastCharacters(1);
                    }
                    displayText += ellipsis;
                }
                _directoryPath.setText(displayText, juce::dontSendNotification);
            }

            void browseForDirectory()
            {
                _directoryChooser = std::make_unique<juce::FileChooser>(
                    "Choose the log directory",
                    _directoryOverride.empty() ? juce::File() : juce::File(_directoryOverride),
                    juce::String());
                _directoryChooser->launchAsync(
                    juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
                    [this](const juce::FileChooser& fc)
                    {
                        const auto folder = fc.getResult();
                        if (folder != juce::File())
                        {
                            _directoryOverride = folder.getFullPathName().toStdString();
                            updateDirectoryDisplay();
                        }
                    });
            }

            juce::ComboBox _severity;
            juce::Label _severityLabel;
            juce::ToggleButton _midiDomain;
            juce::ToggleButton _controllerDomain;
            juce::ToggleButton _uiDomain;
            juce::Label _directoryLabel;
            juce::Label _directoryPath;
            juce::TextButton _browse;
            std::string _directoryOverride;
            std::unique_ptr<juce::FileChooser> _directoryChooser;
        };

        // ---- Dialog content ------------------------------------------------
        // Hosts the three pages and owns the accept/cancel semantics described
        // in the file header. Read its constructor and destructor together --
        // they are a matched pair (stop/start, snapshot/restore) split across
        // the asynchronous life of the window.
        class SettingsContent final : public juce::Component
        {
        public:
            SettingsContent(Session& session, std::function<void(int)> onLedColourChanged,
                            std::function<void(const BlockPalette&)> onBlockPaletteChanged)
                : _session(session), _controller(session.controller()),
                  _settingsService(session.settingsService()),
                  _onLedColourChanged(std::move(onLedColourChanged)),
                  _onBlockPaletteChanged(std::move(onBlockPaletteChanged)),
                  _originalLedColour(_settingsService.allUsersSettings().uiConfig.knobLedBorderColor),
                  _tabs(juce::TabbedButtonBar::TabsAtTop)
            {
                // The reference brackets its settings dialog with
                // Stop() ... finally { Start(); }. ShowDialog() blocks there;
                // showSettingsDialog below uses launchAsync and returns at
                // once, so the restart cannot follow the launch call — it goes
                // in this object's destructor, which the DialogWindow runs on
                // every close path. Stopping also keeps incoming MIDI from
                // mutating the tone underneath the dialog.
                // [RQ-BUG-003, ADR-BUG-002 (DEC-BUG-007)]
                _controller.stop();

                // Both colour snapshots are taken on open and restored on any
                // non-accept close (Cancel, Esc, title bar).
                // [DEC-JUC-038, DEC-JUC-113]
                _originalPalette = resolveBlockPalette(_settingsService.allUsersSettings().uiConfig);

                // [RQ-QLT-014] Held in a smart pointer until the moment
                // addTab(..., true) takes ownership.
                auto midiPage = std::make_unique<MidiSettingsPage>(_settingsService, session.backend(),
                                                                    session.product() == Product::Application);
                auto uiPage = std::make_unique<UiSettingsPage>(_settingsService, _onBlockPaletteChanged, _onLedColourChanged);
                auto randomPage = std::make_unique<RandomizerSettingsPage>(_settingsService);
                auto loggingPage = std::make_unique<LoggingSettingsPage>(_settingsService);
                _midiPage = midiPage.get();
                _uiPage = uiPage.get();
                _randomPage = randomPage.get();
                _loggingPage = loggingPage.get();

                const auto bg = tokens::semantic::surfaceRecessed;
                _tabs.addTab("MIDI", bg, midiPage.release(), true);
                _tabs.addTab("User interface", bg, uiPage.release(), true);
                _tabs.addTab("Randomizer", bg, randomPage.release(), true);
                _tabs.addTab("Logging", bg, loggingPage.release(), true); // [RQ-GUI-083]
                addAndMakeVisible(_tabs);

                _ok.setButtonText("OK");
                _cancel.setButtonText("Cancel");
                _ok.onClick = [this] { accept(); };
                _cancel.onClick = [this] { close(); };
                addAndMakeVisible(_ok);
                addAndMakeVisible(_cancel);

                // Taller: the MIDI page now hosts the scrollable automation table,
                // and two rows for the multi mode. [RQ-MLT-022]
                setSize(520, 600 + 2 * ROW_HEIGHT);
            }

            ~SettingsContent() override
            {
                // This destructor is the port's `finally`: the DialogWindow
                // owns the content, so every close path — accept, Cancel, Esc,
                // title bar — reaches here exactly once. Balances the stop()
                // in the constructor.
                // [RQ-BUG-003, ADR-BUG-002 (DEC-BUG-007)]
                _controller.start();

                // Any close that did not go through accept() reverts the live
                // preview to the snapshots taken on open — both colour groups.
                // [DEC-JUC-038, DEC-JUC-113, RQ-GUI-046, RQ-GUI-073]
                if (_accepted)
                {
                    // Accepted settings may have swapped the MIDI ports under
                    // the controller, so re-read the patch the user is on.
                    // It has to follow start() above: while the controller is
                    // stopped its input ports are stopped with it, and the
                    // synth's reply dump would reach nobody.
                    // [RQ-BUG-002, ADR-BUG-002 (DEC-BUG-008)]
                    // Not in a plugin, whose sound belongs to the project: the
                    // user asks for it with the synchronize button. [RQ-VST-012]
                    if (_session.product() == Product::Application)
                    {
                        _controller.sendProgramChangeAndGetSinglePatchFromSynth(
                            _controller.currentProgramNumber());
                    }
                    return;
                }
                if (_onBlockPaletteChanged)
                {
                    _onBlockPaletteChanged(_originalPalette);
                }
                if (_onLedColourChanged)
                {
                    _onLedColourChanged(_originalLedColour);
                }
            }

            void resized() override
            {
                auto area = getLocalBounds();
                auto buttons = area.removeFromBottom(40).reduced(MARGIN, tokens::semantic::layoutSectionGap);
                _ok.setBounds(buttons.removeFromRight(90));
                buttons.removeFromRight(tokens::semantic::layoutButtonGap);
                _cancel.setBounds(buttons.removeFromRight(90));
                _tabs.setBounds(area);
            }

        private:
            void accept()
            {
                auto settings = _settingsService.allUsersSettings();
                _midiPage->applyTo(settings.midiConfig);
                _uiPage->applyTo(settings.uiConfig);
                _randomPage->applyTo(settings.randomizerConfig);
                _loggingPage->applyTo(settings.loggingConfig);
                _settingsService.saveSettings(settings);
                // Without this, severity/domain changes only took effect after
                // a restart -- configureDiagnosticLogging() (MainComponent.cpp)
                // is the only other caller, at startup. [RQ-FMW-070, RQ-FMW-073,
                // RQ-SET-008, RQ-GUI-046, ADR-FMW-001 (DEC-FMW-003)]
                applyLoggingConfiguration(settings.loggingConfig.severityLevel,
                                           settings.loggingConfig.midiDomainEnabled,
                                           settings.loggingConfig.controllerDomainEnabled,
                                           settings.loggingConfig.uiDomainEnabled);
                // No isRunning() guard around this call: the constructor
                // stopped the controller and the destructor restarts it, so
                // it is always stopped here. The reference guards its own
                // equivalent only because its call ordering can reach it
                // running. [ADR-BUG-002 (DEC-BUG-009)]
                _session.applySettings();

                // Commit the accepted colours as the live ones; the destructor
                // must not revert them. Both are committed unconditionally: the
                // live preview has already applied them, so a "changed?" guard
                // would only make the two paths differ for no gain.
                // [DEC-JUC-039, DEC-JUC-113]
                _accepted = true;
                if (_onLedColourChanged)
                {
                    _onLedColourChanged(_uiPage->ledColourArgb());
                }
                if (_onBlockPaletteChanged)
                {
                    _onBlockPaletteChanged(resolveBlockPalette(settings.uiConfig));
                }
                close();
            }

            void close()
            {
                if (auto* dw = findParentComponentOfClass<juce::DialogWindow>())
                {
                    dw->exitModalState(0);
                }
            }

            Session& _session;
            controller::XpanderController& _controller;
            settings::ISettingsService& _settingsService;
            std::function<void(int)> _onLedColourChanged;
            std::function<void(const BlockPalette&)> _onBlockPaletteChanged;
            int _originalLedColour = 0;
            BlockPalette _originalPalette;
            bool _accepted = false;

            juce::TabbedComponent _tabs;
            MidiSettingsPage* _midiPage = nullptr;
            UiSettingsPage* _uiPage = nullptr;
            RandomizerSettingsPage* _randomPage = nullptr;
            LoggingSettingsPage* _loggingPage = nullptr;
            juce::TextButton _ok;
            juce::TextButton _cancel;
        };
    }

    juce::DialogWindow* showSettingsDialog(Session& session, std::function<void(int)> onLedColourChanged,
                            std::function<void(const BlockPalette&)> onBlockPaletteChanged)
    {
        juce::DialogWindow::LaunchOptions options;
        options.content.setOwned(
            new SettingsContent(session, std::move(onLedColourChanged), std::move(onBlockPaletteChanged)));
        options.dialogTitle = "Settings";
        options.dialogBackgroundColour = tokens::semantic::surfaceBase;
        options.escapeKeyTriggersCloseButton = true;
        options.useNativeTitleBar = true;
        options.resizable = true; // the automation table benefits from more height
        // The window is native OS chrome (useNativeTitleBar above): its icon is
        // set once here, on the ComponentPeer, not painted by XplorerLookAndFeel
        // each frame like everything else in the app. [RQ-GUI-070, RQ-GUI-072]
        auto* window = options.launchAsync();
        applyDialogTitleBarIcon(*window, DialogIcon::Settings);
        return window;
    }
}
