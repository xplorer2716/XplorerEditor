# ADR-VST-002: Plugin robustness

## Status
Accepted

## Context
The review of the VST3 code (`KB-VST-code-review.md`) shows cases where a host can meet a crash, a lost sound or a hanging note: RQ-VST-029 to
RQ-VST-038. The transmit queue must not change, nor the behaviour of the application beyond the scope of these requirements.

## Decision

### DEC-VST-016: Controller stopped around a restoration
- **Statement**: The `Session` SHALL stop the controller by its base class before it changes the ports of a state, and start it after the patch is in place, for leaving no thread on a port being closed (RQ-VST-029).
- **Rationale**: The settings window already works so. The stop joins the sending thread, thus waits for the SysEx in progress. No all-notes-off and no request are added.

### DEC-VST-017: Accepted state kept until applied
- **Statement**: The `Processor` SHALL keep the last accepted state under a lock until it is applied, for giving it back to a host that saves meanwhile (RQ-VST-030).
- **Rationale**: Neither function is called by the audio thread. A later state replaces the one waiting.

### DEC-VST-018: Bypass written by the processor
- **Statement**: The `Processor` SHALL write `processBlockBypassed` with the release of `HostPlaying`, for ending the notes without a lock (RQ-VST-031).
- **Rationale**: The release exists already, for the end of the audio.

### DEC-VST-019: Lock of the Linux output
- **Statement**: The JUCE output port SHALL take a lock around each message on Linux only, for sending it whole (RQ-VST-033).
- **Rationale**: On Windows a note would wait for the SysEx being sent; WinMM needs no lock.

### DEC-VST-020: Changed values merged into the settings file
- **Statement**: The settings services SHALL read the file again when they save and put there only the values that differ from those they had, for keeping the changes of the other products (RQ-VST-038).
- **Rationale**: One function compares value by value. The format of the file does not change. Two saves at the very same moment can still lose one: a user does not do it by hand.

## Consequences
- **Easier**: a state can come at any moment.
- **Harder**: a restoration waits for the SysEx in progress, a few milliseconds.
- **Constrained**: on Linux a note can wait for the message in progress.

## Alternatives Considered
- **Lock around the output port on all systems**: rejected, it delays the notes on Windows.
- **Refuse a state while busy**: rejected, the host would lose its undo.
- **Watch the settings file**: rejected, the colours of an open window would change by themselves.

## Diagram

```mermaid
classDiagram
    Processor *-- Session
    Processor *-- HostPlaying
    Processor o-- ProjectState : waiting state
    Session *-- XpanderController
    XpanderController *-- MidiOutputPort
    HostPlaying ..> XpanderController : notes
    Session *-- ISettingsService
    ISettingsService <|-- ProjectSettingsService
    ISettingsService <|-- XmlSettingsService
    ProjectSettingsService ..> XmlSettingsService : changed values
```

```mermaid
sequenceDiagram
    participant H as Host
    participant P as Processor
    participant S as Session
    participant W as Sending thread
    H->>P: setStateInformation
    P->>P: keep the accepted state
    H->>P: getStateInformation
    P-->>H: the accepted state
    P->>S: when idle, restore
    S->>S: end the held notes
    S->>W: stop, wait for the SysEx in progress
    S->>S: close and open the ports, put the patch
    S->>W: start
    P->>H: new parameter values
```
