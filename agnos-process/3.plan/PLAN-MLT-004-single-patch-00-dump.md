# PLAN-MLT-004: Single patch 00 dump

## Overview
Two values of the dump of single patch 00 were read differently from one reading to another. FACT-MSR-071 explains it by the page shown on the
Xpander; the owner doubts it (2027-01-01). To be treated in a debug session of its own. The multi editor does not wait for it.

## References
- **Requirements**: RQ-TST-011, RQ-IDX-015, RQ-CTL-005
- **ADRs**: None

---

## Tasks

### TASK-MLT-027: Explain the unstable single patch 00
- **Tier**: M
- **Status**: Not Started
- **Description**: Finds why places 103 and 105 of the dump of single patch 00 (TRACK 1 point 5, TRACK 2 point 1) change, then corrects FACT-MSR-071, the knowledge pages and `check_multi.py` accordingly.
- **Known**:
  - Read: 8 and 0 (VCO 1), 14 and 0 (TRACK 1), 14 and 16 (TRACK 2), 25 and 24 (VOLUME, 9 times), 24 and 16 (PAN, twice). The page was the only condition noted: a link, not a cause.
  - Patch 00 was wholly replaced after FACT-BKP-001: `RHODES` there, `OBERHEIM` in the Xpander on 2027-01-01 (126 of 196 values differ). Probably by the owner, who made several trials (2027-01-01); the owner allows any write in this Xpander. All the readings above are of `OBERHEIM`; that the backup also holds 8 and 0 is thus a coincidence.
  - Single patch 97 changed by one value (place 74, 0 to 73) during the first run of TASK-MLT-016, without any message naming it; then read the same 8 times. Put back. Seen again in a second run, on another computer, during edits sent every 30 ms and not at 50 ms (FACT-MSR-088). Maybe the same cause, not proven.
  - In a dump of the whole memory the single patches go from 99 down to 0: patch 00 is the last one.
- **To try**: the same page several times, in another order; patch 00 asked alone and with the whole memory; another patch selected; another content in patch 00; single mode only; the two points read on the screen of the Xpander; the raw bytes, kept each time.
- **Suspects**: a memory of the Xpander that changes by itself, the edit buffer sent instead of the memory, the place of the last patch, the reception on this virtual machine, the check program itself.
- **Requirement refs**: RQ-TST-011, RQ-IDX-015, RQ-CTL-005
- **ADR refs**: None
- **Acceptance Criteria**: Given the Xpander of the owner, When the cause supposed is produced then removed, three times each, Then the two values change and come back each time, and the facts tell what is proven and what is not.
- **Dependencies**: None
- **Assignee**: AI, with the owner
- **Verification**: -
- **Assumptions**: -
