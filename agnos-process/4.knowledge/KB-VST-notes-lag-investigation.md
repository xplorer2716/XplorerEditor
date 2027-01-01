---
type: analysis
synth: Xpander
sources: code of XplorerEditor, measures on the Xpander of the owner
updated: 2026-12-31
---
# KB-VST: Notes lag while a knob moves

Related: RQ-VST-007, RQ-VST-016, RQ-VST-023, RQ-VST-024, ADR-VST-001. **Status: closed by the owner on 2026-12-31. First lag not reproduced, cause not established, no fix made.**

## Problem

Reported by the owner, on a real computer (not the virtual machine), with a real Xpander:

- In the plugin, notes played by the host lag, very clearly, while a knob of the plugin window moves. SysEx delay of the plugin: 30 ms.
- Without knob movement, no lag is heard.
- It does not happen with the standalone application. **Not recorded: the SysEx delay of the application, and the path of the notes in that trial**
  (host straight to the MIDI port, automation input of the application, or keyboard).
- The owner has not noticed it in SuperJX, a plugin with a similar structure for another synthesizer.

## Measure of 2026-12-31, real computer, FL Studio

A build of the plugin with time stamps. Arpeggiator of FL Studio: about 10 s still, a pause, then about 14 s moving the VCF cutoff (from 35.2 s, slowly at first).
The owner heard the lag clearly during the movement. File: `Xplorer-measure.csv` (`kind;at_ms;length_ms;value`).

| | Still (20.0-29.5 s) | Moving (41.0-49.3 s) |
|---|---|---|
| Note, from `processBlock` to the call of the driver: median / 95 % / longest | 1.1 / 1.9 / 2.1 ms | 1.1 / 1.9 / 3.0 ms |
| Longest call of the driver for a note | 0.2 ms | 0.4 ms |
| Longest gap between two steps of the arpeggio | 129 ms | 130 ms |
| Order of the notes kept | yes | yes |
| SysEx | none | 187, median gap 30.9 ms, driver call 0.33 ms at most |
| Value given to the host | none | 0.06 ms at most |

Limits of this measure:
- It stops when `midiOutShortMsg` / `midiOutLongMsg` returns. It sees neither the driver queue, nor the cable, nor the synthesizer.
- It holds the first data byte only: no status, velocity, channel, nor SysEx content.
- `processBlock` ignores the position of a note in the block: the time measured starts at the call of the block, not at the musical time.

## Hypotheses examined

| Hypothesis | Evidence | State |
|---|---|---|
| Call to the host blocks the notes (JUCE `listenerLock`) | 0.06 ms at most | Refuted |
| 30 reports per second to the host load it | Blocks and notes arrive as regularly as when still | Refuted for the times measured |
| Note waits in the plugin | 3 ms at most | Refuted |
| Host gives the values back, which doubles the SysEx | 228 SysEx for 206 values, no backlog after the movement (2 ms). The worker sends one message for each delay at most, so counts alone cannot exclude it | **Not excluded**, content not recorded; step 6 |
| Finer Windows timer in a host makes SysEx faster | Wait of 30 ms: 30.9 ms with the 1 ms timer, 31.9 ms without; JUCE asks for 1 ms in both products | Refuted at 30 ms |
| Position of the note in the block ignored | About 12 ms of irregularity, still as well as moving; not audible as a lag (owner) | Real defect, not the cause |
| SysEx delay differs between the two products | The application of the owner is at 30 ms too | Refuted |
| Driver, or notes and SysEx sent on one handle by two threads | Seen only up to the return of the call | **Open** |
| Synthesizer busy with SysEx | A frame lasts 3.8 ms on the cable; nothing measured inside the synthesizer. V9 (`KB-VST-hardware-validation.md`): pages wrong at 20 and 30 ms, right from 50 ms | **Open** |
| Sound heard as late: editor not synchronized, first touch sets the cutoff near 0 | Values given to the host start at 1, 2, 1, 2, 3, and take 7 s to reach 43. The plugin does not read the patch of the synthesizer at start, the application does (`Session::start`) | **Open** |
| Notes follow another path in the trial of the application | Not recorded | **Open** |

## Earlier trial, virtual machine, no host

Real Xpander, delay 30 ms, 100 notes each: 1 ms median in the plugin, still or moving. Lag not reproduced, nobody listened for it.

## Facts of the code

- Plugin: `Processor::processBlock` -> `HostPlaying` (own thread, 1 ms polling) -> `XpanderController::playFromHost` -> `sendToSynthOutput`.
- Application: notes of the automation input -> `AbstractController::automationInputDeviceChannelMessageReceived` -> `sendToSynthOutput`, on the MIDI input thread.
- Both: SysEx from the worker thread, `workerThreadProc`, one message for each delay, same queue. The plugin adds the tick handler `applyHostChanges`.
- One WinMM output handle (JUCE 8.0.9), used by two threads without a common lock: always in the plugin; in the application only if the notes
  enter by its automation input. A host that plays the port directly has its own handle.
