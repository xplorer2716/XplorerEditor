# PLAN-BLD-006: Production cut secret

## Overview
The secret of the production cut gets a name specific to Xplorer, asked by the owner.

## References
- **Requirements**: RQ-BLD-028
- **ADRs**: ADR-BLD-003

---

## Tasks

### TASK-BLD-026: Rename the production cut secret
- **Tier**: S
- **Status**: Done
- **Description**: `cut-deployment` reads `XPLORER_CUT_DEPLOYMENT` instead of `CUT_DEPLOYMENT`.
- **Requirement refs**: RQ-BLD-028
- **ADR refs**: ADR-BLD-003
- **Acceptance Criteria**: Given the secret `XPLORER_CUT_DEPLOYMENT`, When `cut-deployment` runs on `main`, Then the checkout authenticates with it.
- **Dependencies**: None
- **Assignee**: AI
- **Verification**: N/A (Tier S)
- **Assumptions**: The owner creates the secret; the run is seen on GitHub only.
