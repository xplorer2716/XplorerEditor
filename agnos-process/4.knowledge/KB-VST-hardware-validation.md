---
type: analysis
synth: Xpander
sources: FACT-MSR-002 to FACT-MSR-008, trials of TASK-VST-016
updated: 2027-01-01
---
# Validation on a real Xpander

What was measured on the instrument itself is in the facts FACT-MSR-002 to FACT-MSR-008. This page keeps the results of the plugin and their reading.

Results of the cases of RQ-TST-009 (TASK-VST-016). Program: `juce/tests/hardware/HardwareValidation.cpp`, built with
`XPL_BUILD_HARDWARE_VALIDATION=ON`, which uses the code of the plugin. Xpander of the owner, ESI M8U, transmit delay 20 ms.
**The computer is a virtual machine** (owner): the times are those of the calls of the program, not those of the MIDI cable.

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

## 2026-12-30, V8 to V11

| Case | Result | Measured |
|---|---|---|
| V8 project | right | sound, program and output back in the editor; 0 message sent |
| V9 at 20 ms | **wrong** | 4 parameters and the matrix of the synthesizer differ from the editor |
| V9 at 30 ms | **wrong** | 1 parameter and 3 matrix pages differ |
| V9 at 50 ms | right | all the parameters and the whole matrix equal; 351 messages |
| V9 at 100 ms | right | the same |
| V10 bank sent | right | 200 steps on the display, up to 200/200, in 30 s; then the patch again |
| V11 whole memory | right | 0 byte of 52200 differs from the first file, before V10 and after it |

Program 99 was put back after each V9, and read again: 0 byte differs.

### What fails under 50 ms, on this virtual machine: the change of page

The values that went wrong were applied on the **page selected before**, to the parameter with the same button number (FACT-MSR-007):

| Sent | Found on the synthesizer | Same button |
|---|---|---|
| ENV 3 attack | VCF resonance 27 | 09 |
| LFO 2 speed 30 | ENV 3 delay 30 | 08 |

The messages sent were right (V5, and the same check inside V9), so the order of the queue is not the cause: this Xpander did
not follow a page selected 20 or 30 ms before the value, as the program measures it. V3, on one page only, could not show it.

**Probable cause, given by the owner: the virtual machine**, whose USB can group messages that the program has spaced. This was not
measured. It says nothing against a delay of 20 or 30 ms on a real computer: the default delay does not change. To close the
point, run V9 at 20 and 30 ms from a computer that is not virtual.

The trials used 5 automated values on 4 pages and random matrix edits, thus a change of page for almost each value. One run was
made for each delay.

### A dump writes the memory of the synthesizer

FACT-MSR-003. Consequences:

- sending the sound of a project when it opens would **overwrite a program**: RQ-VST-011 now reads it, compares and asks;
- "load a patch" in the application writes the program too, as before the VST3 work.

## 2026-12-30, V12, a project that opens (delay 50 ms)

| Project | Result | Measured |
|---|---|---|
| Same sound as program 41 | right | 4 messages sent, none of them a patch; program 41 received, equal to the saved memory; no question |
| Another cutoff | right | the same messages; one question; the editor keeps the sound of the project |

## 2026-12-31, V13, notes while knobs move

Reported by the owner, plugin in a host on a real computer: notes shift when knobs move. **Not reproduced and not explained yet.**
On the virtual machine, without a host, real port, delay 30 ms, 100 notes each time:

| Knobs | Wait in the plugin, median / 9 of 10 / longest | Time in the driver, the same |
|---|---|---|
| still | 1.0 / 2.0 / 15.7 ms | 0.4 / 0.7 / 1.4 ms |
| cutoff moves | 1.1 / 2.0 / 4.6 ms | 0.3 / 0.8 / 1.4 ms |
| cutoff and ENV 1 attack move | 1.1 / 2.0 / 7.5 ms | 0.4 / 0.7 / 1.5 ms |

So the plugin itself does not hold the notes there. Not covered: the time in the host before the plugin, the MIDI cable, and the
synthesizer. The plugin starts with a SysEx delay of 30 ms, whatever the application of the user has.

## Limits

- One instrument, one MIDI interface, one run of V9 for each delay.
- V9 stores what the synthesizer plays, without a dump of the editor, which would have hidden the lost values.
- The first run of the program reported errors of its own in V2, V4 and V8, and did not put program 99 back: a store command sent
  after the dump wrote the sound being played. Program 99 was repaired from the saved file, and the program corrected.

## Seen on the way

- The editor ignores the short message of FACT-MSR-008.
- "All notes off" goes on channel 2 when the settings say channel 1. Same code before the VST3 work: defect 9 of `KB-VST-transmit-queue-report.md`, not corrected.

## Left

- The pedal of V7, on a keyboard.
- V9 at 20 and 30 ms on a computer that is not virtual.
- V12 with the answers of the user: on a simulated synthesizer only, since one of them overwrites a program.
