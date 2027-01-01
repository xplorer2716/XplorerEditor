# FTR-MLT-001: Multi patch editor

## Overview
Edition of the multi patches of the Xpander in the application: each voice receives a single patch, its level, its place and its source; the
patch also holds the zones and one vibrato.

## Stakeholders
- **Owner**: owner of the project
- **Consumers**: users of the application with an Xpander

**Reference of the look**, accepted by the owner on 2027-01-01: `juce/tools/multi-mockup-xpander.svg`, and `multi-mockup-matrix12.svg` for 12 voices.

## Out of scope, first version
- Edition of the sound of a voice from the MULTI tab: only the number of its single patch is chosen (owner, 2027-01-01).
- Multi patches of the Matrix-12: RQ-MLT-015 (owner, 2027-01-01).
- VST3 plugin: it keeps its present behaviour and shows no tab (owner, 2027-01-01).
- Multi patch files: later. A multi patch without its single patches makes little sense; the backup and the restoration of the memory hold both (owner, 2027-01-01).
- Automation of the multi settings, randomizer.

---

## Functional Requirements

### RQ-MLT-001: Mode selection by tabs
- **Category**: Functional
- **EARS Type**: Event-driven
- **Statement**: WHEN the user selects the tab SINGLE or MULTI at the bottom of the main window, the application SHALL show the editor of that mode and put the Xpander in the same mode.
- **Place**: a strip under the present canvas, which does not change; the window of the application becomes higher by that strip, in both modes.
- **Rationale**: Choice of the owner. Messages: FACT-MID-078.
- **Priority**: Must
- **Acceptance Criteria**:
  - Given the SINGLE tab, When the user selects MULTI, Then the multi editor is shown and one MULTI message is sent.
  - Given the MULTI tab, When the user selects it again, Then nothing is sent, since MULTI would start a comparison (FACT-OWM-087).
  - Given the application starts, When the window opens, Then the SINGLE tab is selected.
- **Dependencies**: RQ-GUI-001, RQ-MLT-012

### RQ-MLT-002: Tab following the panel
- **Category**: Functional
- **EARS Type**: Event-driven
- **Statement**: WHEN the Xpander reports that SINGLE or MULTI was pressed on its panel, the application SHALL select the tab of that mode without sending the mode back.
- **Rationale**: Choice of the owner. Messages: FACT-MSR-044.
- **Priority**: Must
- **Acceptance Criteria**: Given the SINGLE tab, When the MULTI message is received, Then the MULTI tab is selected and no mode message is sent.
- **Dependencies**: RQ-MLT-001

### RQ-MLT-003: Multi patch selection
- **Category**: Functional
- **EARS Type**: Event-driven
- **Statement**: WHEN a multi patch number from 0 to 99 is chosen in the MULTI tab, the application SHALL select that patch on the Xpander, read it and show its 58 values.
- **Entry in the mode**, by the tab or by the panel: the first time in the session, the application selects the default number (RQ-MLT-020), since the Xpander does not report the one it holds (FACT-MSR-044). The next times, it selects nothing: the Xpander kept its patch and its edits (FACT-MSR-074), and a selection would lose them (FACT-MSR-075).
- **Number already selected**: chosen again, it loads the stored patch again, as on the panel (FACT-MSR-075).
- **Rationale**: The editor and the synthesizer must start from the same patch. A request gives the stored patch (FACT-MSR-064).
- **Priority**: Must
- **Acceptance Criteria**:
  - Given the witness patch of FACT-MSR-047 in M01, When the user chooses 1, Then each control shows the value of FACT-MSR-040.
  - Given the default number 12, When MULTI is entered for the first time, Then multi patch 12 is selected on the Xpander, read and shown.
  - Given an edit not stored, When the user goes to SINGLE then back to MULTI, Then no patch is selected and the tab still shows the edit.
  - Given the number 99, When the user presses +, Then multi patch 0 is selected.
  - Given a patch selected and not read yet, When a setting is changed, Then it is refused: the answer would erase it.
  - Given no answer, When the wait ends, after 5 seconds, Then the user is told and the former values stay.
