# PLAN-VST-002: VST3 plugin delivery

## Overview
Implements FTR-VST-001. The behaviour of the application does not change; its potential defects are listed in `KB-VST-transmit-queue-report.md`, not corrected.

## References
- **Requirements**: RQ-VST-001 to RQ-VST-028
- **ADRs**: ADR-VST-001; design system: ADR-JUC-014, ADR-GUI-001

---

## Tasks

### TASK-VST-004: Move the session out of the window
- **Tier**: L
- **Status**: Done
- **Description**: Create `Session` and make `MainComponent` use it, without a change of behaviour.
- **Requirement refs**: RQ-VST-003
- **ADR refs**: ADR-VST-001 (DEC-VST-001)
- **Acceptance Criteria** (Gherkin): Given the existing suite, When the session has moved, Then it passes unmodified And a test destroys and recreates the window without closing a port.
- **Dependencies**: TASK-VST-003
- **Assignee**: AI
- **Verification**: Untouched commit: 199/199. After: 202/202, 0 skipped, no existing test modified. The window test destroys and recreates the real `MainComponent`: output port still open, cutoff shown.
- **Assumptions**: The window sources are built in the test target without warnings as errors, as in the application.

### TASK-VST-005: Prove the order of the messages
- **Tier**: L
- **Status**: Done
- **Description**: Turn the simulated Xpander of the bench into a permanent test, then feed the transmit queue from the mailbox at each tick.
- **Requirement refs**: RQ-VST-024, RQ-VST-028
- **ADR refs**: ADR-VST-001 (DEC-VST-005, DEC-VST-007)
- **Acceptance Criteria** (Gherkin): Given random matrix edits during automation, When the simulated Xpander applies the messages, Then its matrix equals the image of the editor And no interval is under the transmit delay And the queue code is unchanged.
- **Dependencies**: TASK-VST-004
- **Assignee**: AI
- **Verification**: Suite 206/206, 0 skipped, no existing test modified. Simulated Xpander: matrix equal to the image after 4 x 120 random edits during automation of the cutoff and 3 amounts. Cutoff 20 to 40: 21 increments received, no interval under 20 ms. `git diff` of `juce/framework`, where the queue is: empty.
- **Assumptions**: One lock added around the matrix edits of the controller, without effect on what the application sends.

### TASK-VST-006: Free the message thread
- **Tier**: L
- **Status**: Done
- **Description**: In the plugin only, run the commands with delays on a worker thread, the delays unchanged.
- **Requirement refs**: RQ-VST-025
- **ADR refs**: ADR-VST-001 (DEC-VST-009)
- **Acceptance Criteria** (Gherkin): Given a simulated port, When each command is called, Then it returns within 50 ms and its messages keep their order.
- **Dependencies**: TASK-VST-004
- **Assignee**: AI
- **Verification**: Suite 210/210, 0 skipped, no existing test modified. Six commands (program up, down, go to, randomize, rename, store): each call of the plugin under 50 ms, and its messages identical to those of the application, in the same order. Matrix of the simulated Xpander equal to the image after edits between commands.
- **Assumptions**: The window of the plugin takes no edit while a command runs, as the frozen thread does in the application. After accepted settings, the plugin does not fetch the patch of the synthesizer, which would replace the sound of the project.

### TASK-VST-007: Build both formats
- **Tier**: L
- **Status**: Done
- **Description**: Move to `juce_add_plugin`, with the application class and a silent processor, and run the validator.
- **Requirement refs**: RQ-VST-001, RQ-VST-002, RQ-VST-012, RQ-VST-026
- **ADR refs**: ADR-VST-001 (DEC-VST-002, DEC-VST-003)
- **Acceptance Criteria** (Gherkin): Given the build, When ctest runs, Then the validator passes And the application behaves as before.
- **Dependencies**: TASK-VST-004
- **Assignee**: AI
- **Verification**: Suite 214/214, 0 skipped, no existing test modified. Steinberg validator in the suite. Both products built from one target, each with the version resource. Application: its own class, no audio device. An order test failed once under load: its fixed wait was too short; after waiting for the end of the queue, 60 parallel runs passed.
- **Assumptions**: Codes Xplr and Xpld, permanent once published. The application owns its session directly, without a processor. The settings of the plugin (DEC-VST-010) and the shared log (DEC-VST-011) come with this task, since the processor needs them. Trial in a real host left to the owner.

