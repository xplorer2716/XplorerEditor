---
type: concept
synth: both
sources: FACT-MID-059 to FACT-MID-082, FACT-OWM-089, FACT-MSR-003 to FACT-MSR-008
updated: 2027-01-01
---
# KB-MLT: Messages of the multi mode

**Almost nothing here is seen in multi mode yet**: documented by the MIDI specification, to check with the [capture](KB-MLT-witness-patch.md).
All begin with `F0 10 02` and end with `F7`, except the multi dump of the Matrix-12 (`F0 10 04`, FACT-MID-059).

| Bytes after the device | Meaning | Fact | To check in multi mode |
|---|---|---|---|
| `00 01 pp` | Request of multi patch `pp` | FACT-MID-068 | answer with the stored patch or the edited one |
| `01 01 pp <data>` | Dump of a multi patch, both ways; stored on reception | FACT-MID-060, FACT-MID-069 | that it is stored and that the sound does not change |
| `02 00` / `02 01` | Request of the whole memory, Xpander / Matrix-12 | FACT-MID-070, FACT-MID-071 | Xpander measured: 100 multi dumps (FACT-MSR-005) |
| `04 <lo> <hi>` | Copy of the sound of the selected voice to others | FACT-MID-072 | - |
| `07 pp` | Store | FACT-MID-074 | stores the multi, or **the single patch of the voice** if one is selected |
| `0A 00 <id> 00 <rot> <val>` | Edit on the current page | FACT-MID-075 | `id` and `val` of each multi page |
| `0B <page> <subpage>` | Page selected | FACT-MID-076 | number of the subpages |
| `0D 02 00` / `0D 01 00` | MULTI / SINGLE button | FACT-MID-078 | - |
| `0D 04 00` to `0D 00 01` | PATCH EDIT buttons 1 to 6, one bit each | FACT-MID-078 | message when the single patch of a voice changes |
| `0E <key>` | + and - keys | FACT-MID-079 | values of the two keys, see below |

`<rot>` and `<val>`: 8 bits with sign, in two bytes, bits 0 to 6 first.

## Pages
| Page | Xpander | Fact |
|---|---|---|
| 89 | Name | FACT-MID-135 |
| 96, 97, 98 | Transpose, Pan, CV/MIDI | FACT-MID-136 to FACT-MID-138 |
| 99, 100, 101, 102 | Zone, its input, limits, mode | FACT-MID-139 to FACT-MID-142 |
| 103, 104 | Volume, VIB | FACT-MID-143, FACT-MID-144 |
| 106 | Detune: no place in the dump, unexplained | FACT-MID-146 |

## Consequences for an editor, deduced
- A dump reads and writes the **memory**, not the edit buffer (FACT-MID-068, FACT-MID-069). Measured for a single patch: a dump alone
  replaces the program (FACT-MSR-003) and leaves the edit buffer (FACT-MSR-004). Live edition thus goes through the pages (`0B`, `0A`), then a store (`07`).
- Changing page then value too fast puts the value on the page before (FACT-MSR-007): the multi edition changes page often.
- The Xpander also sends a page edit without content (FACT-MSR-008): to ignore.
- **Danger**: the same store message writes a single patch when a voice is selected. The editor must know what is selected before it stores.

## Doubt on the + and - keys
The specification gives the format `0000 0xx0`, bit 3 for "+", bit 2 for "-". Counted from 1, this is `04` and `02`. The program takes `04` as up, which
agrees, and `08` as down, which the format does not allow (`isProgramChangeDownSysex`). The capture will settle it.
