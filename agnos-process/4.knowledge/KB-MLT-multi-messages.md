---
type: concept
synth: both
sources: FACT-MID-059 to FACT-MID-082, FACT-OWM-089, FACT-MSR-003 to FACT-MSR-008, FACT-MSR-040 to FACT-MSR-046, FACT-MSR-053
updated: 2027-01-01
---
# KB-MLT: Messages of the multi mode

What the Xpander **sends** in multi mode is measured. What it **accepts** is only documented by the MIDI specification, to check (TASK-MLT-008).
All begin with `F0 10 02` and end with `F7`, except the multi dump of the Matrix-12 (`F0 10 04`, FACT-MID-059).

| Bytes after the device | Meaning | Fact | In multi mode |
|---|---|---|---|
| `00 01 pp` | Request of multi patch `pp` | FACT-MID-068 | to check: stored patch or edited one |
| `01 01 pp <data>` | Dump of a multi patch, both ways; stored on reception | FACT-MID-060, FACT-MID-069 | to check: that it is stored and that the sound does not change |
| `02 00` / `02 01` | Request of the whole memory, Xpander / Matrix-12 | FACT-MID-070, FACT-MID-071 | Xpander measured: 100 multi dumps (FACT-MSR-005) |
| `04 <lo> <hi>` | Copy of the sound of the selected voice to others | FACT-MID-072 | - |
| `07 pp` | Store | FACT-MID-074 | the same message stores the multi, or **the single patch of the voice** if one is selected: measured, FACT-MSR-045 |
| `0A 00 <id> 00 <rot> <val>` | Edit on the current page | FACT-MID-075 | measured, FACT-MSR-042, FACT-MSR-043; to check: accepted from outside |
| `0B <page> <subpage>` | Page selected | FACT-MID-076 | measured, FACT-MSR-041 |
| `0D 02 00` / `0D 01 00` | MULTI / SINGLE button | FACT-MID-078 | - |
| `0D 04 00` to `0D 00 01` | PATCH EDIT buttons 1 to 6, one bit each | FACT-MID-078 | measured; a program change then gives a single patch to the voice, FACT-MSR-044 |
| `0E <key>` | + and - keys | FACT-MID-079 | `04` and `08` seen, never alone (FACT-MSR-046): which key is which is to confirm; the program takes `04` as + |

`<rot>` and `<val>`: 8 bits with sign, in two bytes, bits 0 to 6 first.

## Pages
| Page | Xpander | Fact |
|---|---|---|
| 89 | Name | FACT-MID-135 |
| 96, 97, 98 | Transpose, Pan, CV/MIDI | FACT-MID-136 to FACT-MID-138 |
| 99, 100, 101, 102 | Zone, its input, limits, mode | FACT-MID-139 to FACT-MID-142 |
| 103, 104 | Volume, VIB | FACT-MID-143, FACT-MID-144 |
| 105 | MISC, before Name; listed for the Matrix-12 only | FACT-MSR-041 |
| 106 | Detune: no place in the dump, unexplained | FACT-MID-146 |

## Consequences for an editor, deduced
- A dump reads and writes the **memory**, not the edit buffer (FACT-MID-068, FACT-MID-069). Measured for a single patch: a dump alone
  replaces the program (FACT-MSR-003) and leaves the edit buffer (FACT-MSR-004). Live edition thus goes through the pages (`0B`, `0A`), then a store (`07`).
- Changing page then value too fast puts the value on the page before (FACT-MSR-007): the multi edition changes page often.
- **A knob gives only its movement** (FACT-MSR-042): to follow the panel, the editor must start from the right values and add the movements within the limits.
- **The buttons under the display carry the value itself**, seen for the volume: perhaps the way to set a value without knowing the former one.
- **A program change has two meanings**: a multi patch, or the single patch of the selected voice (FACT-MSR-044). The editor must follow the `0D` messages.
- The Xpander also sends a page edit without content (FACT-MSR-008): to ignore.
- **Danger, seen**: a store with a voice selected replaced a single patch and changed the voice of the multi (FACT-MSR-045). The editor must send MULTI before it stores, **but only if a voice is selected**.
- **Comparison**: MULTI sent in multi mode on an edited patch compares it with the stored one; the Xpander then refuses a store and a change of patch
  (FACT-OWM-087, FACT-OWM-216, not tried by MIDI). The editor must thus know the mode, or go through SINGLE then MULTI, before any edit.