- **Dependencies**: RQ-MLT-014, RQ-MLT-020, RQ-CTL-007

### RQ-MLT-020: Default multi patch number
- **Category**: Functional
- **EARS Type**: Ubiquitous
- **Statement**: The application SHALL offer a field `Default multi patch number`, from 0 to 99, in the MIDI page of its settings, keep it between sessions, and select that multi patch at the first entry in multi mode.
- **Detail**: 0 as long as the user chose nothing; an empty field keeps the former number. The plugin has no such field.
- **Rationale**: Asked by the owner, 2027-01-01, as for the single patches (RQ-GUI-086).
- **Priority**: Must
- **Acceptance Criteria**:
  - Given the number 12 accepted in the settings, When the application starts again, Then the field shows 12.
  - Given a settings file of a former version, When it is read, Then the number is 0 and the other settings do not change.
- **Dependencies**: RQ-MLT-003, RQ-GUI-086, RQ-SET-002

### RQ-MLT-022: Multi mode delays in the settings
- **Category**: Functional
- **EARS Type**: Ubiquitous
- **Statement**: The application SHALL offer in the MIDI page of its settings three delays of the multi mode, in milliseconds, keep them between sessions, and use them for what it sends in that mode.

  | Field | Default | Waited after |
  |---|---|---|
  | `Multi edit delay (ms)` | 50 | a page or a setting |
  | `Multi voice delay (ms)` | 100 | each message that gives a voice its single patch, or selects a patch |
  | `Multi mode delay (ms)` | 250 | a change of mode |

- **Detail**: 20 at least; a smaller number becomes 20, an empty field keeps the former one. The delay of the single mode does not change. The plugin has no such fields.
- **Rationale**: Measured on two computers (FACT-MSR-085, FACT-MSR-086, FACT-MSR-087); adjustable, asked by the owner, 2027-01-01. Below 50 ms, edits can change a stored single patch (FACT-MSR-088).
- **Priority**: Must
- **Acceptance Criteria**:
  - Given other delays accepted in the settings, When the application starts again, Then the fields show them.
  - Given a settings file of a former version, When it is read, Then the delays are 50, 100 and 250.
  - Given 5 typed in a field, When the settings are accepted, Then 20 is kept.
- **Dependencies**: RQ-MLT-018, RQ-SET-002

### RQ-MLT-004: Voice mixer
- **Category**: Functional
- **EARS Type**: Ubiquitous
- **Statement**: The MULTI tab SHALL show one column for each voice, with these settings:

  | Setting | Values |
  |---|---|
  | Single patch | 0 to 99, with its name (RQ-MLT-005) |
  | Transpose | -36 to +24 semitones |
  | Pan | LEFT, LF2, LF1, MID, RT1, RT2, RIGHT, DIR |
  | Volume | 0 to 63 |
  | Source | ZONE 1 to 3, CV 1 to 6, MIDI 1 to 16 |

- **Look**: the volume is a vertical fader; transpose, pan and volume always show their value.
- **Colours**: the columns go two by two, in the colours of the zones in order: voices 1 and 2 as zone 1, 3 and 4 as zone 2, and so on. This does not tell which zone plays the voice: the source box does, in the colour of its zone, grey for CV and MIDI.
- **Rationale**: FACT-MSR-040, FACT-MSR-053, FACT-OWM-144, FACT-OWM-145, FACT-OWM-150. The lowest transpose is that of the instrument (owner, 2027-01-01): FACT-OWM-146 says -24. Look and colours: owner, 2027-01-01. No detune: the dump has no place for it.
- **Priority**: Must
- **Acceptance Criteria**:
  - Given a multi patch read, When the tab is shown, Then the 6 columns show the 30 values of the voices.
  - Given voice 1 on ZONE 2, When the tab is shown, Then its column has the colour of zone 1 and its source box that of zone 2.
  - Given any control of the mixer, When it is moved to its ends, Then it stays within the values of the table.
