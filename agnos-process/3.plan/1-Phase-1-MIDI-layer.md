# PLAN-JUC-002: Phase 1 — MIDI layer (`xpl_midi`)

### TASK-JUC-020: `MidiMessage` value type + backend interfaces
- **Tier**: M
- **Description**: `MidiMessage` value type + backend interfaces (`MidiBackend`, `MidiInputPort`, `MidiOutputPort`)
- **Requirement and ADR refs**: RQ-MID-040, RQ-MID-010..012 (types)

### TASK-JUC-021: `MockMidiBackend`
- **Tier**: M
- **Description**: `MockMidiBackend`: scriptable input, captured output, loopback wiring
- **Requirement and ADR refs**: RQ-MID-041

### TASK-JUC-022: `SysexStreamIterator`
- **Tier**: M
- **Description**: `SysexStreamIterator` (byte-stream splitter, reference-identical)
- **Requirement and ADR refs**: RQ-MID-030

### TASK-JUC-023: `JuceMidiBackend` adapters
- **Tier**: L
- **Description**: `JuceMidiBackend` adapters (enumeration, open-by-name, hot-swap, send/receive incl. large SysEx, error callback)
- **Requirement and ADR refs**: RQ-MID-001..006, 010..012, 020..024

### TASK-JUC-024: Optional loopback integration test
- **Tier**: M
- **Description**: Optional loopback integration test (skipped without virtual MIDI cable)
- **Requirement and ADR refs**: RQ-TST-005
