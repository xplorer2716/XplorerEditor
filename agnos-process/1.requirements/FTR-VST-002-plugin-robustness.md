# FTR-VST-002: Plugin robustness in a host

## Overview
Corrections of the plugin asked after the review of 2026-12-31 (`KB-VST-code-review.md`). The application keeps its behaviour, except RQ-VST-033
on Linux, RQ-VST-037 and RQ-VST-038. The transmit queue does not change.

## Stakeholders
- **Owner**: owner of the project
- **Consumers**: users of the plugin

**Prerequisite** (owner, 2026-12-31): the MIDI ports of the synthesizer are reserved for Xplorer, thus disabled in the host.

---

## Functional Requirements

### RQ-VST-029: Change of ports without sending
- **Category**: Functional
- **EARS Type**: Event-driven
- **Statement**: WHEN the host gives a state, the plugin SHALL end the held notes, stop its sending and its reception, then only close and open its ports.
- **Settings window**: if it is open at that moment, it closes without applying anything, so that it cannot put the former ports back.
- **Rationale**: A port closed while a message uses it can stop the host.
- **Priority**: Must
- **Acceptance Criteria**:
  - Given a SysEx being sent, When the host gives a state, Then the port closes after the end of that SysEx.
  - Given the settings window open, When the host gives a state, Then the window closes and the ports are those of the state.
- **Dependencies**: RQ-VST-010, RQ-VST-011, RQ-VST-017

### RQ-VST-030: Saving during a delayed restoration
- **Category**: Functional
- **EARS Type**: State-driven
- **Statement**: WHILE a valid state given by the host is not applied yet, the plugin SHALL give that state back when the host saves, and, once it is applied, give the host the new parameter values.
- **Rationale**: The project would else keep the former sound.
- **Priority**: Must
- **Acceptance Criteria**:
  - Given a plugin busy with a command, When the host gives a state then saves at once, Then the saved state is the one given.
  - Given the same state applied later, When the host reads the parameters, Then they are those of that state, and the host was told.
- **Dependencies**: RQ-VST-009, RQ-VST-025

### RQ-VST-031: End of notes on bypass
- **Category**: Functional
- **EARS Type**: Event-driven
- **Statement**: WHEN the host bypasses the plugin, the plugin SHALL end the notes and the pedal it holds, and ignore the playing of the host until the end of the bypass.
- **Rationale**: Avoids hanging notes. The knobs and the automation still act.
- **Priority**: Must
- **Acceptance Criteria**: Given a held note, When the plugin is bypassed, Then the end of the note is sent once, and a note played meanwhile is not sent.
- **Dependencies**: RQ-VST-016, RQ-VST-017, RQ-VST-023

### RQ-VST-032: Containment of errors in the plugin
- **Category**: Functional
- **EARS Type**: Unwanted-behavior
- **Statement**: IF a patch cannot be written to a file, or the answer of the synthesizer is truncated, THEN the plugin SHALL tell the user and go on working.
- **Texts**: `The patch was not saved: <reason>.` for the file; for the answer, the same text as without an answer (RQ-VST-011).
- **Rationale**: An error left alone can stop the host. The application keeps its own report (RQ-GUI-035).
- **Priority**: Must
- **Acceptance Criteria**:
  - Given a folder that cannot be written, When the user saves the patch, Then the text appears and nothing else changes.
  - Given a truncated answer, When a project is opened, Then the sound of the project stays and the user is told.
- **Dependencies**: RQ-VST-011, RQ-GUI-035

### RQ-VST-033: Whole messages on a shared output
- **Category**: Functional
- **EARS Type**: State-driven
- **Statement**: WHILE two threads send on the same output, Xplorer SHALL send each message whole on Linux.
- **Scope**: Linux only, in both products, since they share this code. Windows and macOS do not change.
- **Rationale**: The Linux output of JUCE has no protection of its own.
- **Priority**: Must
- **Acceptance Criteria**: Given notes and SysEx sent at the same time on Linux, When 1000 of each are received, Then none is truncated or mixed.
- **Dependencies**: RQ-MID-010

