---
type: analysis
synth: both
sources: code of XplorerEditor, trials on a simulated synthesizer
updated: 2026-12-30
---
# Report: the SysEx transmit queue and host automation

Investigation of 2026-12-30 (TASK-VST-003), asked by the owner, who contested the first version of DEC-VST-007. Part of the
knowledge base `KB-VST-vst3-knowledge-base.md`.

## Conclusion

1. **The owner was right: the queue stays as it is.** The first proposal, one waiting value per parameter sent page by page, corrupts the modulation matrix. It is withdrawn.
2. **Decision of the owner: the values of the host go into this queue, like those of a knob.** The increments of a movement are kept and played, and the matrix commands keep their place.
3. **Accepted consequence: a delay when several curves play together**, since they give more values than the synthesizer takes. After 5 s of automation of 8 parameters, a matrix edit of the user reached the synthesizer 33 s later. One curve alone has no such delay.
4. **No SysEx delay is shortened.** In all the timing trials, no interval between two messages was under the delay chosen.

A table before the queue, read only when the queue is empty, was also studied. It removes the delay but drops increments as soon as several curves play together. **It is not kept.** Its measurements stay below, as a comparison.

## What the queue is for

- **Accept edits at once**: the window, or the host, never waits for the synthesizer.
- **Pace**: one message per delay, whatever the speed of the edits.
- **Keep everything, in order**: the increments of a movement are heard, and the image of the matrix stays right.

## Constraints given by the owner

- The Xpander cannot return the state of its modulation matrix. XplorerEditor keeps its own image of it, right only if each command arrives once and in order.
- SysEx messages need at least 20 ms between them on an Xpander, and may need 100 ms on a Matrix-12. Notes are not concerned.

## What the queue does today

At each tick, the sending thread adds a copy of each changed parameter to the queue, then sends **one** message, preceded by a page message and one more delay if the page differs (`AbstractControllerWorker.cpp`, `XpanderController::workerThreadProc()`).

Matrix edits take another way in: they are commands, put directly in the queue by `enqueueParameter()`, never by the scan. Adding a source gives four of them: add, sign, amount, quantize (`XpanderToneModulationMatrix.cpp`). The synthesizer numbers the sources of a destination itself and renumbers them after a deletion, so the number in a command only means something at its place in the sequence.

## Contradictory analysis

A second agent, asked to defend the queue, read the code without running it. Its findings on the first proposal:

| Objection | Verdict |
|---|---|
| A scan of the changed parameters never sees the matrix commands: they would no longer be sent | Holds |
| Merging by name mixes commands: two additions share the name `ADD_MOD_SRC` | Holds, reproduced below |
| After a deletion the numbers shift; a merged amount goes to another source | Holds, consistent with the trial below |
| Sign and amount are two ordered messages | Holds |
| Each intermediate value of a simple knob matters | Does not hold: the messages carry absolute values |

The agent recommended merging the simple values **inside** the queue. This is not kept: it drops increments and changes the component the matrix depends on.

## Measurements

Real `XpanderController` code of commit `8b6d515`, on a copy, with a simulated MIDI output. The mailbox was added to the sending loop of the copy. Sources: `juce/tools/prototypes/transmit_queue_bench/`.

### Two sources added by the user

| Design | Messages | Result |
|---|---:|---|
| Queue of today | 9 | right order |
| First proposal | 8 | **the first addition is lost** |
| Queue with table | 9 | same sequence as today |

### Matrix compared with a simulated Xpander

30 runs of 150 random edits per line, the same seeds for each design. The simulated synthesizer applies the commands, numbers and renumbers its sources; its final matrix is compared with the image of the editor.

| Design | Automation | Runs with a wrong matrix | Commands to a missing source | Deepest queue |
|---|---|---:|---:|---:|
| Queue of today | no | 0 / 30 | 0 | 26 |
| First proposal | no | **28 / 30** | 768 | 19 |
| Queue with table | no | 0 / 30 | 0 | 23 |
| Queue of today | yes | 0 / 30 | 0 | **2875** |
| First proposal | yes | **30 / 30** | 6090 | 70 |
| Queue with table | yes | 0 / 30 | 0 | 26 |

With automation: 4 simple parameters and 8 matrix amounts, changed every 4 ms during the edits.

### Automation for 5 seconds, new values every 10 ms

| Delay | Parameters | Design | Waiting at the end | Still sending after | Oldest value sent |
|---:|---:|---|---:|---:|---:|
| 20 ms | 1 | today | 0 | 0.0 s | 13 ms |
| 20 ms | 1 | with table | 0 | 0.0 s | 13 ms |
| 20 ms | 2 | today | 210 | 4.4 s | 4.4 s |
| 20 ms | 2 | with table | 0 | 0.0 s | 11 ms |
| 20 ms | 8 | today | **1057** | **33.8 s** | **33.5 s** |
| 20 ms | 8 | with table | 0 | 0.2 s | 22 ms |
| 100 ms | 2 | today | 48 | 5.0 s | 4.8 s |
| 100 ms | 2 | with table | 0 | 0.1 s | 93 ms |
| 100 ms | 8 | today | **237** | **37.1 s** | **35.9 s** |
| 100 ms | 8 | with table | 0 | 1.2 s | 101 ms |

