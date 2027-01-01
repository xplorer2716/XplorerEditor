---
type: concept
synth: both
sources: FACT-MID-059 to FACT-MID-082, FACT-OWM-089, FACT-MSR-003 to FACT-MSR-008, FACT-MSR-040 to FACT-MSR-046, FACT-MSR-053, FACT-MSR-062 to FACT-MSR-075
updated: 2027-01-01
---
# KB-MLT: Messages of the multi mode

What the Xpander sends and what it accepts in multi mode is **measured**, except where said. One instrument, 100 ms between messages.
All begin with `F0 10 02` and end with `F7`, except the multi dump of the Matrix-12 (`F0 10 04`, FACT-MID-059).

| Bytes after the device | Meaning | Fact | In multi mode |
|---|---|---|---|
| `00 01 pp` | Request of multi patch `pp` | FACT-MID-068 | the stored patch, never the edits: FACT-MSR-063, FACT-MSR-064 |
| `01 01 pp <data>` | Dump of a multi patch, both ways; stored on reception | FACT-MID-060, FACT-MID-069 | stored as sent: FACT-MSR-063; effect on the sound being played: seen on a single patch only, FACT-MSR-004 |
| `02 00` / `02 01` | Request of the whole memory, Xpander / Matrix-12 | FACT-MID-070, FACT-MID-071 | Xpander measured: 100 multi dumps (FACT-MSR-005) |
| `04 <lo> <hi>` | Copy of the sound of the selected voice to others | FACT-MID-072 | - |
| `07 pp` | Store | FACT-MID-074 | the same message stores the multi, or **the single patch of the voice** if one is selected: measured, FACT-MSR-045 |
| `0A 00 <id> 00 <rot> <val>` | Edit on the current page | FACT-MID-075 | measured, FACT-MSR-042, FACT-MSR-043; accepted from outside, by movement or by value: FACT-MSR-065 |
| `0B <page> <subpage>` | Page selected | FACT-MID-076 | measured, FACT-MSR-041 |
| `0D 02 00` / `0D 01 00` | MULTI / SINGLE button | FACT-MID-078 | - |
| `0D 04 00` to `0D 00 01` | PATCH EDIT buttons 1 to 6, one bit each | FACT-MID-078 | a program change then gives a single patch to the voice, FACT-MSR-044; accepted from outside, FACT-MSR-067 |
| `0E <key>` | + and - keys | FACT-MID-079 | `04` is +, `08` is -: FACT-MSR-069, as the program does |

`<rot>` and `<val>`: 8 bits with sign, in two bytes, bits 0 to 6 first.

## Pages
| Page | Xpander | Fact |
|---|---|---|
| 89 | Name | FACT-MID-135 |
| 96, 97, 98 | Transpose, Pan, CV/MIDI | FACT-MID-136 to FACT-MID-138 |
| 99, 100, 101, 102 | Zone, its input, limits, mode | FACT-MID-139 to FACT-MID-142 |
| 103, 104 | Volume, VIB | FACT-MID-143, FACT-MID-144 |
| 105 | MISC, before Name; listed for the Matrix-12 only | FACT-MSR-041 |
| 106 | Detune: no place in the dump of the Xpander; a page of the Matrix-12 | FACT-MID-146, FACT-MTX-484 |

## Consequences for an editor, deduced
- A dump reads and writes the **memory**, not the edit buffer (FACT-MID-068, FACT-MID-069). Measured for a single patch: a dump alone
  replaces the program (FACT-MSR-003) and leaves the edit buffer (FACT-MSR-004). Live edition thus goes through the pages (`0B`, `0A`), then a store (`07`).
- Changing page then value too fast puts the value on the page before (FACT-MSR-007): the multi edition changes page often.
- **A knob gives only its movement** (FACT-MSR-042): to follow the panel, the editor must start from the right values and add the movements within the limits.
- **The value itself can be sent** for every multi setting (FACT-MSR-065): the editor need not know the former one. This is the simplest way.
- **The name is edited at the cursor of the Xpander** (FACT-MSR-066), whose place is unknown to the editor. A dump of the whole patch is surer for the name.
- **With the ECHO option on, each message sent comes back** (FACT-MSR-068); off, nothing does (FACT-MSR-072). Measured against FACT-MID-019, which excludes system
  exclusive from ECHO. The user manual of Xplorer asks to leave it off. The gestures of the panel, which Xplorer follows, need SYSTEMX (FACT-MID-019) and
  not ECHO (FACT-MSR-073).
- **Two values of single patch 00 are not read the same each time.** The page shown, given as the cause by FACT-MSR-071, is not proven and doubted by the owner: TASK-MLT-027.
- **A program change has two meanings**: a multi patch, or the single patch of the selected voice (FACT-MSR-044). The editor must follow the `0D` messages.
- **Danger, seen**: a store with a voice selected replaced a single patch and changed the voice of the multi (FACT-MSR-045). The editor must send MULTI before it stores, **but only if a voice is selected**.
- **The edits survive a change of mode** (FACT-MSR-074), not the same number typed again (FACT-MSR-075): on the way back to MULTI, the editor must select nothing.
- **A zone limit takes the other one along** (FACT-MSR-077): when the panel moves one, the editor must move both.
- **Delays**: 250 ms after a change of mode (FACT-MSR-085), 100 ms in the sequence of a voice (FACT-MSR-086), 50 ms between edits (FACT-MSR-087). Faster is not only wrong: it can change a stored single patch (FACT-MSR-088).
- **Comparison**: MULTI sent in multi mode on an edited patch compares it with the stored one; the Xpander then refuses a store and a change of patch
  (FACT-OWM-087, FACT-OWM-216, not tried by MIDI). The editor must thus know the mode, or go through SINGLE then MULTI, before any edit.
