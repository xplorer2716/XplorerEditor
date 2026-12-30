# PLAN-JUC-001: Phase 0 — Bootstrap

### TASK-JUC-010: `juce/` CMake skeleton
- **Tier**: L
- **Description**: `juce/` CMake skeleton: FetchContent JUCE 8 + Catch2, layer targets, CTest wiring, warning-clean empty libs, GPL headers template
- **Requirement and ADR refs**: RQ-BLD-001..006

### TASK-JUC-011: CI workflow
- **Tier**: M
- **Description**: CI workflow: Linux configure/build/ctest on push
- **Requirement and ADR refs**: RQ-BLD-007

### TASK-JUC-012: Reference test fixtures
- **Tier**: M
- **Description**: Test fixtures: reference `.syx` files (1 single patch min., 1 all-data dump) + expected byte vectors extracted from the C# reference
- **Requirement and ADR refs**: RQ-TST-002, RQ-TST-003
