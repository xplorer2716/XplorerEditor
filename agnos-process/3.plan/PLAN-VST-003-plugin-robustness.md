# PLAN-VST-003: Plugin robustness

## Overview
Implements FTR-VST-002. Each task starts with a test that fails. The whole suite, the Steinberg validator and an unchanged `juce/framework` close each one.

## References
- **Requirements**: RQ-VST-029 to RQ-VST-038, RQ-VST-011
- **ADRs**: ADR-VST-002, ADR-VST-001

---

## Tasks

### TASK-VST-017: Restore a state with the sending stopped
- **Tier**: L
- **Status**: Done
- **Description**: Stop the controller around the change of ports of a restoration; close the settings window first.
- **Requirement refs**: RQ-VST-029
- **ADR refs**: ADR-VST-002 (DEC-VST-016)
- **Acceptance Criteria** (Gherkin): those of RQ-VST-029.
- **Dependencies**: None
- **Assignee**: AI
- **Verification**: Before: the output closed during a 200 ms message, and the settings window stayed open. Red before, green after. Whole plan: 255/255 in Debug and Release, 0 skipped, Steinberg validator included; `juce/framework` unchanged.
- **Assumptions**: The held notes end just after the sending has stopped, still before the port closes. An action waiting for the end of a command now waits again if the one before starts another command.

### TASK-VST-018: Keep the accepted state until applied
- **Tier**: L
- **Status**: Done
- **Description**: Give the waiting state back to a host that saves, then tell the host the new values.
- **Requirement refs**: RQ-VST-030
- **ADR refs**: ADR-VST-002 (DEC-VST-017)
- **Acceptance Criteria** (Gherkin): those of RQ-VST-030.
- **Dependencies**: TASK-VST-017
- **Assignee**: AI
- **Verification**: Before: the saved state was the former one and the host was not told. Red before, green after. Whole plan: 255/255 in Debug and Release, 0 skipped, Steinberg validator included; `juce/framework` unchanged.
- **Assumptions**: A state applied later is told to the host as a movement of the user, thus with gestures.

### TASK-VST-019: End the notes on bypass
- **Tier**: M
- **Status**: Done
- **Description**: Write the bypassed block of the processor.
- **Requirement refs**: RQ-VST-031
- **ADR refs**: ADR-VST-002 (DEC-VST-018)
- **Acceptance Criteria** (Gherkin): those of RQ-VST-031.
- **Dependencies**: None
- **Assignee**: AI
- **Verification**: Before: 2 messages sent, no end of note. Red before, green after. Whole plan: 255/255 in Debug and Release, 0 skipped, Steinberg validator included; `juce/framework` unchanged.
- **Assumptions**: None

### TASK-VST-020: Contain the errors of files and answers
- **Tier**: M
- **Status**: Done
- **Description**: Report a patch not written and a truncated answer instead of letting the exception through, in the plugin only.
- **Requirement refs**: RQ-VST-032
- **ADR refs**: None
- **Acceptance Criteria** (Gherkin): those of RQ-VST-032.
- **Dependencies**: None
- **Assignee**: AI
- **Verification**: Before: three exceptions (file, comparison, synchronization). Red before, green after. Whole plan: 255/255 in Debug and Release, 0 skipped, Steinberg validator included; `juce/framework` unchanged.
- **Assumptions**: A truncated answer to a synchronization is covered too, since it would end the host. In the application the exception goes through as before, which a test checks.

### TASK-VST-021: Ignore late answers
- **Tier**: M
- **Status**: Done
- **Description**: Keep a late answer to a comparison out of the editor until the next request.
- **Requirement refs**: RQ-VST-035
- **ADR refs**: None
- **Acceptance Criteria** (Gherkin): those of RQ-VST-035.
- **Dependencies**: TASK-VST-020
- **Assignee**: AI
- **Verification**: Before: the cutoff of the synthesizer replaced that of the project. Red before, green after. Whole plan: 255/255 in Debug and Release, 0 skipped, Steinberg validator included; `juce/framework` unchanged.
- **Assumptions**: A late answer is ignored until the next request of the editor.

