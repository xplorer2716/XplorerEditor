# ADR-VST-001: VST3 plugin beside the standalone application

## Status
Accepted (owner, 2026-12-30)

## Context
FTR-VST-001 asks for a VST3 plugin from the code of the standalone application. The window owns the whole session today,
the sending queue, which the modulation matrix depends on, keeps every edit in order, and one paged control stands for several parameters (`agnos-process/1.requirements/KB-VST-vst3-knowledge-base.md`). SuperJX,
of the same owner, already ships both products; its decisions are reused where the synthesizer allows it. The plugin
window follows the design system (RQ-DSN-*, ADR-JUC-014).

## Decision

### DEC-VST-001: Processor as session owner
- **Statement**: A `Session` class SHALL hold the controller, the MIDI backend, the settings and the dispatcher, owned by the `AudioProcessor` for outliving the window (RQ-VST-003).
- **Rationale**: `MainComponent` owns them today. The standalone application owns the same class directly, without a processor it would not use.

### DEC-VST-002: One plugin target for both formats
- **Statement**: The build SHALL use `juce_add_plugin` with the formats `VST3 Standalone` and an application class compiled in the standalone format only, for producing both products (RQ-VST-001, RQ-VST-002).
- **Rationale**: Proven in SuperJX (DEC-BLD-002, DEC-STA-001, DEC-STA-005 there). `JUCE_USE_CUSTOM_PLUGIN_STANDALONE_APP` removes the audio device. JUCE stays at 8.0.9.

### DEC-VST-003: Silent external instrument
- **Statement**: The plugin SHALL use the category `Instrument|External`, one event input, one silent stereo output and an infinite tail for being accepted and kept running by hosts (RQ-VST-026).
- **Rationale**: Same choice and evidence as DEC-DAW-001 and DEC-DAW-002 of SuperJX.

### DEC-VST-004: Host parameters taken from the model
- **Statement**: The plugin SHALL create one host parameter per page-independent parameter of `XpanderTone`, with its model name as identifier, for separating automation from the displayed page (RQ-VST-004, RQ-VST-005, RQ-VST-006).
- **Rationale**: `setParameter()` already addresses the model by name, and the names hold the instance (`ENV_3_ATTACK`). Host names are readable, such as "ENV 3 Attack".

### DEC-VST-005: Modulation amounts by line number
- **Statement**: The plugin SHALL expose the amount of each of the 20 matrix lines, without source, destination or quantize, for automating the modulation depth (RQ-VST-004, RQ-VST-008).
- **Rationale**: The three others change the structure of the patch, and a change of destination takes several messages. The line number is the only stable identity. An amount goes through `changeModulationSourceAmount()`, never `setParameter()`, under one lock with the edits of the user, since the matrix image has none.

### DEC-VST-006: Lock-free mailbox for host changes
- **Statement**: The plugin SHALL use one atomic value and one flag per host parameter, and a fixed line of notes, for passing the changes of the audio thread to the sending thread (RQ-VST-016, RQ-VST-023).
- **Rationale**: `setParameter()` locks and allocates. Same mechanism as DEC-DAW-005 and DEC-DAW-013 of SuperJX. Several values of one parameter within one tick leave only the last one, as for a knob; accepted by the owner on 2026-12-30.

### DEC-VST-007: Host values through the transmit queue
- **Statement**: The sending thread SHALL take all the changed values of the mailbox at each tick and put them in the existing transmit queue for playing them as those of a knob (RQ-VST-024, RQ-VST-028).
- **Rationale**: Decision of the owner: the queue keeps the increments of a movement and the order that the modulation matrix needs. ADR-JUC-005 and the application are unchanged. Measured with a simulated synthesizer: 0 wrong matrix in 60 runs (`agnos-process/1.requirements/KB-VST-transmit-queue-report.md`).

### DEC-VST-008: JSON state with patch bytes
- **Statement**: The plugin SHALL use a JSON text with a format number, the SysEx bytes of the patch in hexadecimal, the MIDI settings and the window size for its state (RQ-VST-009, RQ-VST-010, RQ-VST-014).
- **Rationale**: The conversion of the patch to bytes is already tested. The text is checked whole before any change.

### DEC-VST-009: Commands with delays on a worker thread
- **Statement**: The plugin SHALL run the commands that wait between messages on one worker thread, the application keeping its present thread, for leaving the message thread free (RQ-VST-025).
- **Rationale**: Each program change waits at least 100 ms today, on the message thread. The synthesizer needs these delays: only the thread that waits changes. The order with the queue is to be proven as for DEC-VST-007.

### DEC-VST-010: Settings split by owner
- **Statement**: The settings service SHALL take its MIDI section from the project in a host and from the file in the application for separating instances (RQ-VST-010, RQ-VST-020, RQ-VST-021).
- **Rationale**: `ISettingsService` is already injectable (RQ-SET-005).

