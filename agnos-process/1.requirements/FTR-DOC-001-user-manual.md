# FTR-DOC-001: User manual

## Overview
Manual of the application and of the VST3 plugin, for a musician without technical knowledge, delivered as a PDF with each deployment.
Model: the manual of SuperJX, same owner (`RQ-DOC-009`, `RQ-DOC-010`, `RQ-CIN-014` of that project).

## Stakeholders
- **Owner**: owner of the project
- **Consumers**: owners of an Xpander or a Matrix-12

---

## Functional Requirements

### RQ-DOC-001: Manual content
- **Category**: Functional
- **EARS Type**: Ubiquitous
- **Statement**: The user manual SHALL explain, for both products: the installation, the cables, the settings of the synthesizer, the MIDI ports with drawings and an example, the first steps, each menu and setting, the pages and sub-pages of the synthesizer, the usual faults, and the words used.
- **Overwriting**: it SHALL tell which commands replace a program in the memory of the synthesizer, and which program.
- **Tried combinations**: it SHALL name only those the owner has tried: Xpander, FL Studio, Cubase.
- **Rationale**: The earlier manual ignores the plugin and its MIDI chapter is hard to follow.
- **Priority**: Must
- **Acceptance Criteria**: Given the manual, When its quotes of the interface are searched in the source code, Then each one is there And its links and pictures exist.
- **Dependencies**: RQ-VST-018, RQ-VST-020, RQ-VST-011, RQ-GUI-008, RQ-GUI-086

### RQ-DOC-002: Manual in PDF
- **Category**: Functional
- **EARS Type**: Event-driven
- **Statement**: WHEN the command of the manual is run with a version, it SHALL write a PDF with a cover showing this version, a table of contents, the text, the pictures and an index.
- **Rationale**: Readable without a network, and tied to the version used.
- **Priority**: Must
- **Acceptance Criteria**: Given the source, When the command runs on Windows, macOS or Linux, Then the PDF is written And a missing picture or chapter stops it with its name.
- **Dependencies**: RQ-DOC-001

### RQ-DOC-003: Manual in each deployment
- **Category**: Functional
- **EARS Type**: Event-driven
- **Statement**: WHEN a deployment is published, each archive SHALL hold `Xplorer-<version>-User-Manual.pdf`, and the release SHALL also show this file alone.
- **Trigger**: a change of the manual or of its tools starts the same workflows as a change of the code.
- **Rationale**: Owner, 2026-12-31.
- **Priority**: Must
- **Acceptance Criteria**: Given a build without the PDF, When the archive is made, Then the workflow fails and publishes nothing And given a complete deployment, When its files are listed, Then the PDF is there once.
- **Dependencies**: RQ-DOC-002, RQ-BLD-021, RQ-BLD-023, RQ-VST-027
