# PLAN-MLT-003: Multi patch editor

## Overview
Specification, then realisation, of the multi patch editor for the Xpander. Two sessions: TASK-MLT-016 to TASK-MLT-020 (engine), then TASK-MLT-021 to TASK-MLT-026 (screen).

## References
- **Requirements**: RQ-MLT-001 to RQ-MLT-022 (FTR-MLT-001)
- **ADRs**: ADR-MLT-001, ADR-MLT-002

---

## Tasks

### TASK-MLT-012: Specify the multi patch editor
- **Tier**: M
- **Status**: Done
- **Description**: Writes the requirements of the editor and ties RQ-CTL-026 to them.
- **Requirement refs**: RQ-MLT-001 to RQ-MLT-020, RQ-CTL-026
- **ADR refs**: None
- **Acceptance Criteria**: Given the 58 values of the dump (FACT-MSR-040), When the requirements are read, Then each value has its setting and its range, and the owner accepted them.
- **Dependencies**: TASK-MLT-011
- **Assignee**: AI
- **Verification**: Index rebuilt, no duplicate, every cited RQ exists. The 58 values are covered by RQ-MLT-004, 006, 008 and 009. Accepted by the owner in the chat, 2027-01-01, with the default number (RQ-MLT-020) and the renaming as for a single patch (RQ-MLT-009).
- **Assumptions**: SINGLE tab at startup.

### TASK-MLT-013: Record the behaviour of unsaved edits
- **Tier**: M
- **Status**: Done
- **Description**: Adds the two trials of the owner to the measures and adjusts the requirements that depend on them.
- **Requirement refs**: RQ-MLT-003, RQ-MLT-009, RQ-MLT-013, RQ-IDX-015, RQ-IDX-016
- **ADR refs**: None
- **Acceptance Criteria**: Given the trials of the owner, When the facts are searched, Then both are found, and no requirement still waits for them.
- **Dependencies**: TASK-MLT-012
- **Assignee**: AI
- **Verification**: Index built with exit code 0: 2 new facts, 1 changed (size of the file), 0 retired. Built in a temporary clone, since 9 pictures and documents not declared in `0.facts/` make the generator refuse.
- **Assumptions**: None

### TASK-MLT-014: Draw the multi tab mockup
- **Tier**: M
- **Status**: Done
- **Description**: Draws the MULTI tab from the design tokens, for 6 voices and 3 zones and for 12 voices and 6 zones, and reports the choices of the owner in the requirements.
- **Requirement refs**: RQ-MLT-001, RQ-MLT-004 to RQ-MLT-008, RQ-MLT-016, RQ-MLT-019, RQ-MLT-021, RQ-DSN-063
- **ADR refs**: ADR-JUC-015
- **Acceptance Criteria**: Given each of the two sizes, When the mockup is drawn, Then no control overlaps another or is cut, and the owner accepted the look.
- **Dependencies**: TASK-MLT-012
- **Assignee**: AI
- **Verification**: 6 tests pass, none skipped; both files rendered in Edge and looked at. Names measured in Roboto Condensed: 67 px for 57 free with 12 voices, hence their own line. Accepted by the owner, whose remarks on LAG, colours and tooltips are applied.
- **Assumptions**: VOICES takes the colour of VCF/VCA, ZONES that of the modulation matrix. Middle C is C3. Display and combo font are approximate in the mockup.

### TASK-MLT-015: Decide the multi editor architecture
- **Tier**: M
- **Status**: Done
- **Description**: Writes the decisions on the engine and the screen, and the tasks that follow.
- **Requirement refs**: RQ-MLT-001 to RQ-MLT-021
- **ADR refs**: ADR-MLT-001, ADR-MLT-002
- **Acceptance Criteria**: Given the 21 requirements, When the decisions and tasks are read, Then each requirement has a task, and the owner accepted them.
- **Dependencies**: TASK-MLT-012, TASK-MLT-014
- **Assignee**: AI
- **Verification**: Index rebuilt without duplicate; each of the 21 requirements is in at least one task, checked by a script; every identifier cited exists. Accepted by the owner in the chat, 2027-01-01.
- **Assumptions**: None

### TASK-MLT-016: Try the mode messages on the Xpander
- **Tier**: M
- **Status**: Done
- **Description**: Extends the check program with what the decisions suppose: SINGLE then MULTI from each mode, selection of the same number by MIDI, sequences and edits at 50 ms, zone limit 0.
- **Requirement refs**: RQ-TST-012, RQ-MLT-003, RQ-MLT-009, RQ-MLT-018
- **ADR refs**: ADR-MLT-001 (DEC-MLT-006, DEC-MLT-007, DEC-MLT-008)
- **Acceptance Criteria**: Given the Xpander of the owner, When the check runs, Then each point is measured and recorded as a fact, and multi patch 99 is put back.
- **Dependencies**: TASK-MLT-015
- **Assignee**: AI, run with the owner
- **Verification**: Programs tested on a simulated Xpander, 15 tests, none skipped. Three runs on the real one, two computers (FACT-MSR-078 to FACT-MSR-088): every supposition of ADR-MLT-001 holds, except the delay after a change of mode, 250 ms and not 100. Sequences need 100 ms, edits 50 ms. Single patch 97, changed by the edits at 30 ms, was put back.
- **Assumptions**: None

### TASK-MLT-017: Add the multi patch model
- **Tier**: M
- **Status**: Done
- **Description**: Adds `XpanderMultiPatch`, its table of settings, its reading and writing.
- **Requirement refs**: RQ-MLT-014, RQ-MLT-004, RQ-MLT-006, RQ-MLT-008, RQ-MLT-009
- **ADR refs**: ADR-MLT-001 (DEC-MLT-001, DEC-MLT-002, DEC-MLT-003)
- **Acceptance Criteria**: those of RQ-MLT-014, with the two witness patches and the 100 patches of FACT-BKP-001
- **Dependencies**: TASK-MLT-015
- **Assignee**: AI
- **Verification**: 12 new scenarios, written with or before the code: the 102 real dumps come back byte for byte, the values of the two witness patches are those noted, values out of range are told and kept, 6 kinds of wrong dumps are refused. Headless suite on Windows, Debug: 171 tests pass, none skipped; no warning.
- **Assumptions**: A new patch plays every voice on zone 1. A character that the Xpander does not have becomes a space. The single patch of a voice is a setting without page, whose sending comes with TASK-MLT-018.

### TASK-MLT-018: Send the multi edits
- **Tier**: L
- **Status**: Done
- **Description**: Adds `MultiPatchEditor`, the state of the panel and the sequences of the queue: mode, selection, edits, single patch of a voice, storage.
- **Requirement refs**: RQ-MLT-001, RQ-MLT-003, RQ-MLT-009, RQ-MLT-010, RQ-MLT-012, RQ-MLT-018, RQ-MLT-022
- **ADR refs**: ADR-MLT-001 (DEC-MLT-004 to DEC-MLT-008)
- **Acceptance Criteria**: those of these requirements, on the simulated Xpander; the messages of the single patch do not change
- **Dependencies**: TASK-MLT-016, TASK-MLT-017, TASK-MLT-021
- **Assignee**: AI
- **Verification**: 10 new scenarios on a simulated Xpander made from the measures: entry from each mode, every setting at its place, sequences not cut, storage and renaming without another patch written, delays kept, messages of the single mode unchanged. Debug on Windows: the 184 headless tests, the window and the plugin tests pass, none skipped. Run on the real Xpander with TASK-MLT-019.
- **Assumptions**: A selection sent after a change of mode keeps the delay of the mode, as it was measured.

### TASK-MLT-019: Follow the panel in multi mode
- **Tier**: L
- **Status**: Done
- **Description**: Sorts the received messages by mode, updates the multi patch and protects the single one.
- **Requirement refs**: RQ-MLT-002, RQ-MLT-011, RQ-MLT-017, RQ-CTL-026
- **ADR refs**: ADR-MLT-001 (DEC-MLT-007, DEC-MLT-009)
- **Acceptance Criteria**: those of these requirements, on the simulated Xpander and the recorded captures
- **Dependencies**: TASK-MLT-018
- **Assignee**: AI
- **Verification**: 7 new scenarios on the simulated Xpander; two races on the order of sending were found by them and closed, then 80 runs of 80 passed under load. Real Xpander, 2027-01-01, by `xpl_multi_hardware_check`: 18 checks of 18 right, what it plays being stored by itself then read; no other patch of the memory changed. Debug on Windows: the 191 headless tests, the window and the plugin tests pass, none skipped. The gestures on the real panel are left for TASK-MLT-026, with the window.
- **Assumptions**: The + and - keys wrap between 99 and 0. A patch not answered within 5 seconds will not come.

