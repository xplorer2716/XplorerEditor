# PLAN-BLD-005: Cancellation of outdated checks

## Overview
A new commit stops the checks of the previous one. Rule taken from SuperJX, same owner and licence.

## References
- **Requirements**: RQ-BLD-034
- **ADRs**: ADR-BLD-003

---

## Tasks

### TASK-BLD-025: Cancel outdated workflow runs
- **Tier**: M
- **Status**: Done
- **Description**: `concurrency` rule written by the generator into the workflows that only check.
- **Requirement refs**: RQ-BLD-034, RQ-BLD-023
- **ADR refs**: ADR-BLD-003
- **Acceptance Criteria**: those of RQ-BLD-034
- **Dependencies**: None
- **Assignee**: AI
- **Verification**: Tests of the generator seen failing, then 8 passed, none skipped; `--check` right. The cancellation itself is seen on GitHub only.
- **Assumptions**: None
