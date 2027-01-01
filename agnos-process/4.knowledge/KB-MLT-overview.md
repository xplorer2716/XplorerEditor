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
- Two tabs at the bottom of the window, SINGLE and MULTI.
- The tab and the mode of the Xpander stay the same, both ways: a tab chosen changes the mode, MULTI or SINGLE pressed on the panel changes the tab.
- VST3 plugin: later, the application first.
- Examples of screens given: GForce and Arturia plugins that **simulate** a Matrix-12, not editors; M12-Filter is the filter of the Arturia one sold as an effect. References for the look only.
- First version: choose the single patch of each voice, without editing its sound.
- On a Matrix-12, the MULTI tab is disabled at first; its layout is prepared for 12 voices and 6 zones.
- Default multi patch number in the settings; renaming as for a single patch; multi patch files later.
- The manual of the Matrix-12 is being converted by the owner in a separate repository.

## Proposed, not decided
- A single patch is shared by all the multi patches that use it.
- Store a multi patch by its whole dump (FACT-MSR-063) and not by the store message, which writes a single patch when a voice is selected (FACT-MSR-045).

## State
The dump of the Xpander and its messages in multi mode, both ways, are measured (FACT-MSR-040 to FACT-MSR-075). The edition is specified for the Xpander: RQ-MLT-001 to RQ-MLT-020.

## Open questions
1. What does the Xpander do with a value out of range, such as single patch 127? Most patches never programmed hold some.
2. Does a multi dump change the sound being played? Seen on a single patch only: no (FACT-MSR-004).
3. Can the cursor of the name be moved from outside?
4. Which delay is enough? Only 100 ms was tried in multi mode; single mode: wrong at 20 and 30 ms on this virtual machine (FACT-MSR-007).
5. Does a program change **received by MIDI** to the number already selected load the patch again? On the keypad, yes (FACT-MSR-075).
6. Why do two values of single patch 00 change from one reading to another? TASK-MLT-027.