### TASK-MLT-020: Read the single patch names
- **Tier**: M
- **Status**: Done
- **Description**: Fills the table of names while nothing else is sent.
- **Requirement refs**: RQ-MLT-005
- **ADR refs**: ADR-MLT-001 (DEC-MLT-010)
- **Acceptance Criteria**: those of RQ-MLT-005 on the names and the order of sending
- **Dependencies**: TASK-MLT-019
- **Assignee**: AI
- **Verification**: 5 new scenarios: shown patches first, one request at a time, edits before names, late answers kept away from the edited patch, names changed by a storage. Real Xpander, 2027-01-01: the 100 names equal those of the memory, read in 13 s; the 18 checks of the engine are right while they are read. Debug on Windows: the 196 headless tests, the window and the plugin tests pass, none skipped.
- **Assumptions**: A synthesizer silent three times is not asked any more until its next message about a multi patch.

### TASK-MLT-021: Add the multi mode settings
- **Tier**: M
- **Status**: Done
- **Description**: Adds the default multi patch number and the three delays to the MIDI page and to the settings file.
- **Requirement refs**: RQ-MLT-020, RQ-MLT-022
- **ADR refs**: ADR-MLT-002
- **Acceptance Criteria**: those of RQ-MLT-020 and RQ-MLT-022 on the settings
- **Dependencies**: TASK-MLT-016
- **Assignee**: AI
- **Verification**: 2 new scenarios: values kept in the file, defaults for an older file, fields of the window read, typed, bounded and absent from the plugin. Debug on Windows: settings 9, window 60 and plugin 43 scenarios pass, none skipped.
- **Assumptions**: 20 ms as the smallest delay, that of the single mode for the Xpander. Done before TASK-MLT-018, which reads these values.

### TASK-MLT-022: Add the mode tabs
- **Tier**: L
- **Status**: Done
- **Description**: Adds the strip, its tokens and the new window height; disables MULTI for a Matrix-12. Changes RQ-SCL-001 and RQ-SCL-002.
- **Requirement refs**: RQ-MLT-001, RQ-MLT-002, RQ-MLT-015, RQ-MLT-019, RQ-SCL-001, RQ-SCL-002
- **ADR refs**: ADR-MLT-002 (DEC-MLT-011, DEC-MLT-012)
- **Acceptance Criteria**: those of RQ-MLT-001, RQ-MLT-002 and RQ-MLT-015; the window of the plugin does not change
- **Dependencies**: TASK-MLT-019
- **Assignee**: AI
- **Verification**: 4 new scenarios on a simulated Xpander, for the criteria of RQ-MLT-001, RQ-MLT-002 and RQ-MLT-015 and the place of the strip at each scale; the sizes of RQ-SCL-001 and RQ-SCL-002 are checked. Debug on Windows: the 303 scenarios of all the programs pass, those of the plugin window unchanged, none skipped. The look is to be checked by the owner.
- **Assumptions**: The tabs refuse a change of mode while a bank is received: the answer about a multi patch would be taken for one of the bank. After a passage by the type Matrix-12, the mode of the Xpander is taken as unknown.

