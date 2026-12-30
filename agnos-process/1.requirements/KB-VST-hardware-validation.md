# Validation on a real Xpander

Results of the cases of RQ-TST-009 (TASK-VST-016). Program: `juce/tests/hardware/HardwareValidation.cpp`, built with
`XPL_BUILD_HARDWARE_VALIDATION=ON`, which uses the code of the plugin. Xpander of the owner, ESI M8U, transmit delay 20 ms.

## 2026-12-30, V1 to V6

Memory saved first: 100 single and 100 multi patches, complete. Nothing was written in the memory of the synthesizer.

| Case | Result | Measured |
|---|---|---|
| V1 plugin start | right | 0 message in 2 s |
| V2 application start | right | all notes off, program 99, page, request: as before; patch received, equal to the saved memory and to the editor |
| V3 cutoff from 20 to 60 in 1 s | right | 40 increments by the host, 40 by the knob, the same ones; shortest interval 20.2 ms |
| V4 hidden instances | right | page ENV 3 then 41, page LFO 2 then 23; other instances and page of the window unchanged |
| V5 matrix during automation | right | 40 random edits, 474 messages, shortest interval 20.3 ms; the messages sent rebuild the matrix of the editor |
| V6 commands | right | go to 41, next, previous, go to 0: each call returns in less than 0.1 ms, the command ends after 205 ms; each patch received equals the saved memory |

## 2026-12-30, V7, with the owner

| Point | Result | How |
|---|---|---|
| Notes of the host reach the synthesizer | right | two chords heard |
| Notes end when the output is closed | right | second chord ended, no note left; 8 notes started, 8 ended, before the closing |
| Pedal | **sent, not heard** | `B0 40 7F` then `B0 40 00` sent; the first chord, held 2 s more by the pedal alone, seemed as long as the second (3 to 4 s) |

The pedal leaves the plugin as from any keyboard. Whether this Xpander follows controller 64 depends on the instrument,
which was not checked: to try with a pedal on a MIDI keyboard. Two first trials gave no sound; its cause, on the side of the
synthesizer, was found by the owner.

## Limits

- V5 checks the messages that were sent, not the matrix of the synthesizer: V9 does it.
- V3 and V4 do not prove that the synthesizer applied the values: V9 does it too.
- The first run reported errors in V2 and V4. They came from the validation program, which did not expect the "all notes off" of the application and counted the messages before they were sent. It was corrected, and all the cases run again.

## Seen on the way

- The Xpander answers `F0 10 02 0A 00 F7` to parameter messages. The editor ignores it.
- "All notes off" goes on channel 2 when the settings say channel 1. Same code before the VST3 work: defect 9 of `KB-VST-transmit-queue-report.md`, not corrected.

## Left

The pedal of V7 on a keyboard; V8 to V11; the comparison of the whole memory.