### TASK-VST-022: Separate host values from echoes
- **Tier**: M
- **Status**: Done
- **Description**: Forget the values given once the host gives one of its own, and after 1 s.
- **Requirement refs**: RQ-VST-034
- **ADR refs**: None
- **Acceptance Criteria** (Gherkin): those of RQ-VST-034.
- **Dependencies**: None
- **Assignee**: AI
- **Verification**: Before: the value 40 was never applied. Red before, green after. Whole plan: 255/255 in Debug and Release, 0 skipped, Steinberg validator included; `juce/framework` unchanged.
- **Assumptions**: None

### TASK-VST-023: Protect the Linux output
- **Tier**: M
- **Status**: Done
- **Description**: Lock the output port around each message, on Linux only.
- **Requirement refs**: RQ-VST-033
- **ADR refs**: ADR-VST-002 (DEC-VST-019)
- **Acceptance Criteria** (Gherkin): those of RQ-VST-033.
- **Dependencies**: None
- **Assignee**: AI
- **Verification**: Test of the lock on all systems: 2000 messages, none during another. **Not run on Linux yet**: the branch must be pushed. Red before, green after. Whole plan: 255/255 in Debug and Release, 0 skipped, Steinberg validator included; `juce/framework` unchanged.
- **Assumptions**: The lock is in a class of its own, used on Linux only.

### TASK-VST-024: Advise on refused ports
- **Tier**: M
- **Status**: Done
- **Description**: Report a refused input, and add the advice to both texts.
- **Requirement refs**: RQ-VST-036
- **ADR refs**: None
- **Acceptance Criteria** (Gherkin): those of RQ-VST-036.
- **Dependencies**: None
- **Assignee**: AI
- **Verification**: Before: no text for the input, no advice for the output. Red before, green after. Whole plan: 255/255 in Debug and Release, 0 skipped, Steinberg validator included; `juce/framework` unchanged.
- **Assumptions**: The README tells the prerequisite; the user manual gets a separate pass (owner).

### TASK-VST-025: Correct the project question on macOS
- **Tier**: M
- **Status**: Done
- **Description**: Find why the question of RQ-VST-011 is not seen by its test on macOS, then correct the cause.
- **Requirement refs**: RQ-VST-011
- **ADR refs**: None
- **Acceptance Criteria** (Gherkin): those of RQ-VST-011; the whole suite passes on the macOS CI.
- **Dependencies**: None
- **Assignee**: AI
- **Verification**: Defect of the test, not of the plugin: a test program has no `NSApp`, so that the loop of JUCE returned at once. macOS CI on `2250a58`: the scenario passes in Debug and Release, 1 test skipped (no virtual MIDI cable).
- **Assumptions**: The checks of the test are unchanged; only the way it waits is.

### TASK-VST-026: Restart the sending after an unreadable file
- **Tier**: M
- **Status**: Done
- **Description**: Release the sending and the edits when the reading of a patch file fails.
- **Requirement refs**: RQ-VST-037
- **ADR refs**: None
- **Acceptance Criteria** (Gherkin): those of RQ-VST-037.
- **Dependencies**: None
- **Assignee**: AI
- **Verification**: Before: controller stopped, the next edit refused, nothing sent. Red before, green after. Whole suite 258/258 in Debug and Release on Windows, 0 skipped, Steinberg validator included; `juce/framework` unchanged.
- **Assumptions**: The edits waiting when the file fails are still sent. The error text is the existing one.

### TASK-VST-027: Merge the changed preferences
- **Tier**: L
- **Status**: Done
- **Description**: Write only the values changed by the product that saves.
- **Requirement refs**: RQ-VST-038
- **ADR refs**: ADR-VST-002 (DEC-VST-020)
- **Acceptance Criteria** (Gherkin): those of RQ-VST-038.
- **Dependencies**: None
- **Assignee**: AI
- **Verification**: Before: the second save put the former values back. Red before, green after. Whole suite 258/258 in Debug and Release on Windows, 0 skipped, Steinberg validator included; `juce/framework` unchanged.
- **Assumptions**: The merge covers the MIDI section too, for two applications. A product already open keeps its own view until its next start.
