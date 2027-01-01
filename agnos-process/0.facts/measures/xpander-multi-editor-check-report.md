# Check of the multi editor assumptions, 2027-01-01

Reports of `check_multi_editor.py` and `check_multi_mode_change.py` (RQ-TST-012) on the Xpander of the owner.

## First run, virtual machine
The memory was compared at the end only: single patch 97 differed by one value (place 74, 0 to 73), read the same 8 times after, then put back.

- Edit kept after SINGLE then MULTI by MIDI: right
- Entry by SINGLE, MULTI, program 99, from SINGLE: right
- Entry by SINGLE, MULTI, program 99, from MULTI: right
- Entry by SINGLE, MULTI, program 99, from MULTI with an edit: right
- Entry by SINGLE, MULTI, program 99, from voice 1 selected: right
- Back to MULTI from SINGLE, nothing selected: right
- Same number selected again by MIDI loads the stored patch: right
- Dump of 99, then 99 selected, puts the dump in the edited patch: right
- Zone limits 0 and 127: right
- Single patches of the 6 voices, 100 ms: right
- Single patches of the 6 voices, 100 ms: right
- Single patches of the 6 voices, 100 ms: right
- Single patches of the 6 voices, 50 ms: WRONG (place, wanted, found): [(0, 0, 255), (1, 0, 255), (2, 0, 255), (3, 0, 255), (4, 0, 255), (5, 0, 255), (6, 30, 63), (7, 30, 63), (8, 30, 63), (9, 30, 61), (10, 30, 0), (11, 30, 60), (12, 3, 0), (13, 3, 0), (14, 3, 0), (15, 3, 0), (16, 3, 0), (17, 3, 0), (18, 30, 0), (20, 2, 0), (21, 30, 0), (22, 1, 0), (23, 1, 0), (24, 30, 0), (25, 30, 0), (26, 5, 0), (27, 5, 31), (28, 5, 15), (29, 5, 31), (30, 5, 31), (31, 5, 31), (32, 5, 31), (33, 5, 31), (34, 5, 31), (35, 30, 127), (36, 60, 127), (37, 30, 127), (38, 60, 0), (39, 30, 0), (40, 60, 120), (41, 2, 0), (42, 2, 0), (43, 2, 0), (44, 71, 0), (45, 72, 0), (50, 84, 75), (51, 69, 41), (52, 83, 42), (53, 84, 80), (54, 32, 39), (55, 48, 94), (56, 48, 32), (57, 56, 94)]
- Single patches of the 6 voices, 50 ms: WRONG (place, wanted, found): [(44, 71, 10)]
- Single patches of the 6 voices, 50 ms: WRONG (place, wanted, found): [(44, 71, 10)]
- 100 edits, page changed each time, 100 ms: right
- 100 edits, page changed each time, 50 ms: right
- 100 edits, page changed each time, 30 ms: WRONG (place, wanted, found): [(4, 0, 12), (6, 31, 30), (7, 29, 30), (8, 32, 5), (10, 30, 40), (11, 30, 20), (12, 4, 3), (13, 2, 3), (14, 3, 2), (16, 3, 6), (17, 3, 0), (22, 1, 2), (23, 1, 2), (24, 30, 5), (34, 5, 16), (37, 30, 32)]
- Edited single patch left in comparison after SINGLE, MULTI, SINGLE: n
- Memory at the end: DIFFERENT for S97

