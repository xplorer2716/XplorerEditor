# PLAN-DOC-001: User manual

## Overview
New manual for both products, its PDF, its delivery, and the setting that the earlier manual described without its field.

## References
- **Requirements**: RQ-DOC-001, RQ-DOC-002, RQ-DOC-003, RQ-GUI-086
- **ADRs**: ADR-DOC-001

---

## Tasks

### TASK-DOC-001: Add the default patch number field
- **Tier**: M
- **Status**: Done
- **Description**: Field of the MIDI page of the settings, in the application only.
- **Requirement refs**: RQ-GUI-086, RQ-SET-002, RQ-DSN-021
- **ADR refs**: ADR-JUC-014
- **Acceptance Criteria**: those of RQ-GUI-086
- **Dependencies**: None
- **Assignee**: AI
- **Verification**: Test seen failing (no field), then passed: `xpl_tests_plugin` 38 scenarios, `xpl_tests_app_juce` 60, none skipped.
- **Assumptions**: An emptied field keeps the former number.

### TASK-DOC-002: Write the manual
- **Tier**: M
- **Status**: Not Started
- **Description**: Text and three drawings, checked by a test against the source code.
- **Requirement refs**: RQ-DOC-001
- **ADR refs**: ADR-DOC-001
- **Acceptance Criteria**: those of RQ-DOC-001
- **Dependencies**: TASK-DOC-001
- **Assignee**: AI
- **Verification**:
- **Assumptions**:

### TASK-DOC-003: Produce the PDF
- **Tier**: L
- **Status**: Not Started
- **Description**: Command, template, font and tests, adapted from SuperJX.
- **Requirement refs**: RQ-DOC-002
- **ADR refs**: ADR-DOC-001
- **Acceptance Criteria**: those of RQ-DOC-002
- **Dependencies**: TASK-DOC-002
- **Assignee**: AI
- **Verification**:
- **Assumptions**:

### TASK-DOC-004: Deliver the PDF
- **Tier**: L
- **Status**: Not Started
- **Description**: Action, packaging, publication, triggers and generated workflows.
- **Requirement refs**: RQ-DOC-003, RQ-BLD-021, RQ-BLD-023
- **ADR refs**: ADR-DOC-001
- **Acceptance Criteria**: those of RQ-DOC-003
- **Dependencies**: TASK-DOC-003
- **Assignee**: AI
- **Verification**:
- **Assumptions**:
