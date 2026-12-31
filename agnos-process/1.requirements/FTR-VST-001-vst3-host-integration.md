# FTR-VST-001: VST3 host integration

## Overview
XplorerEditor delivered as a VST3 plugin beside the standalone application, for automating and recalling the sound of an
Oberheim Xpander or Matrix-12 from a host. Analysis: `agnos-process/1.requirements/KB-VST-vst3-knowledge-base.md`. Decisions: ADR-VST-001.

## Stakeholders
- **Owner**: xplorer2716
- **Consumers**: users of VST3 hosts; users of the standalone application

---

## Functional Requirements

### RQ-VST-001: Plugin and standalone deliverables
- **Category**: Functional
- **EARS Type**: Ubiquitous
- **Statement**: The build SHALL produce a VST3 plugin and a standalone application from the same sources, on Windows x64, macOS arm64 and Linux x64.
- **Rationale**: One code base, two products.
- **Priority**: Must
- **Acceptance Criteria**: Given a clean checkout, When the build runs on each system, Then both products exist.
- **Dependencies**: RQ-BLD-001, RQ-BLD-002

### RQ-VST-002: Preservation of the standalone application
- **Category**: Functional
- **EARS Type**: Ubiquitous
- **Statement**: The standalone application SHALL keep its menus, shortcuts, settings file and startup synchronization, and open no audio device.
- **Rationale**: The plugin must not cost the current users anything.
- **Priority**: Must
- **Acceptance Criteria**: Given the test suite and a settings file of the previous version, When the new application runs, Then the tests pass unmodified and the settings are read.
- **Dependencies**: RQ-GUI-008, RQ-SET-001, RQ-BUG-002

### RQ-VST-003: Session independent of the window
- **Category**: Functional
- **EARS Type**: Event-driven
- **Statement**: WHEN the host closes or reopens the plugin window, the plugin SHALL keep the sound, the open ports and the pending messages.
- **Rationale**: Hosts destroy the window each time it closes.
- **Priority**: Must
- **Acceptance Criteria**: Given an edited sound and an open output, When the window is closed then reopened, Then the sound is shown unchanged and the port never closed.
- **Dependencies**: None

### RQ-VST-004: Automation of model parameters
- **Category**: Functional
- **EARS Type**: Ubiquitous
- **Statement**: The plugin SHALL give the host the 187 parameters of the VCO, VCF, VCA, FM, lag, tracking, envelope, LFO and ramp blocks, each instance apart, and the 20 modulation amounts.
- **Rationale**: A paged control stands for several parameters, so the controls cannot be the automation targets.
- **Priority**: Must
- **Acceptance Criteria**: Given the plugin in a host, When its parameters are listed, Then there are 207 of them besides the MIDI controllers, among them "ENV1 ATTACK" to "ENV5 ATTACK", named as on the VFD.
- **Dependencies**: RQ-MOD-020

### RQ-VST-005: Permanence of automation identifiers
- **Category**: Functional
- **EARS Type**: Ubiquitous
- **Statement**: Each host parameter SHALL keep the same identifier and the same meaning in all later versions.
- **Rationale**: Saved projects refer to them.
- **Priority**: Must
- **Acceptance Criteria**: Given the recorded list of identifiers, When the tests run, Then none has changed or disappeared.
- **Dependencies**: RQ-VST-004

### RQ-VST-006: Automation of a hidden page
- **Category**: Functional
- **EARS Type**: Event-driven
- **Statement**: WHEN the host changes a parameter whose instance is not displayed, the plugin SHALL send it and keep the displayed page.
- **Rationale**: Automation must not move the page the user is editing.
- **Priority**: Must
- **Acceptance Criteria**: Given ENV 1 displayed, When the host changes ENV 3 Attack, Then ENV 3 Attack is sent and the window still shows ENV 1 And selecting ENV 3 shows the new value.
- **Dependencies**: RQ-VST-004, RQ-GUI-010

### RQ-VST-007: Report of changes to the host
- **Category**: Functional
- **EARS Type**: Event-driven
- **Statement**: WHEN the user or the synthesizer changes the sound, the plugin SHALL give the host the new parameter values, or tell it that the project is modified if the change has no host parameter.
- **Rationale**: Needed to record automation and to save the project.
- **Priority**: Must
- **Acceptance Criteria**: Given a host recording automation, When the user turns a knob, Then one gesture with its values is recorded under the instance displayed.
- **Dependencies**: RQ-VST-004