## Second run, Windows 10 computer, not virtual
- Edit kept after SINGLE then MULTI by MIDI: WRONG (place, wanted, found): [(6, 51, 30)]
- Memory after the change of mode: equal to the saved one
- Entry by SINGLE, MULTI, program 99, from SINGLE: WRONG (place, wanted, found): [(6, 51, 30)]
- Entry by SINGLE, MULTI, program 99, from MULTI: right
- Entry by SINGLE, MULTI, program 99, from MULTI with an edit: WRONG (place, wanted, found): [(6, 51, 30)]
- Entry by SINGLE, MULTI, program 99, from voice 1 selected: WRONG (place, wanted, found): [(6, 51, 30)]
- Memory after the entries: equal to the saved one
- Back to MULTI from SINGLE, nothing selected: WRONG (place, wanted, found): [(6, 51, 30)]
- Same number selected again by MIDI loads the stored patch: right
- Dump of 99, then 99 selected, puts the dump in the edited patch: right
- Zone limits 0 and 127: right
- Memory after the selections and the limits: equal to the saved one
- Single patches of the 6 voices, 100 ms: right
- Single patches of the 6 voices, 100 ms: right
- Single patches of the 6 voices, 100 ms: right
- Memory after the voices at 100 ms: equal to the saved one
- Single patches of the 6 voices, 50 ms: WRONG (place, wanted, found): [(0, 0, 255), (3, 0, 240), (6, 30, 0), (7, 30, 0), (8, 30, 0), (9, 30, 0), (10, 30, 0), (11, 30, 0), (12, 3, 7), (13, 3, 7), (14, 3, 7), (15, 3, 7), (16, 3, 7), (17, 3, 7), (18, 30, 63), (19, 0, 1), (20, 2, 7), (21, 30, 63), (22, 1, 3), (23, 1, 3), (24, 30, 63), (25, 30, 63), (26, 5, 31), (27, 5, 31), (28, 5, 31), (29, 5, 31), (30, 5, 31), (31, 5, 31), (32, 5, 31), (33, 5, 27), (34, 5, 31), (35, 30, 127), (36, 60, 127), (37, 30, 127), (38, 60, 127), (39, 30, 0), (40, 60, 124), (41, 2, 0), (43, 2, 0), (44, 71, 0), (50, 84, 66), (51, 69, 34), (52, 83, 73), (53, 84, 40), (54, 32, 40), (55, 48, 32), (56, 48, 32), (57, 56, 70)]
- Single patches of the 6 voices, 50 ms: right
- Single patches of the 6 voices, 50 ms: WRONG (place, wanted, found): [(0, 0, 255), (3, 0, 240), (6, 30, 0), (7, 30, 0), (8, 30, 0), (9, 30, 0), (10, 30, 0), (11, 30, 0), (12, 3, 7), (13, 3, 7), (14, 3, 7), (15, 3, 7), (16, 3, 7), (17, 3, 7), (18, 30, 63), (19, 0, 1), (20, 2, 7), (21, 30, 63), (22, 1, 3), (23, 1, 3), (24, 30, 63), (25, 30, 63), (26, 5, 31), (27, 5, 31), (28, 5, 31), (29, 5, 31), (30, 5, 31), (31, 5, 31), (32, 5, 31), (33, 5, 27), (34, 5, 31), (35, 30, 127), (36, 60, 127), (37, 30, 127), (38, 60, 127), (39, 30, 0), (40, 60, 124), (41, 2, 0), (43, 2, 0), (44, 71, 0), (50, 84, 66), (51, 69, 34), (52, 83, 73), (53, 84, 40), (54, 32, 40), (55, 48, 32), (56, 48, 32), (57, 56, 70)]
- Memory after the voices at 50 ms: equal to the saved one
- 100 edits, page changed each time, 100 ms: right
- Memory after the edits at 100 ms: equal to the saved one
- 100 edits, page changed each time, 50 ms: right
- Memory after the edits at 50 ms: equal to the saved one
- 100 edits, page changed each time, 30 ms: WRONG (place, wanted, found): [(0, 1, 0), (6, 31, 30), (7, 29, 3), (8, 32, 30), (9, 30, 0), (10, 30, 40), (13, 2, 3), (16, 3, 6), (19, 1, 0), (20, 2, 3), (26, 6, 24), (33, 5, 4), (36, 59, 31), (38, 60, 30), (39, 30, 2), (41, 2, 4)]
- Memory after the edits at 30 ms: S97 CHANGED (place, before, after): [(74, 0, 73)], put back
- Edited single patch left in comparison after SINGLE, MULTI, SINGLE: n
- Memory at the end: equal to the saved one

## Loss after a change of mode, virtual machine
- Transpose by value -36, -37, +24, +25, and by movement down to the end: [-36, -36, 24, 24, -36]
- Zone 30 to 60, low set to 70: [70, 70]; high set to 20: [20, 20]; low moved by +40: [70, 70]
- program 99, edit, store, 100 ms after the mode: right 10
- SINGLE, MULTI, edit, store, 100 ms after the mode: right 7, store lost 3
- SINGLE, MULTI, program 99, edit, store, 100 ms after the mode: right 5, edit lost 5
- edit, SINGLE, MULTI, store, 100 ms after the mode: right 10
- program 99, edit, store, 250 ms after the mode: right 10
- SINGLE, MULTI, edit, store, 250 ms after the mode: right 10
- SINGLE, MULTI, program 99, edit, store, 250 ms after the mode: right 10
- edit, SINGLE, MULTI, store, 250 ms after the mode: right 10
- Patch 99 of both types put back: yes
