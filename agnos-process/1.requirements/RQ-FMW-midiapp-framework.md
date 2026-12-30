# FTR-FMW-001: MidiApp Framework Port (C++)

Scope: C++ port of `MidiApp.MidiController` Model/Controller abstractions. UI-side framework classes (`AbstractControllerMainForm`, UIControls) are covered by RQ-GUI.

## Parameter model

### RQ-FMW-001: Abstract parameter

The framework shall provide an abstract parameter with: unique name, optional label, min value, max value, step (≠ 0), current value, changed flag, and an associated SysEx message.

### RQ-FMW-002: Parameter quantization, clamping and change detection

When a parameter value is set, the parameter shall quantize it to the step (integer division), clamp it to [min, max], and only when the resulting value differs from the current one: store it, set the changed flag, and regenerate its SysEx message.

### RQ-FMW-003: Cloneable, thread-safe parameter

The parameter shall be cloneable (deep copy including its SysEx message) and thread-safe for concurrent get/set.

## Tone model

### RQ-FMW-010: Abstract tone

The framework shall provide an abstract tone owning an insertion-ordered parameter map keyed by parameter name, a tone name, and a MIDI channel validated to 0–15.

### RQ-FMW-011: Tone randomization

When randomization is requested with an exclusion set and an optional humanize ratio, the tone shall randomize every non-excluded parameter within its bounds; with humanize, the new value shall stay within ±ratio of the current value (clamped); two-state parameters shall pick min or max with equal probability.

### RQ-FMW-012: Tone morphing

When morphing two tones of the same type with factor f ∈ [0,1], the framework shall set each eligible parameter of the result tone to (1−f)·A + f·B (integer-truncated), using the tone-defined eligible-parameter set.

## Tone I/O

### RQ-FMW-020: Tone reader and writer interfaces

The framework shall define reader/writer interfaces: read one tone from file into an existing tone, read all tones of a bank file as (name, tone) pairs, and write one tone to file.

## Controller core

### RQ-FMW-030: Controller tone ownership and lifecycle

The controller shall own the edited tone (created via a factory method implemented by subclasses) and expose Start/Stop lifecycle controlling input reception and the transmit worker.

### RQ-FMW-031: Set a parameter by name

When `SetParameter(name, value)` is called with a known parameter name and parameter setting is enabled, the controller shall update that parameter; unknown names shall be rejected without side effect.

### RQ-FMW-032: Automation table between parameters and CC numbers

The controller shall expose an automation table as a bidirectional map between parameter names and CC numbers, where one CC number may map to several parameter names; lookups shall be thread-safe.

### RQ-FMW-033: Temporary disabling of one CC number

The controller shall allow temporarily disabling one CC number (the one being edited from the UI) so automation input for it is ignored.

### RQ-FMW-034: Configurable transmit delay

The controller shall expose a configurable parameter transmit delay in ms (≥ 0, reference default 20 ms).

## Transmit worker

### RQ-FMW-040: Transmit worker tick

While running, the transmit worker shall, every transmit-delay tick: scan the parameter map, enqueue a clone of each parameter whose changed flag is set (then clear the flag), dequeue at most one queued parameter, and send its SysEx message to the synth output.

### RQ-FMW-041: Cooperative worker stop

When the controller stops, the worker shall terminate cooperatively within 2 s and the queue shall be cleared; starting again shall begin with an empty queue.

### RQ-FMW-042: FIFO and thread-safe transmit queue

The queue shall preserve FIFO order and be safe against concurrent enqueue/dequeue.

## Automation input behavior

### RQ-FMW-050: Mapped CC scaled to its parameters

When a CC message arrives on the automation input and its CC number is mapped (and not disabled), the controller shall, for each mapped parameter, scale the 0–127 CC value to the parameter range as in the reference (ratio × (max+|min|) − |min|; for two-state parameters values > 63 map to max), set the parameter, and raise a parameter-change notification.

### RQ-FMW-051: Unmapped automation messages forwarded to the synth

When a CC message arrives whose number is not mapped, or any non-CC channel message arrives on the automation input, the controller shall forward it to the synth output re-stamped on the tone's MIDI channel.

### RQ-FMW-052: SysEx and system messages forwarded to the synth

When SysEx, System Common or System Realtime messages arrive on the automation input, the controller shall forward them unchanged to the synth output.

## Events

### RQ-FMW-060: Parameter-change event

The controller shall raise a parameter-change event (name, value) consumable by the UI layer, for automation-driven and programmatic changes.

### RQ-FMW-061: Event delivery through an injectable dispatcher

Controller event callbacks shall be deliverable to the UI thread via an injectable dispatcher, so the core stays UI-framework-agnostic.

## Services

### RQ-FMW-070: Diagnostic logging

The framework shall provide diagnostic logging with severity levels, configurable at runtime, writing to a per-user application log file (reference: `applog.txt`).
- *Amended 2026-09-05 (owner decision, session LOG, ADR-FMW-001):* **The port's log file is named `xplorer.log`, not `applog.txt`.** The reference filename is kept above only as the .NET behaviour this requirement was originally written against; the shipped file name is `xplorer.log`, resolved next to the settings directory (RQ-SET-008, ADR-SET-001) unless overridden.

