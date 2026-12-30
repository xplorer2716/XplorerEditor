# PLAN-JUC-005: Phase 4 — Controller (`xpl_controller` + `xpl_settings`)

### TASK-JUC-050: Settings service
- **Tier**: L
- **Description**: Settings service (interface + file persistence + .NET import + defaults)
- **Requirement and ADR refs**: RQ-SET-001..006

### TASK-JUC-051: `XpanderController` base
- **Tier**: L
- **Description**: `XpanderController` base: load/save/extract, page-select-before-edit worker override, events
- **Requirement and ADR refs**: RQ-CTL-001..003, 020, 070

### TASK-JUC-052: Synth-input handlers
- **Tier**: L
- **Description**: Synth-input handlers: patch dump, panel edits, page select, prog up/down, mod edit, multi-patch ignore, MIDI-activity
- **Requirement and ADR refs**: RQ-CTL-021..027

### TASK-JUC-053: Dump machinery
- **Tier**: L
- **Description**: Dump machinery: backup/restore with pacing+progression, get-all-patches, store/goto, programmer mode
- **Requirement and ADR refs**: RQ-CTL-004..008, RQ-NFR-002

### TASK-JUC-054: Mod-matrix ops, clipboard page families, randomizer, morphing
- **Tier**: L
- **Description**: Mod-matrix ops, clipboard page families, randomizer, morphing
- **Requirement and ADR refs**: RQ-CTL-030, 040, 050, 051

### TASK-JUC-055: Synth utilities
- **Tier**: L
- **Description**: Synth utilities: tune request, smart all-notes-off, VFD text (0x05/0x06), Matrix-12 variants
- **Requirement and ADR refs**: RQ-CTL-060..062