### DEC-VST-011: Process-wide objects shared by count
- **Statement**: The logger and the look-and-feel SHALL be held by `juce::SharedResourcePointer` for ending with the last instance (RQ-VST-022).
- **Rationale**: The destructor of the window ends them today, whatever the other instances.

### DEC-VST-012: Reservation of an output
- **Statement**: The `midi` layer SHALL use one reservation per output name in the process for refusing it to a second plugin (RQ-VST-015).
- **Rationale**: Same as DEC-DAW-008 of SuperJX. A host that isolates each plugin in a process escapes it.

### DEC-VST-013: Command surface chosen by product
- **Statement**: The window SHALL receive the list of its commands from its product, menu bar or extra buttons, for showing no menu in a host (RQ-VST-018, RQ-VST-019, RQ-VST-020).
- **Rationale**: The actions already have one implementation each. The new button uses a vector icon (ADR-GUI-001) and design tokens (ADR-JUC-014), after a mockup approved by the owner.

### DEC-VST-014: Transfer progress through the session
- **Statement**: The `Session` SHALL report the progress of a bank transfer to the window, which shows it on the VFD in both products, for replacing `ProgressWindow` and `juce::ThreadWithProgressWindow` (RQ-GUI-084).
- **Rationale**: Decision of the owner. The restoration of the application then runs on the command thread of DEC-VST-009, for this command only: its other commands keep their present thread. Approved by the owner on 2026-12-30.

### DEC-VST-015: Patch read apart from the edited one
- **Statement**: The controller SHALL give the patch asked for a comparison to the `Session`, instead of loading it, for leaving the sound of the project untouched (RQ-VST-011).
- **Rationale**: A patch received replaces the edited one today, whatever asked for it. The request is a command of DEC-VST-009. The application never asks for a comparison, so its reception does not change. Approved by the owner on 2026-12-30.

## Consequences
- **Easier**: one code for both products; recall of the sound with the project.
- **Harder**: the session leaves `MainComponent` (1620 lines), the riskiest step; it comes first, without a change of behaviour.
- **Constrained**:
  - the plugin and manufacturer codes and the identifiers never change after the first published version;
  - several curves together arrive late, and so do the edits made meanwhile: 8 curves for 5 s took 34 s more to send, at 20 ms. The manual must say it;
  - on Windows, a port already open in the host may be refused to the plugin;
  - a dump overwrites a program of the Xpander: a plugin sends the sound of a project only when the user asks for it (RQ-VST-011).

## Alternatives Considered
- **One host parameter per visible control, plus a page parameter**: 1-1 with the window, but two envelopes could not be automated together, and changing the page would change what a curve means.
- **All 267 model values, matrix structure included**: complete, but a curve on a destination would rewire the patch at each step.
- **SysEx through the host**: depends on each host (ADR-DAW-001 of SuperJX).
- **Separate plugin target beside `juce_add_gui_app`**: leaves the application untouched, but doubles the sources, options and packaging.
- **Queue replaced by the newest values, page by page** (first version of DEC-VST-007): contested by the owner; the matrix was wrong in 58 runs of 60.
- **Simple values merged inside the queue**: bounded too, but changes the application and the component the matrix depends on.
- **Mailbox read only when the queue is empty**: no delay, but increments are lost as soon as several curves play: 20 then 60 only, for 8 curves at 100 ms.
- **Context menu for all the actions, as in SuperJX**: refused by the owner, the buttons exist; a right click only offers About.
- **Upgrade to JUCE 9 at the same time**: mixes two sources of regressions.

## Diagram

```mermaid
classDiagram
    class XplorerProcessor {
        processBlock()
        getStateInformation()
        setStateInformation()
    }
    class Session
    class HostParameters
    class HostMailbox
    class XpanderController
    class JuceMidiBackend
    class ISettingsService {
        <<interface>>
    }
    class MainComponent
    class PluginWindow
    class StandaloneApplication
    XplorerProcessor *-- Session
    XplorerProcessor *-- HostParameters
    HostParameters *-- HostMailbox
    Session *-- XpanderController
    Session *-- JuceMidiBackend
    Session *-- ISettingsService
    PluginWindow *-- MainComponent
    MainComponent --> Session
    StandaloneApplication *-- Session
    StandaloneApplication *-- MainComponent
```

```mermaid
sequenceDiagram
    participant H as Host audio thread
    participant M as HostMailbox
    participant S as Sending thread
    participant Q as Transmit queue
    participant X as Xpander
    participant W as Window
    Note over W: shows ENV 1
    H->>M: ENV_3_ATTACK = 40
    H->>M: ENV_3_ATTACK = 42
    S->>M: changed values, at each tick
    M-->>S: ENV_3_ATTACK = 42
    S->>Q: ENV_3_ATTACK = 42
    Q-->>S: ENV_3_ATTACK = 42
    S->>X: page select ENV 3
    Note over S: one transmit delay
    S->>X: attack = 42
    S-->>W: value changed, page kept
```