The 8 parameters are on 4 pages. "Oldest value": time since the host had left the value sent. The final values were right in every case.

### Cutoff automated from 20 to 60 in one second

| Delay | Curves | Design | Values of the cutoff sent | Last one at |
|---:|---:|---|---|---:|
| 20 ms | 1 | today, and with table | the same 40 values | 0.98 s |
| 100 ms | 1 | today | 20 28 32 36 40 44 48 53 57 60 | 1.01 s |
| 100 ms | 1 | with table | 20 28 32 36 40 44 48 52 57 60 | 1.01 s |
| 20 ms | 8 | today | 28 values | 7.38 s |
| 20 ms | 8 | with table | 20 30 40 51 60 | 1.04 s |
| 100 ms | 8 | today | 20 28 36 40 49 53 60 | 6.66 s |
| 100 ms | 8 | with table | **20 60** | 1.31 s |

The last line shows why the table is not kept.

### Matrix edit of the user during automation

One source added after 5 s of automation of 8 parameters; time until its four commands are sent, in order.

| Delay | Today | With table |
|---:|---:|---:|
| 20 ms | 33.4 s | 0.1 s |
| 100 ms | 36.3 s | 0.6 s |

### Longest time without a new value, with table

8 parameters on 4 pages, with a curve that never gives the same value twice in a row to one parameter. The limit is N + P + 2 delays, for N parameters on P pages.

| Delay | Measured | Limit (8 + 4 + 2 delays) |
|---:|---:|---:|
| 20 ms | 257 ms | 280 ms |
| 100 ms | 1214 ms | 1400 ms |

A first trial gave 508 ms at 20 ms: its curve came back to the value already sent, so nothing had to be sent.

## From the host to the queue

The host gives its values on its audio thread, where nothing may lock or allocate memory; `setParameter()` and the queue do both. The value is therefore left in a slot, one per parameter, and the sending thread takes **all the changed slots at each tick** to put them in the queue. This drops nothing more than today: for a knob too, the scan reads the value once per tick. A matrix amount goes through `changeModulationSourceAmount()`, so its sign and amount commands enter the queue together, with the number of the source at that moment.

## The waits of 100 ms

These waits (`DELAY_BETWEEN_MESSAGES`) are limits of the synthesizer and stay. The only question is **which thread waits**: today it is the message thread, which in a plugin is that of the host, whose window freezes. RQ-VST-025 moves the wait, not its length. The order between these commands and the queue must be kept, with the same proof as here: done in TASK-VST-006: the plugin sends the same messages as the application, in the same order (`SessionCommandTests.cpp`).

## Condition to respect

The matrix image has no lock. In the trials, the edits of the user and the automated amounts took turns under one lock, added by the bench. The plugin must do the same, or a sequence could be cut in two (DEC-VST-005).

## Potential defects of the application

Read in the code, **not reproduced**. **Listed only**: the owner decided on 2026-12-30 that the VST3 work does not correct them. Add here those found later.

1. **Page changed at the wrong moment**: the sending thread selects a page then waits; if the user clicks another page during this wait, the parameter goes to the wrong page (`sendPageUpdate()`, `workerThreadProc()`). Automation makes this more likely in the plugin.
2. **Old values after a panel edit**: a knob turned on the synthesizer updates the model, but older values still in the queue leave afterwards.
3. **Program change with a full queue**: the queue is not emptied, so old edits can reach the new program until its dump arrives.
4. **Several controllers mapped to parameters, in the application**: same delay as in the table above.
5. **Edits lost by a restart**: the changed flag is cleared when a value enters the queue, and `stop()` empties the queue; values waiting when a bank is requested are not sent again (`getSingleTonesFromSynth()`).
6. **Negative matrix amount**: between `setValue()` and `setChanged(false)` in `changeModulationSourceAmount()`, the sending thread could queue the signed value, which is not a valid SysEx byte.
7. **Two threads that restart the sending**: a patch received from the synthesizer stops and starts the sending thread from the MIDI input thread, while a command may do the same from its own (`synthInputDeviceSysExMessageReceived()`, `loadTone()`).
8. **An output that cannot be given up**: choosing no output in the settings keeps the former one open (`setSynthOutputDevice()` returns on an empty name). The plugin closes its ports first.
9. **"All notes off" on the next channel**: with channel 1 in the settings, it is sent on channel 2 (`B1 7B 00`, seen on the real Xpander). `sendAllNotesOffToSynthOutput()` takes the channel of the settings, which counts from 1, for that of the message, which counts from 0. Its comment says that the reference does so.

## Limits of the evidence

- The synthesizer is simulated from what the code expects of it; no real Xpander nor Matrix-12 was used.
- 30 runs per case, on one Windows computer.
- The effect of skipped intermediate values on the ear, at 100 ms, was not judged.
