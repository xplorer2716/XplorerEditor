# FTR-TST-001: Testing & Verification

### RQ-TST-001: Unit tests for every non-UI layer

Every non-UI layer (MID, FMW, MOD, CTL, SET) shall ship with unit tests written before or with the code (TDD red/green/refactor cycle), named/structured in Given/When/Then style, runnable headless via CTest.

### RQ-TST-002: Serialization round-trip tests

Model serialization shall be verified by round-trip tests (RQ-MOD-022/040/042) using reference `.syx` fixtures checked into the repository, including at least one real single patch and one all-data dump.

### RQ-TST-003: Bit-exact SysEx tests

Bit-exactness of generated SysEx (parameter edit, page select, mod edit, display control) shall be verified against expected byte vectors captured from the reference implementation.

### RQ-TST-004: Controller tests against the mock backend

Controller behavior (worker pacing, queue semantics, automation scaling, bidirectional handlers, dump state machine) shall be tested functionally against the mock MIDI backend (RQ-MID-041), without hardware.

### RQ-TST-005: Optional JUCE loopback test

When a JUCE-backend integration test is run on a machine with a virtual MIDI loopback, the suite shall verify end-to-end send/receive through real JUCE devices; this suite shall be optional (skipped when no loopback exists).

### RQ-TST-006: Manual hardware validation checklist

A manual hardware validation checklist shall be maintained for behaviors only verifiable on a real Xpander/Matrix-12 (dump timing, VFD rendering, panel edit follows), one item per RQ it validates.

### RQ-TST-007: Requirement IDs in the tests

Tests shall reference the requirement IDs they verify (in test names or tags), and the traceability matrix in the plan shall map RQ → tests.

### RQ-TST-008: No test weakened to pass

Existing failing behavior shall never be made to pass by weakening a test; fixture or expected-value changes require an ADR note.

### RQ-TST-009: Validation of the VST3 work on a real Xpander

- **Category**: Functional
- **EARS Type**: Event-driven
- **Statement**: WHEN a change of the VST3 work touches what is sent to or received from the synthesizer, its behaviour SHALL be validated on a real Xpander by the cases below, with the code of the product and the real MIDI ports.
- **Setup**: Xpander on the ESI M8U, output `MIDIOUT3`, input `MIDIIN4`, channel 1; transmit delay 20 ms, then 30 ms if a value is lost.
- **Out of scope**: the behaviour of the synthesizer itself, thus the open point of TASK-VST-011; the look of the windows; a real host.

**Protection of the synthesizer**

1. The whole memory is saved to a file before any test. Without a complete file, no test runs.
2. Only the cases marked "writes" change a stored program: V9 uses program 99 only, V10 rewrites the whole memory with the file just saved.
3. At the end, the memory is saved again and compared byte by byte with the first file. Any difference is reported and repaired from this file, after the agreement of the owner.

**Cases**

| Case | Changed by | Action | Expected | Writes |
|---|---|---|---|---|
| V1 | TASK-VST-004, 007 | Start a plugin session, wait 2 s | nothing sent | no |
| V2 | TASK-VST-004 | Start an application session | all notes off, program change, page, request, as before; patch received, then shown by the model | no |
| V3 | TASK-VST-005, 008 | Host moves the cutoff from 20 to 60 in 1 s | same increments as a knob to one step, 20 ms at least between messages, last value 60 | no |
| V4 | TASK-VST-008 | Host moves ENV 3 attack, then LFO 2 speed, window on ENV 1 | page selected before each parameter; the other envelopes unchanged | no |
| V5 | TASK-VST-005 | Matrix edits at random during the automation of 3 parameters and 2 amounts | order kept; matrix of V9 equal to the image of the editor | no |
| V6 | TASK-VST-006 | In a plugin session: program up, down, go to | call back within 50 ms; right patch received each time | no |
| V7 | TASK-VST-009 | Host plays a chord and the pedal, then the output is closed with the notes held | owner hears the chord, then silence | no |
| V8 | TASK-VST-010 | Save a project, change the sound, open the project again | patch and settings back in the editor, nothing sent | no |
| V9 | TASK-VST-005, 008 | From program 99, automate and edit as in V5, let the synthesizer store what it plays (no dump of the editor), read it back | parameters and matrix equal to those of the editor; program 99 then put back | **program 99** |
| V10 | TASK-VST-014 | Send the saved bank, follow the progress | n/total up to the end, one message at a time; memory equal to the first file | **whole memory** |
| V11 | TASK-VST-014 | Receive all the memory again | n/total up to the end; file equal to the first one | no |
| V12 | TASK-VST-011 | Open a project on program 41, the same as on the synthesizer, then another sound | program 41 read, no patch sent; no question, then one; the editor keeps the project | no |
| V13 | TASK-VST-009 | Host plays 100 notes while nothing moves, then while knobs move in the window | the notes wait no longer when knobs move | no |