### RQ-FMW-071: Bug-report facility

~~The framework shall provide a bug-report facility that captures exception context including MIDI device state, equivalent in content to the reference `BugReportFactory`.~~
- *Withdrawn 2026-09-19 (owner decision).* `BugReportFactory` is not being ported. It was
  already confirmed out of scope for the diagnostic-logging work that closed the adjacent
  gap (ADR-FMW-001 DEC-FMW-004: "`DumpMidiInfoToLogFile` depends on
  `BugReportFactory.CreateMidiDevicesInfo()`, itself never ported... implementing it would
  be a separate feature, not this task's scope"). The domain-based diagnostic logger
  (RQ-FMW-070, RQ-FMW-073..076) now covers this project's diagnostic needs instead. Kept
  here, marked withdrawn rather than deleted, per this project's own traceability
  convention (§0 Rule 5 of `docs/architecture-analysis.md`). RQ-GUI-035's top-level
  exception dialog no longer depends on this requirement.

### RQ-FMW-072: Single-instance execution

The framework shall enforce single-instance execution per user session (reference: `FileMutex`).

### RQ-FMW-073: Three logging domains

**EARS type: Ubiquitous.** The diagnostic logger (RQ-FMW-070) SHALL classify every log line under exactly one of three domains: **MIDI I/O** (incoming and outgoing MIDI messages), **Controller calls** (calls the controller makes into the MIDI/backend layer, and calls the UI makes on the controller) and **UI events** (events occurring in the user interface). Each domain SHALL be independently enabled or disabled at runtime; a line SHALL be written only when its domain is enabled **and** its severity passes the single global severity threshold already defined by RQ-FMW-070 — there is no per-domain severity, only a per-domain on/off gate. **Priority:** Must. **Dependencies:** RQ-FMW-070.
- **Acceptance (Gherkin):** *Given* the MIDI domain is disabled, *When* a MIDI message is logged, *Then* no line is written for it regardless of severity. *Given* the MIDI domain is enabled and the global threshold is Warning, *When* an Info-level MIDI line is logged, *Then* no line is written (Info is less severe than the Warning threshold). *Given* the MIDI domain is enabled and the threshold passes, *When* the line is logged, *Then* it is written, tagged with its domain.

### RQ-FMW-074: MIDI I/O logging

**EARS type: Event-driven.** WHEN a MIDI message is received from or transmitted to a configured MIDI device, THEN, if the MIDI I/O domain (RQ-FMW-073) is enabled, the framework SHALL log it — direction (in/out), device and a summary of the message — at Info severity for ordinary traffic, Warning for a recoverable anomaly (e.g. a message rejected by a scaling/mapping rule) and Error for a transmission or device failure. **Priority:** Should. **Dependencies:** RQ-FMW-070, RQ-FMW-073.

### RQ-FMW-075: Controller-call logging

**EARS type: Event-driven.** WHEN the UI invokes an operation on the controller (e.g. `SetParameter`, Goto/Store, randomize, morph) or the controller invokes an operation on the MIDI backend, THEN, if the Controller-calls domain (RQ-FMW-073) is enabled, the framework SHALL log the call — the operation name and its key argument(s) — at Info severity for a normal call, Warning for a call rejected by validation (e.g. an unknown parameter name, RQ-FMW-031) and Error for a call that raised an exception or returned a failure. **Priority:** Should. **Dependencies:** RQ-FMW-070, RQ-FMW-073, RQ-FMW-031.

### RQ-FMW-076: UI-event logging

**EARS type: Event-driven.** WHEN a user-facing event occurs in the interface (e.g. a window or dialog opened or closed, a user-initiated action such as a menu command, page/tab navigation), THEN, if the UI-events domain (RQ-FMW-073) is enabled, the application SHALL log it — the event and its originating component — at Info severity for a normal event, Warning for a validation or usage anomaly surfaced to the user, and Error when the event reports a failure (e.g. the top-level exception handler, RQ-GUI-035). **Priority:** Should. **Dependencies:** RQ-FMW-070, RQ-FMW-073, RQ-GUI-035.
- *Amended 2026-09-05 (owner decision, session LOG, ADR-FMW-001 DEC-FMW-004):* RQ-FMW-073..076 are completed against a verified call-site inventory of the .NET reference's own `Logger` usage (57 sites, `xplorer2716/XplorerEditor-dotnet-archive` + its `MidiApp` submodule) rather than written from scratch. Each site was mapped to its C++ port location by behaviour, not by name. A minority were **excluded**, each for a specific, verified reason (never "too minor to check"): a handful of sites whose original failure mode no longer exists after the port's redesign (e.g. strongly-typed page selection replacing string parsing; cooperative `std::jthread`/`stop_token` replacing `ThreadAbortException`; `std::optional`-based settings loading replacing exception-based error reporting), and two link-click error handlers (`AboutForm`, `OpenBrowserWithUrl`) whose JUCE equivalent (`juce::HyperlinkButton` / `juce::URL::launchInDefaultBrowser()`) exposes no catchable failure to log. Two sites were also found to be **dead code** in the reference itself (a virtual method override that never calls its base) and correctly excluded on that basis, not ported. Full inventory and per-site disposition: ADR-FMW-001 DEC-FMW-004.
