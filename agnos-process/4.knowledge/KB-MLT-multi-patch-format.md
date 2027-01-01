---
type: entity
synth: Xpander
sources: FACT-MSR-040, FACT-MSR-047, FACT-BKP-001, FACT-XSH-089, FACT-OWM-144 to FACT-OWM-157
updated: 2027-01-01
---
# KB-MLT: Multi patch format of the Xpander

Dump of one multi patch of the **Xpander**. For the Matrix-12, see [its differences](KB-MLT-matrix-12-differences.md). The measures (FACT-MSR-040)
settle the structure of FACT-XSH-089, which is `ASSUMED` and wrong on two points below.

## Message
`F0 10 02 01 01 <program> <116 bytes> F7`, 123 bytes. Each of the 58 values takes 2 bytes: bits 0 to 6, then bit 7.

## Fields
**Level**: `measured`: set on the panel and read in the dump; `partly`: the place is sure, some choices are deduced from FACT-XSH-089; `deduced`: place and choices deduced.

| Values | Field | Values possible | Level |
|---|---|---|---|
| 0-5 | Transpose, voices 1 to 6 | -24 to +24, signed 8 bits | measured |
| 6-11 | Volume | 0 to 63 | measured |
| 12-17 | Pan | 0 LEFT, 1 LF2, 2 LF1, 3 MID, 4 RT1, 5 RT2, then 6 RIGHT, 7 individual output | measured 0 to 5, deduced 6 and 7 |
| 18 | Vibrato speed | 0 to 63 | measured |
| 19 | Vibrato lag | 0 off, 1 on | measured |
| 20 | Vibrato wave | 0 TRIANGLE, 1 UP SAW, 2 DOWN SAW, 3 SQUARE, 4 RANDOM, 5 NOISE | partly: 3 measured |
| 21 | Vibrato amplitude | 0 to 63 | measured |
| 22, 23 | Source for the speed, for the amplitude | 0 OFF, 1 LEV2, 2 PED2 | measured 1 and 2 |
| 24, 25 | Amount for the speed, for the amplitude | 0 to 63, no sign seen | measured |
| 26-31 | CV/MIDI, voices 1 to 6 | 0-2 zones 1-3, 3-8 CV 1-6, 9-24 MIDI channels 1-16 (`CH` on the screen) | measured |
| 32-34 | Input, zones 1 to 3 | 0-15 channels 1-16, 16 OMNI | measured |
| 35-40 | Limits: low then high, zone after zone | 0 to 127 | measured |
| 41-43 | Mode, zones 1 to 3 | 0 ROTATE, 1 REASSIGN, 2 RESET, 3 UNI-LOW, 4 UNI-HIGH, 5 UNI-LAST | **deduced** |
| 44-49 | Single patch, voices 1 to 6 | 0 to 99 | measured |
| 50-57 | Name, 8 characters | ASCII 32 to 95 | measured |

## Differences with FACT-XSH-089
- `detune[6]` has no place: the vibrato follows the pan at once. Page 106 "Detune" (FACT-MID-146) stays unexplained.
- The single patches and the name are there; the structure does not have them.

## Left to prove
The zone modes first, then pan 6 and 7 and the other waves: second patch of the [witness page](KB-MLT-witness-patch.md).

## Patches never programmed
Most of the 100 multi patches of FACT-BKP-001 hold values no setting gives (single patch 127, unreadable names). A program must accept such a patch without failing.
