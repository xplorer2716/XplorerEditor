---
type: procedure
synth: Xpander
sources: FACT-OWM-089, FACT-OWM-144 to FACT-OWM-157, FACT-XSH-089, FACT-MSR-040 to FACT-MSR-046
updated: 2027-01-01
---
# KB-MLT: Witness patch and capture

One multi patch where every value differs, set while the messages are recorded (RQ-TST-010, TASK-MLT-007). It gives the
[messages](KB-MLT-multi-messages.md) and proves the [format](KB-MLT-multi-patch-format.md) at the same time.

## Capture
1. Xpander on, SYSTEMX enabled, its MIDI output connected to the computer. Xplorer closed: it would hold the port.
2. `python juce/tools/capture_midi/capture_midi.py ports`, then
   `python juce/tools/capture_midi/capture_midi.py capture --input "<port>" --output <file>.txt`. It sends nothing.
3. Press MULTI, choose the multi patch, then set the pages below, one control at a time, from left to right.
4. If a value is already right, move it away and back: no movement, no message.
5. **Only if a PATCH EDIT button was pressed**: press MULTI once, to leave the voice. Otherwise STORE replaces a single patch (FACT-MSR-045).
   Without a voice selected, do not press it: it compares with the stored patch, the number flashes, and STORE is refused (FACT-OWM-087, FACT-OWM-216).
   If the number flashes, press MULTI again.
6. **Hold** STORE and type the two digits of the multi patch (FACT-OWM-088).
7. Ctrl+C, then full backup with Xplorer.

The multi patch chosen is overwritten: the former content of the memory is in FACT-BKP-001.

## Values
| Page | Voices 1 to 6, or zones 1 to 3 | Values expected in the dump |
|---|---|---|
| VOLUME | 11, 12, 13, 14, 15, 16 | 6-11: the same |
| PAN | LEFT, LF2, LF1, MID, RT1, RT2 | 12-17: 0 to 5 |
| TRANSPOSE | +1, +2, +3, -1, -2, -3 | 0-5: 1, 2, 3, 255, 254, 253 |
| VIB | speed 41, lag on, square, amp 42 | 18-21: 41, 1, 3, 42 |
| VIB page 2 | speed by LEV2 at 20, amp by PED2 at 30 | 22-25: 1, 2, 20, 30 |
| CV/MIDI | zone 1, zone 3, CV 1, CV 6, CH 1, CH 16 | 26-31: gives the order |
| ZONES input | channel 2, channel 5, OMNI | 32-34: 1, 4, 16 |
| ZONES limits | 30-40, 50-60, 70-80 | 35-40: gives the order |
| ZONES mode | ROTATE, REASSIGN, UNI-HIGH | 41-43: 0, 1, 4 |
| Name | `ABCDEFGH` | 50-57: 65 to 72 |
| Single patches, **last** | PATCH EDIT 1 to 6, then 21, 22, 23, 24, 25, 26 | 44-49: the same |

## Results of 2027-01-01
All the values above read as expected, except three things set otherwise, which the capture explains:
- zone 1 input: not turned, left on channel 1, read 0;
- zone modes: page not opened, left at 0. proven by the second patch;
- voice 1: 1 instead of 21, after a STORE with this voice selected, which also replaced single patch 01 (FACT-MSR-045). The procedure told to press MULTI first in a note only: now a step.

Pan, CV/MIDI and vibrato read on the screen of M01 by the owner: as expected.

## Second patch, 2027-01-01
In M02: zone modes REASSIGN, RESET, UNI-LAST; pan RIGHT and DIR; wave NOISE; the order of the choices written down by the owner. All read as expected (FACT-MSR-053).
Both the + and - keys were pressed in each capture, in an order not noted: still open.