### RQ-VST-008: Automation of an unassigned modulation line
- **Category**: Functional
- **EARS Type**: Unwanted-behavior
- **Statement**: IF the host changes the amount of a modulation line without a source, THEN the plugin SHALL send nothing.
- **Rationale**: The synthesizer has no target for it.
- **Priority**: Must
- **Acceptance Criteria**: Given line 5 without a source, When the host changes its amount, Then no message is sent.
- **Dependencies**: RQ-VST-004

### RQ-VST-009: Sound saved in the project
- **Category**: Functional
- **EARS Type**: Event-driven
- **Statement**: WHEN the host asks for the state, the plugin SHALL give the complete patch, its name, program number and modulation matrix included.
- **Rationale**: The project must recall the sound without the synthesizer.
- **Priority**: Must
- **Acceptance Criteria**: Given an edited patch, When the state is saved then restored, Then both patches have the same bytes.
- **Dependencies**: RQ-MOD-022

### RQ-VST-010: MIDI settings saved in the project
- **Category**: Functional
- **EARS Type**: Event-driven
- **Statement**: WHEN the host gives back a state, the plugin SHALL select the synthesizer input and output, the channel, the synthesizer model and the transmit delay saved with it.
- **Rationale**: Each instance may drive another synthesizer.
- **Priority**: Must
- **Acceptance Criteria**: Given two instances with different outputs, When the project is reopened, Then each one opens its own.
- **Dependencies**: RQ-SET-002

### RQ-VST-011: Agreement with the synthesizer on project opening
- **Category**: Functional
- **EARS Type**: Complex
- **Statement**: WHILE its synthesizer input and output are open, WHEN the host gives the plugin its first state after its creation, the plugin SHALL read from the synthesizer the program of the project, compare it with the sound of the project, and, IF they differ, THEN keep the sound of the project in the editor and ask the user what to do.
- **Reading**: the program of the project is selected, then its patch requested; the answer is compared, not loaded in the editor. The program number is left out of the comparison, the name is not.
- **Outcomes**:

| Case | Editor | Synthesizer | User |
|---|---|---|---|
| Same sound | project | unchanged | told nothing |
| Different sound | project, until the answer | unchanged, until the answer | asked |
| No answer within 2 s | project | unchanged | told that the synthesizer did not answer |
| Input or output closed | project | nothing sent | told as in RQ-VST-013, for the output |

- **Question**, titled "Project sound": `Program 41 of the synthesizer differs from the sound of this project.`

| Button | Effect |
|---|---|
| `Use the synthesizer's` | the patch read replaces the sound in the editor; the host is told that the project is modified |
| `Send the project's` | the sound of the project is sent; the button is preceded by `Sending overwrites program 41 of the synthesizer.` |
| `Later`, or the dialog closed | nothing; the synchronize button (RQ-VST-018) then takes the sound of the synthesizer, and the store button writes that of the project |

- **Window closed**: many hosts open a project without the window of the plugin. The reading is done, and the question waits for the window to open.
- **Later states**: a host can give a state again, on undo for example. The plugin then reads nothing, asks nothing and sends nothing: only the editor changes.
- **Known effect**: the synthesizer changes program, so a sound being edited on it and not stored is lost.
- **Rationale**: sending a patch overwrites a program of the Xpander, seen on 2026-12-30 (`KB-VST-hardware-validation.md`), so the first version of this requirement, sending without storing, cannot be met. Reading is harmless; decision of the owner, 2026-12-30.
- **Priority**: Must
- **Acceptance Criteria**:
  - Given a synthesizer whose program is that of the project, When the project is opened, Then one program change and one request are sent, no patch is sent, and nothing is asked.
  - Given a program that differs, When the project is opened, Then the editor shows the sound of the project and the question appears once, when the window opens.
  - Given the question, When each button is chosen in turn, Then the editor and the synthesizer hold what the table says, and a patch is sent only by `Send the project's`.
  - Given a synthesizer that does not answer, When 2 s have passed, Then the user is told and the plugin works as usual.
  - Given a project already open, When the host gives another state, Then nothing is sent.
- **Dependencies**: RQ-VST-009, RQ-VST-010, RQ-VST-013, RQ-VST-018, RQ-VST-025, RQ-CTL-006

### RQ-VST-012: Silence without a saved state
- **Category**: Functional
- **EARS Type**: Unwanted-behavior
- **Statement**: IF the plugin is created without a state, THEN it SHALL open no port and send no message before an action of the user.
- **Rationale**: Hosts create plugins only to list them.
- **Priority**: Must
- **Acceptance Criteria**: Given a new instance, When no action follows, Then no port is open and nothing is sent.
- **Dependencies**: None