- **How a value is checked**: the Xpander cannot return its live matrix, and it is not known whether a patch request returns the edits not stored. V9 therefore stores, then reads.
- **Report**: the messages of each case, with their times, and the result, in a dated report.
- **Rationale**: the automatic tests use a simulated synthesizer, made from what the code expects of it.
- **Priority**: Must
- **Acceptance Criteria**: Given the saved memory, When the cases are run, Then each result equals the expected one And the memory at the end equals the saved one.
- **Dependencies**: RQ-VST-012, RQ-VST-016, RQ-VST-017, RQ-VST-024, RQ-VST-025, RQ-VST-028, RQ-GUI-084

### RQ-TST-010: Capture of synthesizer messages
- **Category**: Functional
- **EARS Type**: Event-driven
- **Statement**: WHEN the synthesizer sends MIDI messages during a capture, the capture tool SHALL record each one with its time, without sending anything, and give a report sorted by page.
- **Rationale**: The messages of the multi mode are to be known before any requirement on its edition. Only an Xpander is available: a capture proves nothing for the Matrix-12.
- **Priority**: Must
- **Acceptance Criteria**: Given a page selected on the front panel, When a control is turned, Then the report shows, under this page, the control, its movement and its value.
- **Dependencies**: RQ-IDX-015

### RQ-TST-011: Check of multi mode messages accepted by the Xpander
- **Category**: Functional
- **EARS Type**: Event-driven
- **Statement**: WHEN the owner starts the check, the check program SHALL send the messages of the multi mode to a real Xpander and report, for each one, what the memory then holds.
- **Protection of the synthesizer**: the whole memory is saved first, and nothing is written without a complete file; only multi patch 99 is written; no voice is selected at a store, MULTI is never sent twice, since it would compare the patch and refuse the store (FACT-OWM-087, FACT-OWM-216), and single patch 99 is read after each store: if it changed, the program stops; multi patch 99, and single patch 99 if it changed, are put back at the end, error or not; the whole memory is then read again and compared.
- **Rationale**: what the Xpander sends is measured (FACT-MSR-040 to FACT-MSR-053); what it accepts is only documented (FACT-MID-068 to FACT-MID-079). A store with a voice selected replaces a single patch (FACT-MSR-045).
- **Priority**: Must
- **Acceptance Criteria**: Given a complete save, When the check ends, Then each message has a result, And the memory equals the saved one. Given an incomplete save, When the check starts, Then nothing is written.
- **Dependencies**: RQ-TST-010

### RQ-TST-012: Check of multi editor assumptions
- **Category**: Functional
- **EARS Type**: Event-driven
- **Statement**: WHEN the owner starts the check, the check program SHALL try on a real Xpander what the decisions of the multi editor suppose, and report for each point what the memory then holds.
- **Points**: entry in multi mode from each mode, edits kept between the modes, same number selected again, dump then selection, single patch of each voice at 100 and 50 ms, 100 edits that change page each time at 100, 50 and 30 ms, zone limits 0 and 127, single patch left in comparison.
- **Protection of the synthesizer**: that of RQ-TST-011. One edit is made on single patch 99, never stored. The whole memory is also compared after each group of points; a patch that changed is read again, named with its group, and put back at once.
- **Without Python**: the program can be made into a single file for Windows, which asks for the ports and the channel (owner, 2027-01-01: a run outside the virtual machine).
- **Rationale**: these points carry ADR-MLT-001 and were seen on the panel only, or not at all.
- **Priority**: Must
- **Acceptance Criteria**: Given a complete save, When the check ends, Then each point has a result, And the memory equals the saved one. Given an incomplete save, When the check starts, Then nothing is written.
- **Dependencies**: RQ-TST-011, RQ-MLT-003, RQ-MLT-012, RQ-MLT-018
