# PLAN-MLT-001: Multi patch source facts

## Overview
Gathers what the documents say about the multi patches, before any requirement on their edition.

## References
- **Requirements**: RQ-IDX-001, RQ-IDX-010, RQ-IDX-012 to RQ-IDX-016, RQ-TST-010, RQ-TST-011
- **ADRs**: ADR-IDX-001

---

## Tasks

### TASK-MLT-001: Index the owner's manual
- **Tier**: M
- **Status**: Done
- **Description**: Declares the Xpander Owner's Manual as the source `OWM` and adds its facts to the index.
- **Requirement refs**: RQ-IDX-001, RQ-IDX-010, RQ-IDX-012 to RQ-IDX-015
- **ADR refs**: ADR-IDX-001
- **Acceptance Criteria**: Given the manual declared with its origin and rights, When the generator runs, Then the six multi patch pages are found by the search, marked `DOCUMENTED`, And earlier facts are unchanged, And a second run gives the same bytes.
- **Dependencies**: TASK-MLT-002
- **Assignee**: AI
- **Verification**: 279 new facts, 314 unchanged, 0 retired; second run: same bytes. VOLUME, PAN, TRANSPOSE, VIB, CV/MIDI, ZONES and MISC are FACT-OWM-144 to FACT-OWM-157, marked `documented`. 14 search tests passed, none skipped.
- **Assumptions**: No OCR of the images: the reviewed text already describes them. No new test: no code changes.

### TASK-MLT-002: Correct the detection of code blocks
- **Tier**: M
- **Status**: Done
- **Description**: Code opened and closed on one line was taken for the start of a block, and hid the titles after it.
- **Requirement refs**: RQ-IDX-012
- **ADR refs**: ADR-IDX-001
- **Acceptance Criteria**: Given code opened and closed on one line, When the generator runs, Then the next title opens its section.
- **Dependencies**: None
- **Assignee**: AI
- **Verification**: New test seen failing, then 43 generator tests passed, none skipped. The facts of the earlier sources are unchanged.
- **Assumptions**: None

### TASK-MLT-004: Describe the multi patch format
- **Tier**: M
- **Status**: Done
- **Description**: Sheet of the fields of a multi patch, their possible values and the next test, from two real backups.
- **Requirement refs**: RQ-IDX-015, RQ-CTL-026
- **ADR refs**: None
- **Acceptance Criteria**: Given two full backups, When their multi patches are compared, Then each of the 58 values has a field, its possible values and its level of proof.
- **Dependencies**: TASK-MLT-001
- **Assignee**: AI
- **Verification**: 100 multi patches of 58 values read in each backup; highest value of each place listed; one patch differs, by its name only.
- **Assumptions**: The order of the choices is that of FACT-XSH-089, not checked.

### TASK-MLT-005: Index the full backup
- **Tier**: M
- **Status**: Done
- **Description**: Declares the full backup of the owner's Xpander as the source `BKP` and adds its fact to the index.
- **Requirement refs**: RQ-IDX-001, RQ-IDX-006, RQ-IDX-010, RQ-IDX-013 to RQ-IDX-015
- **ADR refs**: ADR-IDX-001
- **Acceptance Criteria**: Given the backup declared with its origin and rights, When the generator runs, Then the search finds it by the name of a patch, marked `DUMPS`, And earlier facts are unchanged, And a second run gives the same bytes.
- **Dependencies**: TASK-MLT-004
- **Assignee**: AI
- **Verification**: 1 new fact, FACT-BKP-001, 593 unchanged, 0 retired; second run: same bytes. Found by `MOOGBASS`. 43 generator tests and 14 search tests passed, none skipped.
- **Assumptions**: This file is the backup of 2027-01-01 of TASK-MLT-004: same date, and multi 00 is named `AAAAAAAA`. Its multi 01 is not the witness patch.

### TASK-MLT-009: Separate the knowledge sheets
- **Tier**: S
- **Status**: Done
- **Description**: The owner moved the knowledge sheets from `1.requirements/` to `4.knowledge/`; their paths and the project rules follow.
- **Requirement refs**: RQ-IDX-015
- **ADR refs**: None
- **Acceptance Criteria**: Given the sheets moved, When the repository is searched, Then no path leads to their former place.
- **Dependencies**: None
- **Assignee**: Human (move), AI (paths, rules)
- **Verification**: N/A (Tier S)
- **Assumptions**: None

### TASK-MLT-006: Describe the differences of the Matrix-12
- **Tier**: M
- **Status**: Done
- **Description**: Messages, pages, zones and supposed dump of the Matrix-12, each with its level of proof, beside those of the Xpander.
- **Requirement refs**: RQ-IDX-015, RQ-IDX-016
- **ADR refs**: None
- **Acceptance Criteria**: Given the facts on both synthesizers, When their multi modes are compared, Then each difference cites its fact and its level, And nothing is given as checked on a Matrix-12.
- **Dependencies**: TASK-MLT-004
- **Assignee**: AI
- **Verification**: 9 differences, 7 documented and 2 assumed; every FACT identifier cited exists in the index (script). Supposed size: 2 x 30 + 8 + 30 + 8 = 106 values, 219 bytes.
- **Assumptions**: No Matrix-12 available.

