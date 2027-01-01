# ADR-MLT-001: Multi patch engine

## Status
Accepted (owner, 2027-01-01)

## Context
The application must read, edit, follow and store the multi patches of the Xpander (FTR-MLT-001). `XpanderController` holds one sound, the single
patch, and reads every program change as a single patch. Its transmit queue must keep its order. The Xpander does not tell its mode at startup, and
the same message has two meanings by what is selected on its panel (FACT-MSR-044, FACT-MSR-045, FACT-OWM-087).

## Decision

### DEC-MLT-001: Multi patch beside the single patch
- **Statement**: The model SHALL use a class `XpanderMultiPatch`, apart from `XpanderTone`, for holding the 58 values of a multi patch.
- **Rationale**: The two are kept at the same time (RQ-MLT-017). It has no randomizer, matrix or file, which `AbstractTone` requires.

### DEC-MLT-002: Table of the multi settings
- **Statement**: `XpanderMultiPatch` SHALL use one table giving, for each setting, its place in the dump, page, subpage, control and limits, for reading, writing, sending and following the panel.
- **Rationale**: One place for FACT-MSR-040, FACT-MSR-043 and FACT-MSR-053. The numbers of voices and zones are values of this table: a Matrix-12 would have its own (RQ-MLT-015, RQ-MLT-016).

### DEC-MLT-003: Raw bytes kept under the settings
- **Statement**: `XpanderMultiPatch` SHALL keep the bytes received and replace only those of the settings changed, for giving back unchanged a value out of range.
- **Rationale**: A parameter brings its value back within its limits; most patches of the owner's backup hold values out of them (RQ-MLT-014, FACT-BKP-001).

### DEC-MLT-004: Dedicated multi editor class
- **Statement**: `XpanderController` SHALL use a class `MultiPatchEditor`, which it owns, for every multi operation.
- **Rationale**: The controller has 1800 lines. It keeps the ports, the queue and the sorting of the messages received, and gives the editor what concerns it.

### DEC-MLT-005: Multi edits through the transmit queue
- **Statement**: The sending thread SHALL use the existing queue, unchanged, for the multi settings, scanned after those of the single patch.
- **Rationale**: Each setting is an `XpanderParameter`, sent by value after its page (FACT-MSR-065). The code of the page select is that of the single patch; the delay is that of the multi edits (RQ-MLT-022).

### DEC-MLT-006: Message sequence as one queue entry
- **Statement**: The queue SHALL use an entry that holds several messages, sent in a row with the delays of RQ-MLT-022, for the mode, the patch selection and the single patch of a voice.
- **Rationale**: An edit between PATCH EDIT and MULTI would reach the single patch. After a change of mode, 100 ms lost edits and stores, 250 ms did not (FACT-MSR-085); the other messages need 100 ms (FACT-MSR-086). In the queue, the edits of the single patch leave before the mode changes, and the window never waits. For that, what is asked waits for the next scan of the single patch. After a sequence, the page is unknown and selected again. A stop of the controller waits for the entries of the multi mode: a sequence cut in the middle would leave a voice selected.

### DEC-MLT-007: Tracked state of the panel
- **Statement**: `MultiPatchEditor` SHALL use one object holding the mode, the voice selected and the comparison, updated by each message sent or received, for choosing what to send before a selection.
- **Rationale**: MULTI leaves a voice or a comparison, but starts one otherwise (FACT-OWM-087, FACT-OWM-216). While the mode is unknown, at startup, SINGLE then MULTI are sent, right from every mode (FACT-MSR-085).

### DEC-MLT-008: Storage by whole dump
- **Statement**: `MultiPatchEditor` SHALL use a dump of the 58 values, followed by the selection of its number, for storing and renaming.
- **Rationale**: The store message can write a single patch (FACT-MSR-045); a dump names its destination and holds the name (FACT-MSR-063, RQ-MLT-012). The selection puts the stored patch in the edit buffer (FACT-MSR-075). The edits waiting in the queue are dropped: the dump holds them.

### DEC-MLT-009: Received messages sorted by mode
- **Statement**: `XpanderController` SHALL use the mode tracked for giving the program changes, pages and edits received to the multi editor or to the single patch, never to both.
- **Rationale**: RQ-MLT-011, RQ-MLT-017. A multi dump is taken only if its number was requested; the backup keeps the first look at it (RQ-CTL-026). The messages sent are kept 300 ms, for not taking one that ECHO sends back for a button (FACT-MSR-068). All this is off until the application turns it on: the plugin is unchanged. In multi mode, the automation input gives its notes only: its program changes and the control changes of its table are dropped on arrival.

### DEC-MLT-010: Single patch names read when idle
- **Statement**: `MultiPatchEditor` SHALL use requests of single patches, one at a time and only while the queue is empty, for filling a table of 100 names.
- **Rationale**: The patches of the shown voices first, then the others, about 25 s in all, estimated from the size of a dump and 100 ms of delay. An answer requested for its name never replaces the edited patch. A restored memory empties the table (RQ-MLT-005).

## Consequences
- **Easier**: adding the format of the Matrix-12, or the plugin, which has the same controller.
- **Harder**: the state of the panel is deduced; a message lost makes it wrong until the next button pressed.
- **Constrained**: a patch edited on the panel before the first entry in the MULTI tab is lost (RQ-MLT-003).

## Alternatives Considered
- **Multi settings added to `XpanderTone`**: rejected, patch files, randomizer and plugin parameters would see them.
- **Automation of the single patch of each voice**: rejected by the owner, six single patches would have to be held and edited at once.
- **Store message**: rejected, it can replace a single patch.
- **Commands waiting on the message thread**, as for the single patch: rejected, they can pass between two messages of the queue.
- **Second controller for the multi mode**: rejected, two queues on one port.

## Diagram

```mermaid
classDiagram
    AbstractController <|-- XpanderController
    AbstractController *-- ParameterQueue
    XpanderController *-- XpanderTone : single patch
    XpanderController *-- MultiPatchEditor
    MultiPatchEditor *-- XpanderMultiPatch
    MultiPatchEditor *-- PanelState
    MultiPatchEditor *-- SinglePatchNames
    XpanderMultiPatch *-- "50" XpanderParameter : table of settings
    AbstractParameter <|-- XpanderParameter
    AbstractParameter <|-- MessageSequence
    ParameterQueue o-- AbstractParameter
```

```mermaid
sequenceDiagram
    participant W as Window
    participant E as MultiPatchEditor
    participant Q as Queue
    participant X as Xpander
    W->>E: single patch 42 for voice 1
    E->>Q: one entry: PATCH EDIT 1, program 42, MULTI
    W->>E: volume 2 = 50
    Q->>X: PATCH EDIT 1, program 42, MULTI
    Q->>X: page VOLUME, then value 50
    W->>E: store in 10
    E->>Q: one entry: [MULTI if a voice is selected], dump 10, program 10
    Q->>X: the messages of the entry
    E->>X: request of multi patch 10
    X-->>E: dump 10
    E-->>W: patch changed
```

```mermaid
stateDiagram-v2
    [*] --> Unknown
    Unknown --> Multi : SINGLE, MULTI sent
    Unknown --> Single : SINGLE received
    Single --> Multi : MULTI
    Multi --> Single : SINGLE
    Multi --> VoiceSelected : PATCH EDIT
    VoiceSelected --> Multi : MULTI
    Multi --> Comparing : MULTI
    Comparing --> Multi : MULTI
```
