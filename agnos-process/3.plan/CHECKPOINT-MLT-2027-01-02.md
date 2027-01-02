# Checkpoint of session MLT, 2027-01-02

To resume: read this file, then the tasks TASK-MLT-026 and TASK-MLT-027. Branch `feature/MLT`, pushed.

## Done
- TASK-MLT-012 to TASK-MLT-021: specification, decisions and engine, the engine checked on the real Xpander.
- TASK-MLT-022 mode tabs, TASK-MLT-023 mixer, TASK-MLT-024 zones, TASK-MLT-025 commands by mode: tested on a **simulated** Xpander only.

## Open
- TASK-MLT-026: validation on the real Xpander with the owner, then the MULTI tab in the user manual.
- TASK-MLT-027: unstable single patch 00, in a session of its own.

## To try on the real Xpander (TASK-MLT-026)
Save the whole memory first. Program: target `XplorerApp_Standalone`, Release, in `juce/build-qlt`.

| # | Trial | Expected | Requirement |
|---|---|---|---|
| 1 | Look of the MULTI tab and of the disabled buttons | as `juce/tools/multi-mockup-xpander.svg`, but for lighter marks on the faders | RQ-MLT-004 to RQ-MLT-008, RQ-MLT-021 |
| 2 | SINGLE and MULTI on the panel | the tab follows | RQ-MLT-002 |
| 3 | Volume, PATCH EDIT then a number, + and - on the panel | the screen follows | RQ-MLT-011 |
| 4 | Each setting changed on the screen | its effect is heard | RQ-MLT-010 |
| 5 | Single patch edited, visit to MULTI, return | its edits are kept | RQ-MLT-017 |
| 6 | Multi patch stored, then renamed | no other patch changes | RQ-MLT-009, RQ-MLT-012 |
| 7 | Another patch chosen, or the application closed, with edits not stored | a question comes first | RQ-MLT-013 |
| 8 | Settings closed in multi mode | the MULTI tab stays. The call is tested, not the window | RQ-MLT-017 |
| 9 | `.syx` file dropped on the MULTI tab | multi patches or bank: confirmation, then written at the numbers of the file; lone single patch: refused. No test | RQ-MLT-021, RQ-CTL-001 |
| 10 | 100 edits that change page each time | no wrong value | RQ-MLT-018 |
| 11 | Backup of the whole memory | count, then end told | RQ-GUI-084 |

## To be decided by the owner
- **`OberheimXpanderMidiSpec`, README, change log of 01/02/2027**: "Multi patch of the Matrix-12: 243 bytes, not 219". The owner says it is not true: it was read in a `.syx` file that holds garbage. 219 is not proven either: it is computed from an untested structure without the single patches. Proposal: say that the size is not known. To correct with it: the section on the Matrix-12, and the viewer, which decodes 118 values (`XpanderSysEx.h`, `XpanderSysEx.cpp`, its tests). Nothing was changed.
- **Multi patch files**: out of the first version (FTR-MLT-001). To create them alone, or with their six single patches, and to choose the number written?
- **Confirmation of a dropped file**: it speaks of ALL the patches, even for one multi patch.

## Risks, not proven
- Read in the code, not tried: a multi patch chosen on the panel during a backup is asked to the Xpander, and its answer could be counted in the bank.
- Two scenarios that existed before failed once each with all the programs running together: "A movement of the user is one gesture for the host, without echo" (plugin) and "An edit made just before a change of mode leaves before it" (engine). Each passed at every later run. Load is suspected.

## Useful to know
- Tests: build `juce/build-qlt` in Debug, then run `xpl_tests_*`; 322 scenarios, none skipped. Run those of the plugin and of the controller apart from the others: they depend on time.
- The hidden test `[.picture]` of `xpl_tests_app_juce` draws the MULTI tab in `multi-tab.png`, in the current folder.
- Help for tests of the window: `juce/tests/support/MultiWindow.hpp`.