### TASK-MLT-010: Structure the knowledge wiki
- **Tier**: M
- **Status**: Done
- **Description**: Linked pages with a header, a catalogue and a journal; rules of the wiki; citations of the sheets removed from the requirements, decisions and plans.
- **Requirement refs**: RQ-IDX-016
- **ADR refs**: None
- **Acceptance Criteria**: Given the wiki, When it is checked, Then each page is in the catalogue with its header, And no link is dead, And no fact, requirement, decision or plan cites a page.
- **Dependencies**: TASK-MLT-009
- **Assignee**: AI
- **Verification**: 10 pages in the catalogue, all with a header; 23 links, 0 dead; 0 citation of a page in the facts, requirements, decisions and plans.
- **Assumptions**: No automatic test: documents only, checked by a script not kept.

### TASK-MLT-007: Capture the messages of the multi mode
- **Tier**: M
- **Status**: Done
- **Description**: Tool that records what the synthesizer sends and sorts it by page; then the capture of the witness patch on the Xpander, added to the facts as measured.
- **Requirement refs**: RQ-TST-010, RQ-IDX-001, RQ-IDX-015
- **ADR refs**: None
- **Acceptance Criteria**: Given the Xpander in multi mode, When the owner sets the witness patch, Then each message is recorded with its page, And the capture is a fact marked `MEASURED`, for the Xpander only.
- **Dependencies**: TASK-MLT-006
- **Assignee**: AI (tool), Human (front panel)
- **Verification**: Tool: 14 tests passed, none skipped; 5 messages sent through a virtual MIDI loop, all recorded and explained. Xpander: 1099 messages, each of the 11 pages opened recorded; 39 new facts marked `measured`, 602 unchanged. Second patch: 162 messages, zone modes, pan and wave. The 58 values of the dump are proven.
- **Assumptions**: The order + then - of the keys is the one asked of the owner.

### TASK-MLT-008: Check the messages received by the Xpander
- **Tier**: M
- **Status**: Done
- **Description**: Program that sends the messages of the multi mode to the Xpander and reads what its memory then holds: request of one multi patch, dump, remote edition in three ways, patch of a voice, store.
- **Requirement refs**: RQ-TST-011
- **ADR refs**: None
- **Acceptance Criteria**: Given the memory saved, When a multi patch is edited and written in M99, Then the patch read back holds the values sent, And M99 is put back at the end.
- **Dependencies**: TASK-MLT-007
- **Assignee**: AI, Human (instrument)
- **Verification**: Program: 11 tests passed on a simulated Xpander, none skipped; on a MIDI loop without synthesizer, it stops before any write. Xpander: 44 of 45 edits right in each of 3 ways; the last one, the name, went to the place of the cursor; request, dump, patch of a voice and + key right. M99 and single patch 99 put back. The memory is equal to the saved one: the difference reported in single patch 00 came from the page shown (FACT-MSR-071), now the same at both readings.
- **Assumptions**: Writes in M99 only, agreed by the owner on 2027-01-01. Single patch 99 is written only to repair it, if a store replaced it.

### TASK-MLT-011: Index the measures on the Xpander
- **Tier**: M
- **Status**: Done
- **Description**: Declares what the trials of TASK-VST-016 show of the instrument as the source `MSR`, so that a requirement can cite it.
- **Requirement refs**: RQ-IDX-001, RQ-IDX-010, RQ-IDX-013 to RQ-IDX-016, RQ-VST-011
- **ADR refs**: ADR-IDX-001
- **Acceptance Criteria**: Given the measures declared with their origin and rights, When the generator runs, Then each one is a fact marked `MEASURED`, with the way it was obtained and its limit, And earlier facts are unchanged, And a second run gives the same bytes.
- **Dependencies**: TASK-MLT-010
- **Assignee**: AI
- **Verification**: 8 new facts, 594 unchanged, 0 retired; second run: same bytes. 43 generator tests and 14 search tests passed, none skipped.
- **Assumptions**: Only the behaviour of the instrument is a fact; the results of the plugin and the probable causes stay knowledge. The pedal trial is left out: its cause is unknown.

### TASK-MLT-028: Index the Matrix-12 manual
- **Tier**: M
- **Status**: Done
- **Description**: Declares the owner's manual of the Matrix-12 as the source `MTX` and brings what it settles into the knowledge pages.
- **Requirement refs**: RQ-IDX-001, RQ-IDX-013, RQ-IDX-014, RQ-IDX-016
- **ADR refs**: ADR-IDX-001
- **Acceptance Criteria**: Given the manual declared, When the facts on the multi patches are searched, Then those of the Matrix-12 are found with their reliability.
- **Dependencies**: TASK-MLT-006
- **Assignee**: AI
- **Verification**: Index built with exit code 0: 940 new facts, 0 changed, 0 retired. The owner decided its publication, as for the manual of the Xpander; the rights field tells the notice of the manufacturer.
- **Assumptions**: None
