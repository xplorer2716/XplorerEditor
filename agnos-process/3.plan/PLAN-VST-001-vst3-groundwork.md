# PLAN-VST-001: VST3 requirements and architecture

## Overview
Prepares the VST3 plugin: tool to read the code, analysis against SuperJX, requirements and decisions. No product code.

## References
- **Requirements**: RQ-QLT-020, FTR-VST-001
- **ADRs**: ADR-VST-001

---

## Tasks

### TASK-VST-001: Port the tree-sitter code reader
- **Tier**: M
- **Status**: Done
- **Description**: Port the C++ part of the SuperJX skills `architecture-doc` and `facts-index` as the skill `code-model`, usable on both repositories.
- **Requirement refs**: RQ-QLT-020
- **ADR refs**: None
- **Acceptance Criteria** (Gherkin): Given the two repositories, When the five commands run, Then they answer without reading a build folder.
- **Dependencies**: None
- **Assignee**: AI
- **Verification**: `unittest`: 5 run, 5 passed, 0 skipped (written first, failed on the missing module). `globals` and `relations` answered on XplorerEditor and on SuperJX (`--root`).
- **Assumptions**: The drawing and document-checking scripts of SuperJX are not ported: they serve its `docs/architecture.md`, which has no equivalent here. `0.facts` is not reproduced.

### TASK-VST-002: Analyse the code for a plugin
- **Tier**: M
- **Status**: Done
- **Description**: Compare XplorerEditor with SuperJX and list what prevents a plugin, pages and automation included.
- **Requirement refs**: FTR-VST-001
- **ADR refs**: ADR-VST-001
- **Acceptance Criteria** (Gherkin): Given both repositories, When the analysis is read, Then each obstacle names its place in the code and its effect in a host.
- **Dependencies**: TASK-VST-001
- **Assignee**: AI
- **Verification**: `agnos-process/1.requirements/KB-VST-vst3-knowledge-base.md`: 10 obstacles with their place; 207 host parameters counted from `XpanderTone::initializeParameterMap()` and its generated file.
- **Assumptions**: No test: a document, no code.

### TASK-VST-003: Write the VST3 requirements
- **Tier**: L
- **Status**: Done
- **Description**: Write FTR-VST-001, ADR-VST-001 and the implementation plan PLAN-VST-002, then get the approval of the owner.
- **Requirement refs**: FTR-VST-001
- **ADR refs**: ADR-VST-001
- **Acceptance Criteria** (Gherkin): Given the three documents, When the owner approves them, Then ADR-VST-001 becomes Accepted and the first task can start.
- **Dependencies**: TASK-VST-002
- **Assignee**: AI
- **Verification**: Approved by the owner on 2026-12-30, after a contradictory analysis of the transmit queue (`KB-VST-transmit-queue-report.md`). Each RQ-VST and DEC-VST is cited by a task (checked by script).
- **Assumptions**: 50 ms for RQ-VST-025.