- **Dependencies**: RQ-GUI-032, RQ-GUI-034, RQ-MLT-016, RQ-DSN-001

### RQ-MLT-005: Single patch names
- **Category**: Functional
- **EARS Type**: State-driven
- **Statement**: WHILE the name of a single patch given to a voice is known, the application SHALL show it beside its number.
- **Narrow columns**: with 12 voices, the name is above the number, and a tooltip gives the number and the whole name.
- **Detail**: the names are read from the Xpander. Until a name is known, the number is shown alone and stays usable. A single patch stored by the application updates its name.
- **Rationale**: A multi patch holds the numbers only.
- **Priority**: Should
- **Acceptance Criteria**:
  - Given voice 1 on single patch 22, When that patch has been read, Then its number and its name are shown.
  - Given 12 voices, When the pointer stays on a name, Then the tooltip shows the number and the whole name.
  - Given names being read, When the user edits a setting, Then the edit is sent before the reading goes on.
- **Dependencies**: RQ-MLT-004, RQ-MOD-023

### RQ-MLT-006: Zone settings
- **Category**: Functional
- **EARS Type**: Ubiquitous
- **Statement**: The MULTI tab SHALL show for each zone its input (1 to 16, OMNI), its low and high limits (0 to 127) and its mode (ROTATE, REASSIGN, RESET, UNI-LOW, UNI-HIGH, UNI-LAST).
- **Colours**: each zone has its own, shared by its settings and its bar. The separators VOICES and ZONES have two different colours.
- **Rationale**: FACT-MSR-040, FACT-MSR-053, FACT-OWM-152 to FACT-OWM-154. FACT-MID-016 gives 1 to 127 for the limits, the owner's manual 0 to 127: the latter is right, 0 was accepted by the Xpander (TASK-MLT-016).
- **Limits**: a limit that passes the other one takes it along, both then having the same value, as on the panel (owner, 2027-01-01).
- **Priority**: Must
- **Acceptance Criteria**: Given a multi patch read, When the tab is shown, Then the 3 zones show their 12 values, and each limit also shows its note name, note 60 being C3 as in the piano window (owner, 2027-01-01).
- **Dependencies**: RQ-GUI-032, RQ-MLT-016, RQ-DSN-001

### RQ-MLT-007: Zone ranges on a keyboard
- **Category**: Functional
- **EARS Type**: Event-driven
- **Statement**: WHEN the user drags an end of the bar of a zone, drawn above a keyboard of 128 notes, the application SHALL set the limit of that zone to the note reached.
- **Detail**: one bar for each zone, so that overlaps are seen (FACT-OWM-155). An end that passes the other one takes it along (RQ-MLT-006). Each bar carries its number: colour is not its only mark.
- **Priority**: Must
- **Acceptance Criteria**:
  - Given zone 2 from 50 to 60, When its right end is dragged to note 72, Then the high limit shows 72 and is sent.
  - Given zone 2 from 50 to 60, When its left end is dragged to note 72, Then both limits show 72 and are sent.
  - Given a limit changed by its control or on the panel, When the value arrives, Then the bar follows.
  - Given a patch whose low limit is above the high one, When it is read, Then both values are shown unchanged and the bar is marked empty.
- **Dependencies**: RQ-MLT-006, RQ-DSN-001, RQ-DSN-051

### RQ-MLT-008: Vibrato settings
- **Category**: Functional
- **EARS Type**: Ubiquitous
- **Statement**: The MULTI tab SHALL show the vibrato of the patch: speed and amplitude (0 to 63), wave (TRIANGLE, UP SAW, DOWN SAW, SQUARE, RANDOM, NOISE), lag (off, on), and, for the speed and for the amplitude, a source (OFF, LEV2, PED2) and its amount (0 to 63).
- **Look**: the lag is a list OFF / ON, like the other settings tied to the block (owner, 2027-01-01).
- **Rationale**: FACT-MSR-040, FACT-MSR-053, FACT-OWM-147 to FACT-OWM-149.
- **Priority**: Must
- **Acceptance Criteria**: Given the witness patch of FACT-MSR-047, When it is read, Then the block shows speed 41, lag on, SQUARE, amplitude 42, LEV2 20 and PED2 30.
- **Dependencies**: RQ-GUI-032, RQ-DSN-001

### RQ-MLT-009: Multi patch name
- **Category**: Functional
- **EARS Type**: Event-driven
- **Statement**: WHEN the user accepts a name in the rename window while the MULTI tab is selected, the application SHALL write the multi patch shown, with this name, under its number in the Xpander, then select it and read it again.
- **Detail**: same command and window as for a single patch (`Rename`, F9), which acts on the selected tab. Up to 8 characters, ASCII 32 to 95; lower case letters become capitals; a shorter name is completed with spaces.
- **Consequence**: the edits not stored are stored with the name, as for a single patch.
- **Rationale**: Asked by the owner, 2027-01-01. A dump is stored as sent (FACT-MSR-063), and the number typed again loads the stored patch (FACT-MSR-075, tried on the panel; by MIDI to be checked with the code). The name cannot be edited at a known place (FACT-MSR-066).
- **Priority**: Must
- **Acceptance Criteria**:
  - Given multi patch 10, When the user names it `split`, Then the name read in multi patch 10 is `SPLIT` and 3 spaces.
  - Given volume 1 edited and not stored, When the patch is renamed, Then the patch read holds this volume too, and no edit is left to store.
  - Given the rename window cancelled, When it closes, Then nothing is sent.
- **Dependencies**: RQ-MLT-012, RQ-MLT-014, RQ-GUI-081

### RQ-MLT-010: Live edition of settings
- **Category**: Functional
- **EARS Type**: Event-driven
- **Statement**: WHEN a setting of RQ-MLT-004 to RQ-MLT-008 is changed in the MULTI tab, the application SHALL send its new value to the edited multi patch of the Xpander, without storing it.
- **Outside the multi mode**: a setting changed while the Xpander is in single mode waits for the multi mode to come back.
- **Stop of the sending**, as when the settings open: the messages already asked leave first, within 3 seconds.
- **Rationale**: The effect must be heard. All these values are accepted from outside (FACT-MSR-065, FACT-MSR-067).
- **Priority**: Must
- **Acceptance Criteria**:
  - Given each setting changed once, When the patch is stored on the Xpander and read, Then each value is the one shown.
  - Given a single patch chosen for a voice, When the sending stops at once, Then the voice has its patch and is not left selected.
  - Given a single patch chosen for a voice, When it has been sent, Then no voice stays selected on the Xpander and no single patch of the memory changed.
- **Dependencies**: RQ-MLT-018, RQ-NFR-001

### RQ-MLT-011: Edits made on the panel
- **Category**: Functional
- **EARS Type**: Event-driven
- **Statement**: WHEN a setting, a voice selection or a patch number is changed on the panel of the Xpander in multi mode, the application SHALL update the MULTI tab without sending the change back.
- **Detail**: a knob gives its movement, a button its value (FACT-MSR-042). A program change gives a single patch to the voice while one is selected, else selects a multi patch (FACT-MSR-044).
- **Limit**: characters edited on the page of the name are not followed (FACT-MSR-066).
- **Priority**: Must
- **Acceptance Criteria**:
  - Given volume 3 at 62, When its knob sends +5, Then the tab shows 63.
  - Given PATCH EDIT 2 pressed, When program change 21 is received, Then voice 2 shows single patch 21 and the multi patch number does not change.
  - Given no voice selected, When program change 5 is received, Then multi patch 5 is read and shown.
- **Dependencies**: RQ-MLT-002, RQ-GUI-003

### RQ-MLT-012: Safe multi patch storage
- **Category**: Functional
- **EARS Type**: Event-driven
- **Statement**: WHEN the user stores the multi patch under a number from 0 to 99, the application SHALL write all its values and its name in that multi patch, and change no other patch of the memory.
- **Rationale**: The store message writes a single patch while a voice is selected (FACT-MSR-045).
- **Priority**: Must
- **Acceptance Criteria**:
  - Given a voice selected on the panel, When the user stores in 10, Then multi patch 10 holds the values shown and the 100 single patches are unchanged.
  - Given the patch stored, When it is read again, Then the 58 values are those shown.
- **Dependencies**: RQ-MLT-009, RQ-MLT-014

### RQ-MLT-013: Warning before losing edits
- **Category**: Functional
- **EARS Type**: Event-driven
- **Statement**: WHEN the user asks in the application to load a multi patch, the same or another, or to end the application while the multi patch holds edits not stored, the application SHALL ask whether to continue before it sends anything.
- **Limit**: a change made on the panel of the Xpander cannot be held back: no question is asked.
- **Change of mode**: no question, the edits are kept (FACT-MSR-074).
- **Priority**: Should
- **Acceptance Criteria**:
  - Given an edit not stored, When the user chooses another patch and cancels, Then the patch, the values and the Xpander are unchanged.
  - Given an edit not stored, When the user selects the SINGLE tab, Then no question is asked.
  - Given no edit since the last reading or storage, When the user chooses another patch, Then no question is asked.
- **Dependencies**: RQ-MLT-003

### RQ-MLT-014: Multi patch dump format
- **Category**: Functional
- **EARS Type**: Ubiquitous
- **Statement**: The application SHALL read and write the multi patch dump of the Xpander, 123 bytes holding 58 values, without changing a value that the user did not edit.
- **Rationale**: FACT-MSR-040, FACT-MSR-053, FACT-MSR-063. The structure of FACT-XSH-089 is wrong on the detune, the single patches and the name.
- **Priority**: Must
- **Acceptance Criteria**:
  - Given the 100 multi patches of FACT-BKP-001, When each is read then written, Then the bytes are the same.
  - Given a value outside its range, such as single patch 127, When the patch is read, Then the application goes on, marks the value as invalid and keeps it until the user changes it.
  - Given a dump of another size or device, When it is received, Then it is refused and the shown patch does not change.
- **Dependencies**: RQ-MOD-001

### RQ-MLT-015: Multi mode refusal on Matrix-12
- **Category**: Functional
- **EARS Type**: State-driven
- **Statement**: WHILE the synth type of the settings is Matrix-12, the application SHALL disable the MULTI tab, tell why, and send no multi patch message apart from the backup and the restoration of the memory.
- **Text**: `Multi patches are available for the Xpander only.`
- **Rationale**: The format of the Matrix-12 is not confirmed and no Matrix-12 is available. Owner, 2027-01-01.
- **Priority**: Must
- **Acceptance Criteria**:
  - Given the type Matrix-12, When the pointer is on the MULTI tab, Then the text appears and a click sends nothing.
  - Given the MULTI tab shown, When the type becomes Matrix-12, Then the SINGLE tab is selected.
- **Dependencies**: RQ-CTL-005, RQ-CTL-062, RQ-GUI-043, RQ-SET-002

### RQ-MLT-016: Layout by voice count
- **Category**: Functional
- **EARS Type**: Ubiquitous
- **Statement**: The MULTI tab SHALL lay out its columns, zones and bars from the numbers of voices and zones of the synthesizer, and fit 12 voices and 6 zones at the 1x window size.
- **Rationale**: The Matrix-12 has 6 zones (FACT-MID-016) and 12 voices (FACT-MID-081). Its layout is prepared, not delivered: see RQ-MLT-015.
- **Priority**: Should
- **Acceptance Criteria**:
  - Given 6 voices and 3 zones, When the tab is laid out, Then the columns use the whole width of the mixer.
  - Given 12 voices and 6 zones in a test, When the tab is laid out at the 1x window size, Then no control overlaps another or is cut.
