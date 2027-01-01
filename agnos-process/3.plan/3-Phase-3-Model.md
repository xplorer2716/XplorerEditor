# PLAN-JUC-004: Phase 3 — Model (`xpl_model`)

### TASK-JUC-040: Constants & enums
- **Tier**: M
- **Description**: Constants & enums (`XpanderConstants` port, page/subpage tables)
- **Requirement and ADR refs**: RQ-MOD-001..003

### TASK-JUC-041: Parameter types
- **Tier**: L
- **Description**: Parameter types (base, signed, mod-matrix, full-tone) with byte-exact SysEx generation tests
- **Requirement and ADR refs**: RQ-MOD-010..013, RQ-TST-003

### TASK-JUC-042: Nibble packetization reader/writer
- **Tier**: M
- **Description**: Nibble packetization reader/writer
- **Requirement and ADR refs**: RQ-MOD-040

### TASK-JUC-043: `XpanderSinglePatch` binary mapping
- **Tier**: M
- **Description**: `XpanderSinglePatch` binary mapping (399-byte layout)
- **Requirement and ADR refs**: RQ-MOD-022 (layout)

### TASK-JUC-044: `XpanderTone`
- **Tier**: L
- **Description**: `XpanderTone`: full 226-parameter map + program numbers + name handling
- **Requirement and ADR refs**: RQ-MOD-020, 021, 023

### TASK-JUC-045: Tone ⇄ bytes round-trip
- **Tier**: L
- **Description**: Tone ⇄ bytes round-trip (`FromByteArray`/`ToByteArray`) against fixtures
- **Requirement and ADR refs**: RQ-MOD-022, RQ-MOD-050, RQ-TST-002

### TASK-JUC-046: Modulation matrix
- **Tier**: L
- **Description**: Modulation matrix (entries, rules, edit ops, randomize)
- **Requirement and ADR refs**: RQ-MOD-030..033

### TASK-JUC-047: Tone reader/writer + sysex file type detection + bank enumeration
- **Tier**: L
- **Description**: Tone reader/writer + sysex file type detection + bank enumeration
- **Requirement and ADR refs**: RQ-MOD-041..043
