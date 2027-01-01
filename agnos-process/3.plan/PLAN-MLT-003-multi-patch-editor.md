# PLAN-MLT-003: Multi patch editor

## Overview
Specification, then realisation, of the multi patch editor for the Xpander. The tasks of realisation are added once the requirements are accepted.

## References
- **Requirements**: RQ-MLT-001 to RQ-MLT-020 (FTR-MLT-001)
- **ADRs**: None yet

---

## Tasks

### TASK-MLT-012: Specify the multi patch editor
- **Tier**: M
- **Status**: Done
- **Description**: Writes the requirements of the editor and ties RQ-CTL-026 to them.
- **Requirement refs**: RQ-MLT-001 to RQ-MLT-020, RQ-CTL-026
- **ADR refs**: None
- **Acceptance Criteria**: Given the 58 values of the dump (FACT-MSR-040), When the requirements are read, Then each value has its setting and its range, and the owner accepted them.
- **Dependencies**: TASK-MLT-011
- **Assignee**: AI
- **Verification**: Index rebuilt, no duplicate, every cited RQ exists. The 58 values are covered by RQ-MLT-004, 006, 008 and 009. Accepted by the owner in the chat, 2027-01-01, with the default number (RQ-MLT-020) and the renaming as for a single patch (RQ-MLT-009).
- **Assumptions**: SINGLE tab at startup; a program change of the automation input selects a multi patch.

### TASK-MLT-013: Record the behaviour of unsaved edits
- **Tier**: M
- **Status**: Done
- **Description**: Adds the two trials of the owner to the measures and adjusts the requirements that depend on them.
- **Requirement refs**: RQ-MLT-003, RQ-MLT-009, RQ-MLT-013, RQ-IDX-015, RQ-IDX-016
- **ADR refs**: None
- **Acceptance Criteria**: Given the trials of the owner, When the facts are searched, Then both are found, and no requirement still waits for them.
- **Dependencies**: TASK-MLT-012
- **Assignee**: AI
- **Verification**: Index built with exit code 0: 2 new facts, 1 changed (size of the file), 0 retired. Built in a temporary clone, since 9 pictures and documents not declared in `0.facts/` make the generator refuse.
- **Assumptions**: None