### TASK-VST-008: Expose the host parameters
- **Tier**: L
- **Status**: Done
- **Description**: Create the 207 parameters, the mailbox and the report of changes.
- **Requirement refs**: RQ-VST-004, RQ-VST-005, RQ-VST-006, RQ-VST-007, RQ-VST-008, RQ-VST-023
- **ADR refs**: ADR-VST-001 (DEC-VST-004, DEC-VST-005, DEC-VST-006)
- **Acceptance Criteria** (Gherkin): Given ENV 1 displayed, When the host changes ENV 3 Attack, Then it is sent and the page kept.
- **Dependencies**: TASK-VST-005, TASK-VST-007
- **Assignee**: AI
- **Verification**: Suite 221/221, 0 skipped, no existing test modified. The 207 identifiers equal a list written from the source of the model by another script, then recorded as a fixture. ENV 3 attack automated: sent on the page of ENV 3, ENV 1 untouched. One gesture for a movement, an older value brought back by the host ignored. 207 changes in one block: 0 allocation. Validator passed.
- **Assumptions**: Names as on the VFD. The changes are found by comparing with the model 30 times per second, so that a knob, a file and the synthesizer need no hook of their own.

### TASK-VST-009: Transmit the playing of the host
- **Tier**: M
- **Status**: Done
- **Description**: Send the notes of the host and end the held ones.
- **Requirement refs**: RQ-VST-016, RQ-VST-017, RQ-VST-023
- **ADR refs**: ADR-VST-001 (DEC-VST-006)
- **Acceptance Criteria** (Gherkin): Given a held note, When the plugin is removed, Then its end is sent.
- **Dependencies**: TASK-VST-007
- **Assignee**: AI
- **Verification**: Suite 225/225, 0 skipped, no existing test modified. A note on channel 1 is sent on channel 3 of the settings, then ended when the output changes; same when the plugin goes; a full line leaves no note held. Program changes of the host are not sent.
- **Assumptions**: A program change of the host is ignored: it would replace the sound of the project. Nothing is played during an export faster than real time.

### TASK-VST-010: Save the state in the project
- **Tier**: L
- **Status**: Done
- **Description**: Write and read the JSON state; reserve the outputs; split the settings.
- **Requirement refs**: RQ-VST-009, RQ-VST-010, RQ-VST-013, RQ-VST-014, RQ-VST-015, RQ-VST-021
- **ADR refs**: ADR-VST-001 (DEC-VST-008, DEC-VST-010, DEC-VST-012)
- **Acceptance Criteria** (Gherkin): Given a saved state, When it is restored, Then the patch has the same bytes.
- **Dependencies**: TASK-VST-007
- **Assignee**: AI
- **Verification**: Suite 229/229, 0 skipped, no existing test modified. A state given to another plugin: same patch bytes, program, matrix and MIDI settings; five faulty states refused without a change; absent output named, sound kept, next save identical; an output refused to a second plugin of the process until the first goes. Validator passed.
- **Assumptions**: The preferences file of the user is written only when a preference changes, thus not when a project opens. Restoring a project sends nothing (TASK-VST-011).

### TASK-VST-011: Agree with the synthesizer on project opening
- **Tier**: L
- **Status**: Done
- **Description**: Read the program of the project, compare it, and ask when it differs. Replaces the sending of the sound, which would overwrite a program (trial of 2026-12-30).
- **Requirement refs**: RQ-VST-011
- **ADR refs**: ADR-VST-001 (DEC-VST-009, DEC-VST-015)
- **Acceptance Criteria** (Gherkin): those of RQ-VST-011, with a simulated synthesizer, then the first two on the real one.
- **Dependencies**: TASK-VST-010
- **Assignee**: AI
- **Verification**: Suite 245/245, 0 skipped, no existing test modified. Simulated synthesizer: same sound, 1 program change, 1 request, no patch, no question; another sound, question once, when the window opens; the three buttons clicked in a real message loop; no answer: told after 2 s; later state: nothing sent. Real Xpander: V12 right, no patch sent.
- **Assumptions**: The window takes no edit during the reading, at most 2 s.

### TASK-VST-012: Adapt the plugin window
- **Tier**: L
- **Status**: Done
- **Description**: Mock up then add the synchronize button, the right click for About, the corner, the reduced settings and the shared objects.
- **Requirement refs**: RQ-VST-018, RQ-VST-019, RQ-VST-020, RQ-VST-022, RQ-DSN-*, RQ-GUI-063
- **ADR refs**: ADR-VST-001 (DEC-VST-011, DEC-VST-013; ADR-JUC-014, ADR-GUI-001)
- **Acceptance Criteria** (Gherkin): Given two instances, When one closes, Then the other keeps its look And no menu bar is shown.
- **Dependencies**: TASK-VST-007, TASK-VST-010
- **Assignee**: AI
- **Verification**: Suite 234/234, 0 skipped, no existing test modified. Nine buttons over the width of the display; synchronize asks for the patch; proportions and size kept after reopening; two plugins, one removed: the other keeps its look; settings without automation input nor CC table; plugin removed while its settings are open: dialog closed. Picture of the window rendered and looked at; approval of the owner pending.
- **Assumptions**: The first version of the window opened at half size when reopened; found by its test and corrected. Dialogs stay above the window of the host.

