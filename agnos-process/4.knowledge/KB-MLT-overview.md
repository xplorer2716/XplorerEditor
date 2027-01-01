---
type: overview
synth: both
sources: pages KB-MLT
updated: 2027-01-01
---
# KB-MLT: Multi mode, overview

A multi patch gives each voice its single patch, transpose, volume, pan and control source, and holds one vibrato and the zones (FACT-OWM-144
to FACT-OWM-156). It does not hold the sounds.

## Pages
- [Format of the dump, Xpander](KB-MLT-multi-patch-format.md)
- [Messages of the multi mode](KB-MLT-multi-messages.md)
- [Differences of the Matrix-12](KB-MLT-matrix-12-differences.md)
- [Witness patch and capture](KB-MLT-witness-patch.md)

## Constraints given by the owner, 2027-01-01
- First know the MIDI messages, then specify the edition.
- All the tests run on an **Xpander**. The Matrix-12 may differ and cannot be checked: the program must tell them apart by the synth type of the settings.

## Open questions
Questions 3 to 6 are for the check program, `juce/tools/capture_midi/check_multi.py` (RQ-TST-011, TASK-MLT-008).
1. What does the screen of the Xpander show for M01 to M03? Read in the backup: `+_#8+)K@`, `0,B0T^QF`, `#U_7L:_J`.
2. What does the Xpander do with a value out of range, such as single patch 127?
3. Is a multi patch sent by the editor taken as it is? A bank with 100 of them leaves the memory equal, but it held the same ones (FACT-MSR-006).
4. Does a request return the edits not stored? Expected: no.
5. Does the Xpander accept a value sent with the buttons `08` to `0D` on every multi page?
6. Which of `0E 04` and `0E 08` is the + key?
7. RQ-CTL-026 makes the program ignore the multi patches: to be replaced when the edition is specified.
