# PLAN-MLT-001: Multi patch source facts

## Overview
Gathers what the documents say about the multi patches, before any requirement on their edition.

## References
- **Requirements**: RQ-IDX-001, RQ-IDX-010, RQ-IDX-012 to RQ-IDX-015
- **ADRs**: ADR-IDX-001

---

## Tasks

### TASK-MLT-001: Index the owner's manual
- **Tier**: M
- **Status**: Done
- **Description**: Declares the Xpander Owner's Manual as the source `OWM` and adds its facts to the index.
- **Requirement refs**: RQ-IDX-001, RQ-IDX-010, RQ-IDX-012 to RQ-IDX-015
- **ADR refs**: ADR-IDX-001
- **Acceptance Criteria**: Given the manual declared with its origin and rights, When the generator runs, Then the six multi patch pages are found by the search, marked `DOCUMENTED`, And earlier facts are unchanged, And a second run gives the same bytes.
- **Dependencies**: TASK-MLT-002
- **Assignee**: AI
- **Verification**: 279 new facts, 314 unchanged, 0 retired; second run: same bytes. VOLUME, PAN, TRANSPOSE, VIB, CV/MIDI, ZONES and MISC are FACT-OWM-144 to FACT-OWM-157, marked `documented`. 14 search tests passed, none skipped.
- **Assumptions**: No OCR of the images: the reviewed text already describes them. No new test: no code changes.

### TASK-MLT-002: Correct the detection of code blocks
- **Tier**: M
- **Status**: Done
- **Description**: Code opened and closed on one line was taken for the start of a block, and hid the titles after it.
- **Requirement refs**: RQ-IDX-012
- **ADR refs**: ADR-IDX-001
- **Acceptance Criteria**: Given code opened and closed on one line, When the generator runs, Then the next title opens its section.
- **Dependencies**: None
- **Assignee**: AI
- **Verification**: New test seen failing, then 43 generator tests passed, none skipped. The facts of the earlier sources are unchanged.
- **Assumptions**: None

### TASK-MLT-004: Describe the multi patch format
- **Tier**: M
- **Status**: Done
- **Description**: Sheet of the fields of a multi patch, their possible values and the next test, from two real backups (`KB-MLT-multi-patch-format.md`).
- **Requirement refs**: RQ-IDX-015, RQ-CTL-026
- **ADR refs**: None
- **Acceptance Criteria**: Given two full backups, When their multi patches are compared, Then each of the 58 values has a field, its possible values and its level of proof.
- **Dependencies**: TASK-MLT-001
- **Assignee**: AI
- **Verification**: 100 multi patches of 58 values read in each backup; highest value of each place listed; one patch differs, by its name only.
- **Assumptions**: The order of the choices is that of FACT-XSH-089, not checked.

### TASK-MLT-005: Index the full backup
- **Tier**: M
- **Status**: Done
- **Description**: Declares the full backup of the owner's Xpander as the source `BKP` and adds its fact to the index.
- **Requirement refs**: RQ-IDX-001, RQ-IDX-006, RQ-IDX-010, RQ-IDX-013 to RQ-IDX-015
- **ADR refs**: ADR-IDX-001
- **Acceptance Criteria**: Given the backup declared with its origin and rights, When the generator runs, Then the search finds it by the name of a patch, marked `DUMPS`, And earlier facts are unchanged, And a second run gives the same bytes.
- **Dependencies**: TASK-MLT-004
- **Assignee**: AI
- **Verification**: 1 new fact, FACT-BKP-001, 593 unchanged, 0 retired; second run: same bytes. Found by `MOOGBASS`. 43 generator tests and 14 search tests passed, none skipped.
- **Assumptions**: This file is the backup of 2027-01-01 of TASK-MLT-004: same date, and multi 00 is named `AAAAAAAA`. Its multi 01 is not the witness patch.

### TASK-MLT-009: Separate the knowledge sheets
- **Tier**: S
- **Status**: Done
- **Description**: The owner moved the `KB-*` sheets from `1.requirements/` to `4.knowledge/`; their paths and the project rules follow.
- **Requirement refs**: RQ-IDX-015
- **ADR refs**: None
- **Acceptance Criteria**: Given the sheets moved, When the repository is searched, Then no path leads to their former place.
- **Dependencies**: None
- **Assignee**: Human (move), AI (paths, rules)
- **Verification**: N/A (Tier S)
- **Assumptions**: None
