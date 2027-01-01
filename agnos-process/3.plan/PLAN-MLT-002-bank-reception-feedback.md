# PLAN-MLT-002: Bank reception feedback

## Overview
A backup without answer showed nothing, never ended and blocked the next one (owner, 2027-01-01).

## References
- **Requirements**: RQ-GUI-084, RQ-CTL-004, RQ-CTL-005
- **ADRs**: ADR-VST-001 (DEC-VST-014)

---

## Tasks

### TASK-MLT-003: Report each step of a bank reception
- **Tier**: M
- **Status**: Done
- **Description**: Shows the count from the request, tells the end with its file, and gives up after 10 s of silence or at once with a closed port. Same for the single patches.
- **Requirement refs**: RQ-GUI-084, RQ-CTL-004, RQ-CTL-005
- **ADR refs**: ADR-VST-001 (DEC-VST-014)
- **Acceptance Criteria**: those of RQ-GUI-084 on the reception
- **Dependencies**: None
- **Assignee**: AI
- **Verification**: All the test programs pass in Debug on Windows, none skipped, with 4 new scenarios: full backup, silence of 10 s, file not writable, closed ports. Real Xpander, previous build: 0 message in 90 s with SYSTEMX off, which is the reported defect; 200 messages in 17 s with SYSTEMX on. The new window on the real Xpander is to be checked by the owner.
- **Assumptions**: 10 s of silence. Accepted by the report of the owner, who asked to know what happens and when it ends. `ApplicationTests` now opens the input of its silent synthesizer, which a reception needs; its checks are unchanged.
