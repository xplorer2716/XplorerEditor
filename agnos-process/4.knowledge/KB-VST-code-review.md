---
type: analysis
synth: none
sources: code of XplorerEditor
updated: 2026-12-31
---
# KB-VST: Review of the VST3 code

2026-12-31, `feature/VST` against its merge base with `dev`. Two separate readings with tree-sitter, one by a second agent. By reading only: nothing
was reproduced. No regression of the application found.

| N° | Finding | Severity | Follow-up |
|---|---|---|---|
| 1 | `Processor::restore` closes the ports while the SysEx thread may be sending; same risk with the settings window open | Critical | RQ-VST-029 |
| 2 | A state applied later is not the one saved meanwhile; the host keeps the former parameter values | Major | RQ-VST-030 |
| 3 | Bypass: the end of a held note is lost (`processBlockBypassed` not written) | Major | RQ-VST-031 |
| 4 | Exceptions can reach the host: truncated answer, patch not written | Major | RQ-VST-032 |
| 5 | Linux: no protection of the output between two threads (JUCE) | Major, effect not proved | RQ-VST-033 |
| 6 | A host value equal to a recent one of the user is taken for an echo | Minor | RQ-VST-034 |
| 7 | An answer after 2 s replaces the sound of the project | Minor | RQ-VST-035 |
| 8 | Two instances, or one and the application, overwrite each other's preferences (`ProjectSettingsService::saveSettings`) | Minor | RQ-VST-038 |
| 9 | Reads without protection between threads: name, matrix and ports in `structure()` and `getStateInformation()` | Minor | Listed |
| 10 | Application quit by the system with the settings open: the sending restarts during the end | Minor, crash not proved | Listed |
| 11 | Values given to the host are kept without end if it sends none back | Minor | RQ-VST-034 |
| 12 | A refused state is lost if the project is saved again; conforms to RQ-VST-014 | Decision of the owner | Listed |
| 13 | A truncated patch file leaves the editor without sending until the next whole patch (`loadTone`); older than the VST3 work | Application | RQ-VST-037 |

Also known: notes ignore their position in the audio block (`KB-VST-notes-lag-investigation.md`); one test fails on macOS
(`ProjectOpeningTests.cpp`); line 291 of the user manual says that Xplorer is not based on VST. The manual gets a separate pass (owner).

Read as sound: lock-free exchanges with the audio thread, order of the locks, order of destruction, identifiers of the parameters, refusal of a bad state.