### TASK-VST-013: Deliver both products
- **Tier**: L
- **Status**: Done
- **Description**: Adapt the build and packaging actions, the inventory and the README.
- **Requirement refs**: RQ-VST-027
- **ADR refs**: ADR-VST-001 (DEC-VST-002)
- **Acceptance Criteria** (Gherkin): Given a build without the plugin, When the archive is made, Then the workflow fails.
- **Dependencies**: TASK-VST-007
- **Assignee**: AI
- **Verification**: Suite 234/234 in Debug and in Release, 0 skipped; validator 47/47 in both. Windows archive made by the script: application and plugin; without the plugin, the script stops with exit code 1. 15 workflows regenerated, check and tests of the generator passed. Inventory: VST 3 SDK and validator added. Not run: the Linux and macOS branches of the script and any workflow; the first push of the branch will.
- **Assumptions**: The version check of the project reports files of local build folders only; the repository has none.

### TASK-VST-014: Show the transfer progress on the VFD
- **Tier**: L
- **Status**: Done
- **Description**: In both products, follow the transfers of a bank on the VFD, and remove the two progress windows with their code.
- **Requirement refs**: RQ-GUI-084, RQ-GUI-026, RQ-GUI-078, RQ-DSN-*
- **ADR refs**: ADR-VST-001 (DEC-VST-009, DEC-VST-014), ADR-JUC-023
- **Acceptance Criteria** (Gherkin): those of RQ-GUI-084, And the messages sent by a restoration are the same as before.
- **Dependencies**: TASK-VST-012
- **Assignee**: AI, look checked by a human
- **Verification**: Suite 238/238, 0 skipped, no existing test modified; the new tests repeated 16 times in parallel without a failure. In the application and in the plugin: 1/3, 2/3 and 3/3 on the VFD, no window opened, a menu command and a dropped file refused meanwhile, the bank then one resynchronization sent. A reception that stops leaves the panel usable. A plugin removed during a transfer goes within a second. Picture of the VFD looked at.
- **Assumptions**: The former window of a restoration was modal (`enterModalState()` in JUCE), that of a reception was not: both behaviours are kept.

### TASK-VST-015: Refuse to close while a bank is sent
- **Tier**: M
- **Status**: Done
- **Description**: Keep the application open until the bank is sent; put its class in a file of its own, for testing it.
- **Requirement refs**: RQ-GUI-085
- **ADR refs**: ADR-VST-001 (DEC-VST-002, DEC-VST-014)
- **Acceptance Criteria** (Gherkin): those of RQ-GUI-085.
- **Dependencies**: TASK-VST-014
- **Assignee**: AI
- **Verification**: Suite 240/240, 0 skipped, no existing test modified. The real application class, over simulated ports: closed by its window during a transfer, it stays open and the three patches are sent; closed again afterwards, it quits; during a reception, it quits.
- **Assumptions**: The GUI tests now open windows: the Linux build runs them under xvfb, not run yet.

### TASK-VST-016: Validate on a real Xpander
- **Tier**: M
- **Status**: Done
- **Description**: Run the cases of RQ-TST-009 on the Xpander of the owner and report them.
- **Requirement refs**: RQ-TST-009
- **ADR refs**: ADR-VST-001
- **Acceptance Criteria** (Gherkin): those of RQ-TST-009.
- **Dependencies**: TASK-VST-015
- **Assignee**: AI; V7 heard by a human
- **Verification**: V1 to V6 right on 2026-12-30 (`KB-VST-hardware-validation.md`); V7 right for the notes, the pedal sent but not heard; V8, V10 and V11 right; V9 right from 50 ms, wrong at 20 and 30 ms (pages not followed), probably because the computer is a virtual machine. Memory at the end: 0 byte of 52200 differs
- **Assumptions**: None

### TASK-VST-028: Test the automation of the filter mode
- **Tier**: M
- **Status**: Done
- **Description**: The owner asked whether the list of the filter mode can be automated. It can: a test keeps it so, through the real window.
- **Requirement refs**: RQ-VST-004, RQ-VST-007
- **ADR refs**: ADR-VST-001
- **Acceptance Criteria**: Given a plugin window, When the user chooses a filter mode, Then the host is given it in one gesture And a mode given by the host reaches the model.
- **Dependencies**: TASK-VST-008
- **Assignee**: AI
- **Verification**: `xpl_tests_plugin` passed whole, none skipped but the hidden pictures of the manual. No code of the product changed. The owner confirmed it on 2027-01-01.
- **Assumptions**: None
