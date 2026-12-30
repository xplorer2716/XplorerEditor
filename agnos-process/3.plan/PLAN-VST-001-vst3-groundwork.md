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
