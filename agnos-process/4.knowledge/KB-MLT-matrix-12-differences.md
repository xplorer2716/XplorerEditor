---
type: concept
synth: Matrix-12
sources: FACT-MID-016, FACT-MID-059, FACT-MID-070, FACT-MID-071, FACT-MID-081, FACT-MID-129 to FACT-MID-146, FACT-XSH-089, FACT-MSR-040, FACT-MSR-041
updated: 2027-01-01
---
# KB-MLT: Differences of the Matrix-12

**No Matrix-12 is available: nothing on this page can be checked by the project.** `documented`: MIDI specification; `assumed`: structure in
comments of FACT-XSH-089, not tested, and already wrong for the Xpander.

| Subject | Xpander | Matrix-12 | Level for the Matrix-12 |
|---|---|---|---|
| Device byte of a multi dump | `02` | `04`; `02` in every other message | documented, FACT-MID-059 |
| Request of the whole memory | `02 00` | `02 01` | documented, FACT-MID-070, FACT-MID-071 |
| Voices | 6 | 2 banks of 6, chosen by `10 00` or `10 01` | documented, FACT-MID-081 |
| Zones | 3, pages 99 to 102 | 6, pages 80 to 84; no page is listed for the sixth, perhaps 85 | documented, FACT-MID-016, FACT-MID-129 to FACT-MID-133 |
| Page of the name | 105 (MISC), then 89: measured, FACT-MSR-041 | 88 "Misc Name" and 105 "Name" | documented, FACT-MID-134, FACT-MID-145; 105 is thus not its own |
| Source of a voice | zones 1-3, CV 1-6, MIDI 1-16 | zones 1-6, MIDI 1-16, no CV | documented, FACT-MID-016 |
| Options of a zone | none | keyboard, MIDI in, MIDI out, voice rob, controllers | documented, FACT-MID-016 |
| Zones in the dump | by field: inputs, limits, modes | zone by zone | assumed |
| Size of the dump | 58 values, 123 bytes (dumps) | 106 values, 219 bytes | assumed, computed below |

## Supposed dump
`F0 10 04 01 01 <program> <212 bytes> F7`, two bytes per value as on the Xpander.

| Values | Field |
|---|---|
| 0-29 | Voices 1 to 6: transpose, volume, pan, detune, source, 6 values each |
| 30-59 | Voices 7 to 12, the same |
| 60-67 | Vibrato, in the order of the Xpander |
| 68-97 | Zones 1 to 6: channel, low limit, high limit, mode, options |
| 98-105 | Name |

Options of a zone, high bit to low: 3 unused bits, controllers, keyboard, voice rob, MIDI out, MIDI in. The order of the bits depends on the compiler: unknown.

**Doubt**: no place for the single patch of each voice, though a multi patch holds them. The structure of the Xpander has the same gap: its real
dump has no detune, and holds the six single patches before the name (FACT-MSR-040). On the Matrix-12 the detune may also be the single patches, or the size may be different.

## Proposal for the program, to specify
- Two descriptions of the format, chosen by the synth type of the settings. It exists: `synthTypeIsMatrix12`, used for the request of the whole memory and for the display.
- For the Matrix-12, refuse a dump whose device byte or size is not the one described. Send no multi patch to it while its format is not confirmed.
- To confirm it: the full backup of a user of a Matrix-12, with what the screen shows for one multi patch.