- The plugin ignores the SysEx delay of the application: `ProjectSettingsService` replaces the MIDI settings by the defaults (30 ms).

## Contradictory analysis, 2026-12-31

A second agent computed the figures again and compared the output paths. It confirms that the notes of this run reach the driver on time, none
missing nor doubled. Its corrections are included above. SuperJX is weak evidence: other synthesizer, no test, one sending thread.

## Procedure

Rules: same project, notes and sound for all steps. One change for each step, the rest as in step 1. Nothing is stored in the synthesizer.
Nothing is fixed before one single variable makes the lag come and go, twice each way. The SysEx queue and the application stay as they are.

| Step | Who | Action | Lag, or difference, found | None found |
|---|---|---|---|---|
| 0 | Owner | Read the SysEx delay of the application; say how the notes reached the synthesizer in its trial | - | - |
| 1 | Owner | Plugin, 30 ms, **synchronize first**, then arpeggio and cutoff | Not the unsynchronized editor: step 2 | Unsynchronized editor: repeat without and with, then specification |
| 2 | Owner | As step 1, **delay 100 ms** | Not the density of SysEx: step 3 | Density of SysEx: step 3 tells if the application has it too |
| 3 | Owner | **Application** at 30 ms, synchronized, same arpeggio, by the same note path as in its first trial | Not specific to the plugin: the difference was the delay | Specific to the plugin: step 4 |
| 4 | Owner, then developer | Record the sound of the synthesizer, still then moving, in both products; measure the starts of the notes | Late starts: size of the lag known, step 5 | Regular starts: change of sound, not of time |
| 5 | Owner, measuring build | Cable from an output to an input of the interface, time of arrival of each message | Late on the cable: driver or shared handle; trial build with one sending thread, queue untouched | Regular on the cable: synthesizer; time its answers at 30, 50 and 100 ms |
| 6 | Developer, any time | Virtual port, same scripted movement in both products, compare bytes and order only | Any difference is the first suspect | Only time, delay and starting state remain |

## Results

| Step | Date | Result |
|---|---|---|
| 0 | 2026-12-31 | Application at 30 ms, as the plugin |
| 1 | 2026-12-31 | FL Studio, knob by the mouse: the first lag does not come back. At 240 BPM, some lag can occur after about a quarter of the travel: what counts is the travel in a given time, not the position of the knob (owner) |
| 2, 3 | 2026-12-31 | Replaced by the automatic sequence below: no lag heard at 30 nor at 100 ms, in the application nor in the plugin |

## Automatic sequence, 2026-12-31, real computer, real Xpander

A build of both products plays the same notes (every 125 ms) and moves a knob by itself: 6 cases of 8 s. The plugin ran in FL Studio.
**The owner heard no lag in either product.**

| Case | Application: longest wait of a note; SysEx; answers of the Xpander (median / longest) | Plugin: the same |
|---|---|---|
| still, 30 ms | 0.5 ms; 0; - | 2.3 ms; 0; - |
| cutoff 40-120, 30 ms | 0.3 ms; 258; 219 (19.7 / 58 ms) | 3.2 ms; 259; 221 (20.2 / 69 ms) |
| LFO 5 speed, 30 ms | 0.2 ms; 259; 258 (19.7 / 35 ms) | 2.3 ms; 255; 252 (17.9 / 33 ms) |
| still, 100 ms | 0.3 ms; 0; - | 3.2 ms; 0; - |
| cutoff 40-120, 100 ms | 0.4 ms; 80; 79 (14.7 / 25 ms) | 3.2 ms; 80; 79 (15.0 / 22 ms) |
| LFO 5 speed, 100 ms | 0.3 ms; 80; 79 (13.6 / 26 ms) | 2.3 ms; 80; 79 (14.2 / 26 ms) |

- Both products send the same kinds of messages at the same pace, and the Xpander answers both in the same way.
- About 15 % of the cutoff messages at 30 ms get no answer of their own, in both products: the Xpander is near its limit there.
- **Difference found: the cutoff of the editor was 127 in the application, which had read the patch, and 0 in the plugin, which had not.**
- Not covered by the sequence, and present when the lag was heard: a knob moved by the mouse from the value of the editor (0, then up slowly),
  and notes played by FL Studio. In that run the notes reached the driver on time.

## Decision of the owner, 2026-12-31

Xplorer is an editor, without guarantee of real time. A player who needs it programs a modulation input of the synthesizer, as it is designed for.
The limit is told in the user manual, "Moving a knob while notes are playing". The lag at 240 BPM was not measured, nor compared with the application.
The travel in a given time sets the number of SysEx: in the measure of FL Studio, about 7 each second in the slow part, 27 in the fast one; a delay of
30 ms allows 32 at most. For one knob the queue does not grow: one value is taken for each delay, and the last SysEx left 2 ms after the end.
It can grow with several parameters at once, or with the modulation matrix, whose increments are all kept.
If the first lag comes back: note the program played, the tempo and what else runs, then measure again.
