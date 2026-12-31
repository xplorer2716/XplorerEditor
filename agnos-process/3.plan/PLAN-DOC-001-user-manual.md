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
- **Status**: Done
- **Description**: Text and three drawings, checked by a test against the source code.
- **Requirement refs**: RQ-DOC-001
- **ADR refs**: ADR-DOC-001
- **Acceptance Criteria**: those of RQ-DOC-001
- **Dependencies**: TASK-DOC-001
- **Assignee**: AI
- **Verification**: test_build_manual.py, 9 tests passed, none skipped: 80 texts of the interface found in the source code, links and pictures present. Pages looked at.
- **Assumptions**: The pictures are drawn by the windows themselves (ManualPictures.cpp), rather than captured by the owner. The menus of FL Studio and Cubase are those of the manual of SuperJX.

### TASK-DOC-003: Produce the PDF
- **Tier**: L
- **Status**: Done
- **Description**: Command, template, font and tests, adapted from SuperJX.
- **Requirement refs**: RQ-DOC-002
- **ADR refs**: ADR-DOC-001
- **Acceptance Criteria**: those of RQ-DOC-002
- **Dependencies**: TASK-DOC-002
- **Assignee**: AI
- **Verification**: test_build_manual.py, 9 tests passed, none skipped. PDF of 22 pages made on Windows: cover with the version, contents, index. macOS and Linux: seen by the workflows only (TASK-DOC-004).
- **Assumptions**: None

### TASK-DOC-004: Deliver the PDF
- **Tier**: L
- **Status**: Done
- **Description**: Action, packaging, publication, triggers and generated workflows.
- **Requirement refs**: RQ-DOC-003, RQ-BLD-021, RQ-BLD-023
- **ADR refs**: ADR-DOC-001
- **Acceptance Criteria**: those of RQ-DOC-003
- **Dependencies**: TASK-DOC-003
- **Assignee**: AI
- **Verification**: Tests seen failing, then passed, none skipped: generator 5, archives of the three systems 0 failure. Action make-manual run on Windows, publication run with a false gh. Not seen yet: the workflows on GitHub, macOS and Linux included, and a release.
- **Assumptions**: The version is also in the name of the PDF inside the archives. The canary artifacts hold the PDF too.

### TASK-DOC-005: Update the README
- **Tier**: M
- **Status**: Done
- **Description**: The plugin, the manual, the platforms and the recent functions, without repeating the manual.
- **Requirement refs**: RQ-DOC-001, RQ-VST-001
- **ADR refs**: ADR-DOC-001
- **Acceptance Criteria**: Given the README, When its local links are followed, Then each file and chapter exists And it tells what the plugin does.
- **Dependencies**: TASK-DOC-002
- **Assignee**: AI
- **Verification**: Links to files and chapters checked by a script: none missing. No code, thus no unit test.
- **Assumptions**: None