- **Dependencies**: RQ-SCL-001, RQ-GUI-005, RQ-DSN-001

### RQ-MLT-017: Edited single patch protection
- **Category**: Functional
- **EARS Type**: State-driven
- **Statement**: WHILE the MULTI tab is selected, the application SHALL neither change the single patch held by the SINGLE tab nor send its settings to the Xpander.
- **Detail**: this covers the messages of the panel, the program changes of both inputs and the control changes of the automation input.
- **Automation off** (owner, 2027-01-01): the program changes and the control changes of the automation table that come from the automation input are ignored, not kept for later. They aim at one single patch, while a multi patch plays up to six. The notes and the other messages still pass, on the channel they came with: each zone and voice can have its own (FACT-MSR-040).
- **Rationale**: The program reads every program change as a single patch today; in multi mode, the same message names a multi patch or a voice (FACT-MSR-044).
- **Priority**: Must
- **Acceptance Criteria**:
  - Given an edited single patch, When the user goes to MULTI, edits, then comes back, Then the SINGLE tab shows the same single patch with its edits and the Xpander plays it.
  - Given the MULTI tab, When a control change of the automation table or a program change comes from the automation input, Then nothing is sent and no setting changes, in either tab.
  - Given the MULTI tab, When a note comes on channel 5 from the automation input, Then it is sent to the Xpander on channel 5.
  - Given the MULTI tab, When program change 12 comes from the Xpander, Then the number of the single patch does not change.
- **Dependencies**: RQ-MLT-001, RQ-CTL-008, RQ-CTL-024

### RQ-MLT-021: Unavailable commands in multi mode
- **Category**: Functional
- **EARS Type**: State-driven
- **Statement**: WHILE the MULTI tab is selected, the application SHALL disable the commands that have no multi version: randomize, open, save and the other commands on a patch file or on the sound of a single patch.
- **Detail**: previous, next, go to, rename, store and the settings stay available, on the multi patch. Backup and restoration of the memory do not change.
- **Rationale**: Out of the first version (owner, 2027-01-01). A command left active would change the hidden single patch.
- **Priority**: Must
- **Acceptance Criteria**:
  - Given the MULTI tab, When the buttons and the menus are shown, Then these commands are disabled, and their keyboard shortcuts do nothing.
  - Given the SINGLE tab selected again, When the buttons are shown, Then all are available.
- **Dependencies**: RQ-MLT-001, RQ-MLT-017, RQ-GUI-021, RQ-GUI-043

---

## Non-Functional Requirements

### RQ-MLT-018: Edit accuracy across pages
- **Category**: Non-Functional
- **NFR Type**: Reliability
- **EARS Type**: Ubiquitous
- **Statement**: The application SHALL have every multi edit applied to the setting it aims at, whatever the order of the edits.
- **Metric**: 0 wrong value among the 58 after 100 edits that change page each time, at the default delays of RQ-MLT-022.
- **Measurement Method**: run on the real Xpander, patch stored then read and compared. At 30 ms, 16 values were wrong (FACT-MSR-087).
- **Priority**: Must
- **Acceptance Criteria**: Given 100 edits on alternate pages, When the patch is stored and read, Then it equals the patch shown.
- **Dependencies**: RQ-MLT-010, RQ-MLT-022, RQ-CTL-020, RQ-NFR-001

### RQ-MLT-019: Visual values by tokens
- **Category**: Non-Functional
- **NFR Type**: Maintainability
- **EARS Type**: Ubiquitous
- **Statement**: The MULTI tab and the mode tabs SHALL take every colour, size, spacing and font from the tokens of the design system.
- **Metric**: 0 raw visual literal in their code.
- **Measurement Method**: search of RQ-DSN-071.
- **Priority**: Must
- **Acceptance Criteria**: Given the code of the tabs, When the search runs, Then it finds no raw visual literal.
- **Dependencies**: RQ-DSN-001, RQ-DSN-002, RQ-DSN-071, RQ-DSN-080
