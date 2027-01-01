# PLAN-IDX-001: Source fact index

## Overview
Port of the fact engine of SuperJX, adapted to the Xpander and to a public repository, then its first two sources.

## References
- **Requirements**: RQ-IDX-001 to RQ-IDX-015
- **ADRs**: ADR-IDX-001

---

## Tasks

### TASK-IDX-001: Port the fact generator
- **Tier**: L
- **Status**: Done
- **Description**: Registry, declared sources with rights and reliability, extractors, tests.
- **Requirement refs**: RQ-IDX-001 to RQ-IDX-006, RQ-IDX-008 to RQ-IDX-010, RQ-IDX-012 to RQ-IDX-015
- **ADR refs**: ADR-IDX-001
- **Acceptance Criteria**: those of these requirements
- **Dependencies**: None
- **Assignee**: AI
- **Verification**: New tests seen failing, then 42 passed, none skipped (Tesseract present).
- **Assumptions**: A source gives its reliability as a whole; what is measured goes into a source of its own.

### TASK-IDX-002: Port the fact search
- **Tier**: M
- **Status**: Done
- **Description**: Search with the reliability of each fact.
- **Requirement refs**: RQ-IDX-007, RQ-IDX-009, RQ-IDX-011, RQ-IDX-015
- **ADR refs**: ADR-IDX-001
- **Acceptance Criteria**: those of these requirements
- **Dependencies**: TASK-IDX-001
- **Assignee**: AI
- **Verification**: 14 tests passed, none skipped once the index is built; 20 queries under 1 s each.
- **Assumptions**: None

### TASK-IDX-003: Index the MIDI specification
- **Tier**: M
- **Status**: Done
- **Description**: First two sources, both public: the specification and `XpanderSysEx.h`. Project rules for the use of facts.
- **Requirement refs**: RQ-IDX-005, RQ-IDX-007, RQ-IDX-012 to RQ-IDX-015
- **ADR refs**: ADR-IDX-001
- **Acceptance Criteria**: those of these requirements on the real files
- **Dependencies**: TASK-IDX-001, TASK-IDX-002
- **Assignee**: AI
- **Verification**: 314 facts. Real index: 'page select', the page row of LFO 2 and the multi patch structure, marked ASSUMED, are found. Second run: same bytes.
- **Assumptions**: Both files are published already, under GPL-3.0, by the same owner. Left out of the SonarCloud analysis, as documents.

### TASK-IDX-004: Accept local sources
- **Tier**: L
- **Status**: Done
- **Description**: Lets a document that cannot be published stay declared in `0.facts/`, outside Git and the index. First use: GForce and Arturia files.
- **Requirement refs**: RQ-IDX-008, RQ-IDX-014, RQ-IDX-017
- **ADR refs**: ADR-IDX-001 (DEC-IDX-012)
- **Acceptance Criteria**: those of RQ-IDX-017
- **Dependencies**: TASK-IDX-001
- **Assignee**: AI
- **Verification**: 2 new tests, failing before the code and passing after; the 45 tests of the generator pass, none skipped. Generator: exit code 0, 668 facts unchanged, none from the 9 local files; `git status` no longer shows them.
- **Assumptions**: The owner asked that these files leave source control; the `local` mark is the means chosen for it.

### TASK-IDX-005: Define a measured fact
- **Tier**: S
- **Status**: Done
- **Description**: Adds to the project rules what a `measured` fact must name.
- **Requirement refs**: RQ-IDX-015
- **ADR refs**: None
- **Acceptance Criteria**: Given a fact marked `measured`, When it is read, Then its trial is named.
- **Dependencies**: None
- **Assignee**: AI
- **Verification**: N/A (Tier S)
- **Assumptions**: None