### RQ-VST-013: Reload without an available output
- **Category**: Functional
- **EARS Type**: Unwanted-behavior
- **Statement**: IF the saved output cannot be opened, THEN the plugin SHALL keep the sound of the project, show the name of the missing port and send nothing.
- **Rationale**: The project must survive another computer.
- **Priority**: Must
- **Acceptance Criteria**: Given a project whose output is absent, When it is reopened, Then the sound is shown and saved again unchanged.
- **Dependencies**: RQ-VST-010

### RQ-VST-014: Rejection of an unreadable state
- **Category**: Functional
- **EARS Type**: Unwanted-behavior
- **Statement**: IF a state is damaged or of an unknown later format, THEN the plugin SHALL keep its current sound, report the reason and send nothing.
- **Rationale**: A partial load would corrupt the sound.
- **Priority**: Must
- **Acceptance Criteria**: Given a truncated state, When it is restored, Then the sound is unchanged and the reason shown.
- **Dependencies**: RQ-VST-009

### RQ-VST-015: Single plugin per MIDI output
- **Category**: Functional
- **EARS Type**: Unwanted-behavior
- **Statement**: IF an output is already used by another Xplorer plugin of the same process, THEN the plugin SHALL report it and send nothing.
- **Rationale**: Two sounds for one synthesizer would overwrite each other.
- **Priority**: Must
- **Acceptance Criteria**: Given two instances, When the second chooses the output of the first, Then it reports that the output is in use.
- **Dependencies**: RQ-VST-010

### RQ-VST-016: Transmission of the playing of the host
- **Category**: Functional
- **EARS Type**: Event-driven
- **Statement**: WHEN the host gives a note, a pitch bend, an aftertouch or a controller, the plugin SHALL send it to the synthesizer output on the channel of the settings.
- **Rationale**: Lets one track hold the notes and the sound.
- **Priority**: Must
- **Acceptance Criteria**: Given channel 3 in the settings, When the host plays a note on channel 1, Then the synthesizer receives it on channel 3.
- **Dependencies**: RQ-FMW-051

### RQ-VST-017: End of the notes held by the host
- **Category**: Functional
- **EARS Type**: Event-driven
- **Statement**: WHEN the output or the channel changes, or the plugin is removed, the plugin SHALL first end each note the host holds.
- **Rationale**: Avoids hanging notes.
- **Priority**: Must
- **Acceptance Criteria**: Given a held note, When the plugin is removed, Then its end is sent before the port closes.
- **Dependencies**: RQ-VST-016

### RQ-VST-018: Plugin window without a menu bar
- **Category**: Functional
- **EARS Type**: State-driven
- **Statement**: WHILE it runs in a host, the plugin SHALL show no menu bar, and offer the eight shortcut buttons, plus one for synchronizing, and the About window by a right click on the background of the panel.
- **Rationale**: The buttons already cover the main actions; the right click saves a button for About (owner, 2026-12-30).
- **Priority**: Must
- **Acceptance Criteria**: Given the plugin window, When it opens, Then nine buttons are shown and each one runs its action And a right click on the background offers About.
- **Dependencies**: RQ-GUI-063, RQ-DSN-*, ADR-GUI-001

### RQ-VST-019: Rename and window size in the plugin
- **Category**: Functional
- **EARS Type**: Event-driven
- **Statement**: WHEN the user double-clicks the display or drags the corner of the plugin window, the plugin SHALL open the rename dialog or scale the window in proportion.
- **Rationale**: Rename exists already; the corner replaces the View menu.
- **Priority**: Must
- **Acceptance Criteria**: Given the plugin window, When its corner is dragged, Then the canvas keeps its proportions And the size returns with the project.
- **Dependencies**: RQ-GUI-025, RQ-GUI-005

### RQ-VST-020: Plugin settings without controller mapping
- **Category**: Functional
- **EARS Type**: State-driven
- **Statement**: WHILE it runs in a host, the plugin SHALL leave the automation input and the MIDI CC table out of its settings window, and ignore their saved values.
- **Rationale**: The automation of the host replaces them.
- **Priority**: Must
- **Acceptance Criteria**: Given the settings opened in a host, When the MIDI page is shown, Then neither the automation input nor the table is there.
- **Dependencies**: RQ-GUI-036, RQ-SET-002

### RQ-VST-021: Preferences shared with the application
- **Category**: Functional
- **EARS Type**: Ubiquitous
- **Statement**: The plugin SHALL read and write the interface, randomizer and logging preferences of the application, and neither read nor write its MIDI settings.
- **Rationale**: Colours belong to the user, ports to the project.
- **Priority**: Should
- **Acceptance Criteria**: Given colours chosen in the application, When the plugin opens, Then it shows them And choosing a port in the plugin leaves the settings file unchanged.
- **Dependencies**: RQ-SET-001, RQ-SET-003, RQ-SET-007

### RQ-VST-022: Independence of plugin instances
- **Category**: Functional
- **EARS Type**: Event-driven
- **Statement**: WHEN one instance or its window closes, the other instances of the process SHALL keep their look, their log and their MIDI ports.
- **Rationale**: They share one process.
- **Priority**: Must
- **Acceptance Criteria**: Given two open instances, When the first is removed, Then the second still draws, logs and sends.
- **Dependencies**: RQ-NFR-008

### RQ-VST-028: Order of the modulation matrix commands
- **Category**: Functional
- **EARS Type**: State-driven
- **Statement**: WHILE the host automates parameters, the plugin SHALL send each command of the modulation matrix once and in the order of the edits.
- **Rationale**: The synthesizer cannot return its matrix, so the image kept by the editor depends on this order (owner, 2026-12-30).
- **Priority**: Must
- **Acceptance Criteria**: Given random matrix edits during automation, When a simulated synthesizer applies the messages, Then its matrix equals the image of the editor.
- **Dependencies**: RQ-FMW-042, RQ-MOD-031

---

## Non-Functional Requirements

### RQ-VST-023: Audio thread load
- **Category**: Non-Functional
- **NFR Type**: Performance
- **EARS Type**: Ubiquitous
- **Statement**: The audio callback SHALL hand over the changes and the playing of the host without allocating memory, taking a lock or calling a MIDI device.
- **Metric**: 0 allocation, 0 lock, 0 device call
- **Measurement Method**: Test with a counting allocator, and code review
- **Priority**: Must
- **Acceptance Criteria**: Given 207 changes and 128 notes in one block, When the callback runs, Then it allocates nothing.
- **Dependencies**: None

### RQ-VST-024: Fidelity of automated movements
- **Category**: Non-Functional
- **NFR Type**: Reliability
- **EARS Type**: State-driven
- **Statement**: WHILE the host changes parameters, the plugin SHALL put the value of each changed parameter in the transmit queue at each transmit delay, and send all of them in order.
- **Metric**: 0 queued value dropped; no interval between two SysEx messages under the transmit delay
- **Measurement Method**: Test with a simulated port, against the same movement made with a knob
- **Priority**: Must
- **Acceptance Criteria**: Given a transmit delay of 20 ms, When the host moves the cutoff from 20 to 60 in one second, Then the synthesizer receives the same increments as for a knob, to one step And the last value is 60.
- **Dependencies**: RQ-CTL-020, RQ-FMW-040, RQ-FMW-042

### RQ-VST-025: Message thread availability
- **Category**: Non-Functional
- **NFR Type**: Performance
- **EARS Type**: State-driven
- **Statement**: WHILE it runs in a host, the plugin SHALL never hold the message thread more than 50 ms to wait for a MIDI delay, the delays between messages being unchanged.
- **Metric**: 50 ms at most
- **Measurement Method**: Test of each command with a simulated port
- **Priority**: Must
- **Acceptance Criteria**: Given the 100 ms delay between messages, When the user changes program, Then the call returns within 50 ms.
- **Dependencies**: RQ-CTL-006

### RQ-VST-026: Acceptance by VST3 hosts
- **Category**: Non-Functional
- **NFR Type**: Compliance
- **EARS Type**: Ubiquitous
- **Statement**: The plugin SHALL pass the VST3 validator of Steinberg and be listed, loaded and opened by each host of the owner's list.
- **Metric**: 0 failed validator test
- **Measurement Method**: Validator run by ctest, then trial by the owner
- **Priority**: Must
- **Acceptance Criteria**: Given the built plugin, When the validator runs on the three systems, Then no test fails.
- **Dependencies**: RQ-VST-001

### RQ-VST-027: Delivery of both products
- **Category**: Non-Functional
- **NFR Type**: Portability
- **EARS Type**: Ubiquitous
- **Statement**: Each archive of the canary, preprod and prod streams SHALL hold the plugin and the application.
- **Metric**: 2 products in each archive
- **Measurement Method**: Check of the packaging script
- **Priority**: Must
- **Acceptance Criteria**: Given a build without the plugin, When the archive is made, Then the workflow fails and publishes nothing.
- **Dependencies**: RQ-BLD-021, RQ-BLD-023, RQ-VST-001
