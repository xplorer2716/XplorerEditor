# KB-MLT: Multi patch format of the Xpander

State on 2027-01-01. No requirement yet: this sheet prepares them. It corrects the structure of FACT-XSH-089, which is `ASSUMED`.

## Sources
- Two full backups of the Xpander of the owner, 2026-12-30, kept out of the repository, and 2027-01-01, FACT-BKP-001. Each holds 100 single and 100 multi patches.
- Owner's manual: FACT-OWM-144 to FACT-OWM-157, FACT-OWM-089. Structure in comments: FACT-XSH-089. Page numbers: FACT-MID-082.

## Message
`F0 10 02 01 01 <program> <116 bytes> F7`, 123 bytes. Each of the 58 values takes 2 bytes: bits 0 to 6, then bit 7.

## Fields
**Level**: `proven`: one change on the instrument moved these bytes only; `range`: the highest value of the 100 patches fits this field; `guess`: nothing but the place.

| Values | Field | Highest seen | Possible values to confirm | Level |
|---|---|---|---|---|
| 0-5 | Transpose, voices 1 to 6 | signed | -24 to +24 semitones | range |
| 6-11 | Volume | 63 | 0 to 63 | range |
| 12-17 | Pan | 7 | 0 LEFT, 1 LF2, 2 LF1, 3 MID, 4 RT1, 5 RT2, 6 RIGHT, 7 OFF (individual output?) | range |
| 18 | Vibrato speed | 63 | 0 to 63 | range |
| 19 | Vibrato lag | 1 | 0 off, 1 on | range |
| 20 | Vibrato wave | 7 | 0 TRIANGLE, 1 UP SAW, 2 DOWN SAW, 3 SQUARE, 4 RANDOM, 5 NOISE | range |
| 21 | Vibrato amplitude | 63 | 0 to 63 | range |
| 22, 23 | Source for the speed, for the amplitude | 3 | 0 OFF, 1 LEV2, 2 PED2 | range |
| 24, 25 | Amount for the speed, for the amplitude | 63 | 0 to 63. Signed in FACT-XSH-089, never negative in the backups | range |
| 26-31 | CV/MIDI, voices 1 to 6 | 31 | 25 choices: zones 1-3, CV 1-6, MIDI 1-16. Order unknown | range |
| 32-34 | Input, zones 1 to 3 | 31 | 17 choices: 0 to 15 for channels 1 to 16, 16 OMNI | range |
| 35-40 | Limits, zones 1 to 3 | 127 | 0 to 127. Low then high of each zone, or the three lows then the three highs | range |
| 41-43 | Mode, zones 1 to 3 | 7 | 0 ROTATE, 1 REASSIGN, 2 RESET, 3 UNI-LOW, 4 UNI-HIGH, 5 UNI-LAST | range |
| 44-49 | Single patch, voices 1 to 6 | 127 | 0 to 99 | guess |
| 50-57 | Name, 8 characters | 95 | ASCII 32 to 95 | proven |

The lists of choices come from FACT-XSH-089 and the enumerations beside it: their order is not checked.

## Differences with FACT-XSH-089
- `detune[6]` has no place: the vibrato follows the pan at once. Page 106 "Detune" (FACT-MID-146) is then to be explained, perhaps the Matrix-12.
- The name is there, and six values before it that the structure does not have.

## Limit of the backups
99 of the 100 patches are the same in both backups, and hold values no setting gives (single patch 127, unreadable names): very probably memory never programmed.
They show the width of each field, not its meaning. In multi 00, renamed `AAAAAAAA` by the owner, only the 8 characters of the name differ.

## Next test: one patch where every value differs
To set on the Xpander, to store in M01, then a full backup.

| Page | Voices 1 to 6, or zones 1 to 3 | Values expected |
|---|---|---|
| Single patches | 21, 22, 23, 24, 25, 26 | 44-49: the same |
| VOLUME | 11, 12, 13, 14, 15, 16 | 6-11: the same |
| PAN | LEFT, LF2, LF1, MID, RT1, RT2 | 12-17: 0 to 5 |
| TRANSPOSE | +1, +2, +3, -1, -2, -3 | 0-5: 1, 2, 3, 255, 254, 253 |
| VIB | speed 41, lag on, square, amp 42 | 18-21: 41, 1, 3, 42 |
| VIB page 2 | speed by LEV2 at 20, amp by PED2 at 30 | 22-25: 1, 2, 20, 30 |
| CV/MIDI | zone 1, zone 3, CV 1, CV 6, MIDI 1, MIDI 16 | 26-31: gives the order |
| ZONES input | channel 2, channel 5, OMNI | 32-34: 1, 4, 16 |
| ZONES limits | 30-40, 50-60, 70-80 | 35-40: gives the order |
| ZONES mode | ROTATE, REASSIGN, UNI-HIGH | 41-43: 0, 1, 4 |
| Name | `ABCDEFGH` | 50-57: 65 to 72 |

A second patch then gives the rest: pan RIGHT and individual output, the other waves, the modes RESET, UNI-LOW and UNI-LAST.

## Open questions
1. What does the screen of the Xpander show for M01 to M03? Read here: `+_#8+)K@`, `0,B0T^QF`, `#U_7L:_J`.
2. What does the Xpander do with a value out of range, such as single patch 127?
3. Is a multi patch sent by the editor taken as it is, and does the edit buffer differ from the stored patch?
4. RQ-CTL-026 makes the program ignore the multi patches: to be replaced when the edition is specified.