### TASK-MLT-023: Build the mixer screen
- **Tier**: L
- **Status**: Done
- **Description**: Adds the multi panel, its layout, the columns of the voices, the fader and the vibrato.
- **Requirement refs**: RQ-MLT-004, RQ-MLT-005, RQ-MLT-008, RQ-MLT-016, RQ-MLT-019
- **ADR refs**: ADR-MLT-002 (DEC-MLT-013, DEC-MLT-014, DEC-MLT-015)
- **Acceptance Criteria**: those of these requirements; the owner compares the screen with the mockup
- **Dependencies**: TASK-MLT-020, TASK-MLT-022
- **Assignee**: AI
- **Verification**: 9 new scenarios: the layout for 6 and 12 voices without overlap, the 30 values of the voices and the 8 of the vibrato of the witness patch, edits sent and followed, names, unknown values. The picture of the real window agrees with the mockup. Debug on Windows: the 312 scenarios of all the programs pass, none skipped; one of the plugin (gesture without echo, unchanged code) failed once with all the programs running together, then passed 12 times of 12 alone and in its whole program. The look is to be checked by the owner.
- **Assumptions**: The layout of the zones comes with that of the voices, since they share its rules. A value that no control gives is shown by a question mark. The marks of the fader take the colour of its track: that of the mockup cannot be seen on the panel.

### TASK-MLT-024: Build the zone screen
- **Tier**: M
- **Status**: Done
- **Description**: Adds the blocks of the zones, and their bars above the keyboard.
- **Requirement refs**: RQ-MLT-006, RQ-MLT-007, RQ-MLT-016, RQ-MLT-019
- **ADR refs**: ADR-MLT-002 (DEC-MLT-014, DEC-MLT-015)
- **Acceptance Criteria**: those of RQ-MLT-006 and RQ-MLT-007
- **Dependencies**: TASK-MLT-023
- **Assignee**: AI
- **Verification**: 2 new scenarios: the 12 values of the zones of the witness patch with the names of the notes, both ends dragged, a limit pushed by the other one, an empty range; no overlap for 3 and 6 zones. The search of RQ-DSN-071 finds nothing in the code of the tab. The picture of the real window agrees with the mockup. Debug on Windows: the 314 scenarios of all the programs pass, none skipped. The look is to be checked by the owner.
- **Assumptions**: An end is taken within 8 px, the grip drawn being narrow. The name of a range too short for it is written beside it.

### TASK-MLT-025: Adapt the commands to the mode
- **Tier**: L
- **Status**: Done
- **Description**: Gives previous, next, go to, store and rename their multi version, disables the others, asks before losing edits. Also keeps the multi mode when the settings close and when a bank was restored: both send a program change meant for the single patch today (`~SettingsContent`, `restoreAllDataDumpToSynth`).
- **Requirement refs**: RQ-MLT-003, RQ-MLT-009, RQ-MLT-012, RQ-MLT-013, RQ-MLT-021
- **ADR refs**: ADR-MLT-002 (DEC-MLT-016)
- **Acceptance Criteria**: those of RQ-MLT-013 and RQ-MLT-021
- **Dependencies**: TASK-MLT-021, TASK-MLT-023
- **Assignee**: AI
- **Verification**: 8 new scenarios: the table, the menus, the buttons and the keys; 99 then 0; nothing sent before the answer to the question, for a patch and for the end of the application; storage and renaming from the window without another patch written; no answer told after 5 s; the multi mode kept by a restoration. Debug on Windows: the 322 scenarios of all the programs pass, none skipped. One of the engine (edit just before a change of mode, unchanged) failed once under load, its last setting not sent yet when it was looked for; not seen again in 217 runs, its cause is not proven. Not covered by a test: a file dropped on the MULTI tab, and the closing of the settings window, whose call is the one tested by the restoration.
- **Assumptions**: Synchronize, and both commands that write single patch files, are disabled too. A patch with edits not stored is not read again after a restoration or the settings. A dialog does nothing if the mode changed while it was open. No patch is selected or stored while a bank is received.

### TASK-MLT-026: Validate the multi editor
- **Tier**: M
- **Status**: Not Started
- **Description**: Runs the whole editor on the real Xpander with the owner, the gestures of the panel first, and the edits of a single patch across a visit to the multi mode, then adds the MULTI tab to the user manual.
- **Requirement refs**: RQ-MLT-001 to RQ-MLT-021
- **ADR refs**: ADR-MLT-001, ADR-MLT-002
- **Acceptance Criteria**: Given the Xpander of the owner, When each requirement is tried, Then its result is recorded, including the 100 edits of RQ-MLT-018.
- **Dependencies**: TASK-MLT-024, TASK-MLT-025
- **Assignee**: AI, run with the owner
- **Verification**: -
- **Assumptions**: -