### RQ-VST-034: Host value after a user movement
- **Category**: Functional
- **EARS Type**: Event-driven
- **Statement**: WHEN the host gives a value of its own after a movement of the user, the plugin SHALL apply it and all the following ones, and SHALL keep no value given to the host for more than 1 s.
- **Rationale**: A value taken for an echo was lost, and the values kept grew without end if the host sent none back.
- **Priority**: Should
- **Known limit**: the first value of the host is still ignored if it equals one the user gave less than 1 s before: nothing tells it from an echo.
- **Acceptance Criteria**:
  - Given a knob turned to 40, When the host gives 60 then 40 within 1 s, Then the synthesizer receives 60 then 40.
  - Given a host that sends nothing back, When a knob moves for 10 s, Then only the values of the last second are kept.
- **Dependencies**: RQ-VST-004, RQ-VST-007, RQ-VST-024

### RQ-VST-035: Late answer of the synthesizer
- **Category**: Functional
- **EARS Type**: Unwanted-behavior
- **Statement**: IF the answer to the comparison of RQ-VST-011 arrives after its 2 s, THEN the plugin SHALL ignore it.
- **Rationale**: It would replace the sound of the project without a question.
- **Priority**: Must
- **Acceptance Criteria**: Given no answer within 2 s, When it arrives later, Then the editor does not change And a synchronization asked by the user afterwards is loaded as usual.
- **Dependencies**: RQ-VST-011

### RQ-VST-036: Notice of a refused port
- **Category**: Functional
- **EARS Type**: Unwanted-behavior
- **Statement**: IF the saved input or output cannot be opened, THEN the plugin SHALL name it and advise to disable it in the host.
- **Texts**:
  - output: `MIDI output "<name>" is not available. Nothing is sent to the synthesizer. If the DAW uses this port, disable it in its MIDI settings.`
  - input: `MIDI input "<name>" is not available. Xplorer cannot read the synthesizer. If the DAW uses this port, disable it in its MIDI settings.`
  - both: the two texts, one after the other
- **Unchanged**: the text for an output used by another Xplorer plugin (RQ-VST-015).
- **Rationale**: A refused input is not told today.
- **Priority**: Should
- **Acceptance Criteria**: Given an input that cannot be opened, When a project is opened, Then its text appears and the sound of the project is kept.
- **Dependencies**: RQ-VST-013, RQ-VST-015

### RQ-VST-037: Sending after an unreadable patch file
- **Category**: Functional
- **EARS Type**: Unwanted-behavior
- **Statement**: IF a patch file cannot be read, THEN Xplorer SHALL keep the edited patch, tell the user and go on sending the edits.
- **Scope**: both products, since they share this code.
- **Rationale**: The editor sent nothing any more until the next whole patch, without a sign of it.
- **Priority**: Must
- **Acceptance Criteria**: Given a truncated patch file, When the user opens it, Then the sound does not change And the next edit reaches the synthesizer.
- **Dependencies**: RQ-CTL-001

### RQ-VST-038: Preferences changed by several instances
- **Category**: Functional
- **EARS Type**: Event-driven
- **Statement**: WHEN a product saves its settings, Xplorer SHALL write to the settings file only the values this product has changed.
- **Scope**: both products.
- **Rationale**: Each one wrote all its values, thus put back the former ones over the changes of the others.
- **Known limit**: a product already open shows the changes of the others at its next start only.
- **Priority**: Should
- **Acceptance Criteria**:
  - Given two plugins open, When one changes a colour and the other the randomizer, Then the file holds both changes.
  - Given the application and a plugin open, When the plugin changes a colour and the application its port, Then the file holds both changes.
- **Dependencies**: RQ-VST-021, RQ-SET-001
