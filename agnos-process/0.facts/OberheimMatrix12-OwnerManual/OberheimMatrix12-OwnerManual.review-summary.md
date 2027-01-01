# Summary — Matrix-12 Owner's Manual conversion (190/190 pages)

<!-- RQ-MTX-006 / TASK-MTX-008 -->

Accompanies `OberheimMatrix12-OwnerManual.reviewed.md`. Conversion date: 2027-01-01.

## Sources

| Scan | File | Pages | Use |
|---|---|---|---|
| Greyscale | `manuals/OberheimMatrix12-OwnersManual.pdf` | 190, about 138 dpi | main source: images, OCR, illustrations |
| 1-bit | `manuals/OberheimMatrix12-OwnersManual-bw-scan.pdf` | 194, finer, "NOT FOR SALE" watermark, own OCR text layer | printed pages 85-86, doubtful readings, second OCR |

## Method

1. OCR of the 190 pages with `ocr/convert_pdf_to_text_ocr.py --clean` (400 dpi, Tesseract); output kept locally, not committed.
2. Heading skeleton from the printed table of contents (printed pages 3-6, read on the images).
3. Correction with each page image in view. The way of working changed on the way, to reduce its cost:
   - **printed pages 1-154**: text written from the page image, then compared word by word with both OCR texts;
   - **printed pages 155-194**: text taken from Tesseract; where both OCR texts differ, the word already found in the
     corrected pages was kept; layout, tables and remaining doubts corrected from the page image.
4. Second comparison of numbers and signs with the OCR text of the 1-bit scan: all pages from 7 on. It found no wrong number
   in pages 7-154 and several Tesseract errors in pages 155-194, corrected (for example "VOICES 1-8" for "VOICES 1-6"), but
   not all: the proofreading of step 6 found two more.
5. The cold re-read (pass 3) was done by script only (repeated words, glued words, odd characters, punctuation).
6. Proofreading of the whole text by a second AI agent, without new OCR, on the same day: 72 corrections applied
   (TASK-MTX-010), for example "0 TO 727" for "0 TO 127" (printed page 176). All wrong words and numbers were in printed pages
   155-194. The figure sheets were not proofread, and no person has re-read the whole text.

## Page correspondence

| PDF page (greyscale scan) | Printed page |
|---|---|
| 1-7 | 1-7 |
| 8-10 | 9-11 |
| 11-35 | 13-37 |
| 36-38 | 39-41 |
| 39-80 | 43-84 |
| 81-82 | 87-88 |
| 83-84 | 87-88 again (duplicates) |
| 85-190 | 89-194 |

In the 1-bit scan the PDF page number equals the printed page number. Printed pages 85 and 86 are missing from the greyscale
scan. Printed pages 8, 12, 38 and 42 are blank, and are missing from it too.

## Open points

- No `[?...?]` marker: every word could be read in one of the two scans.
- Read only in the 1-bit scan: printed pages 85 and 86, and the line ends of printed page 56, cut at the right edge of the
  greyscale scan ("Controllers", "instead", "other", "Patch").
- Emphasis: from printed page 155 on, bold and bold-italic display names are kept only in part. The wording is not affected.
- Small legends of the cover photo are not readable.

## Inconsistencies of the manual itself (kept as printed)

- External trigger: 1 ms and +5 to +10 V (printed page 17); 1 ms to 20 ms and +5 to +10 V (page 71); at least 20 ms and +1 to
  +10 V (page 132).
- Mains voltage: 95-120 V / 200-230 V (page 11); 95-130 V / 200-240 V (pages 13 and 15).
- Page 124 gives 1,073,744,824 combinations for five points of 64 values; 64 to the power 5 is 1,073,741,824.
- Page 95 names the first zone parameter INPUT where the other pages say LIMITS.
- Page 98 says "Setting up ZONE 2" in the steps for ZONE 3 (again on page 181).
- Page 100 says to change the left limit of ZONE 1 and the right limit of ZONE 2 to move the split point; its own values change
  the other two (again on page 183).
- Page 108 says that Pulse settings below 30 become wider; the drawing of page 111 labels setting 15 "Narrow".
- Page 111 describes NOISE on VCO 2; the displays of pages 20 and 109 do not show it.
- Page 110 says "DCOs" for VCOs.
- Page 144 speaks of "all 20 possible Destinations"; pages 10 and 142 give 47 destinations and 20 modulations.
- Page 157 gives "Brightness" as the result of VEL on VCA 1; page 147 obtains it on the VCF frequency.
- Page 78 lists the message DATA COMPLETE; the other pages say DATA COMPLETED.
- Pages 101 and 183 use PATCH EDIT buttons 4 and 5 to set up Voices 5-8; page 178 uses 5 and 6.
- Page 155 names FREQ in PAGE 2 of the VCOs and the VCF; the parameter of that page is KEYBD.
- Page 177 gives notes 49 to 53 for an overlap of 36-54 and 48-96, which is 48 to 54.
- Page 179 gives note 47 to both ZONE 1 and ZONE 2.

Words printed with an error, marked `[sic]` in the text (printed page): Conventions: (), trademanks (2), Dispaly (4), Compatability (5), in (9), respsonsive (9), counter-clockwize (14), wich (15), computer (16), an (17), programmabilty (23), configuations (26), and (26), preceeding (29), necesarily (31), is (32), wil (33), dicussed (34), is (34), select (36), select (36), discreet (44), pararmeters (45), buton (47), mesage (48), occurance (48), clarify (54), Otherwize (55), reponse (63), reponse (63), percieves (63), approimates (64), that (64), will (66), COMPATIBILTY (66), tranmitted (67), occurance (68), reponse (69), use (70), reponse (71), Auxilliary (72), sheilded (73), possibilty (78), demagnitized (79), critcal (79), ouput (82), ndicates (82), ben (82), or (84), variable (84), amplfier (86), cn (87), stacatto (89), the (89), thier (92), cortrollers (93), unprecendented (94), fron (96), fron (96), fron (97), Voice (101), cocerning (102), simultaneaous (103), not (103), of (103), ot (104), its (104), ot (105), to (105), MATIX-12 (105), procedeure (106), chacteristics (108), otherwize (109), accomodate (110), DCOs (110), charteristics (112), though (113), VCF (113), VCOs (113), the (113), differrent (113), flexibilty (115), Amplfiers (115), percieve (116), betwen (118), of (118), the (118), an (122), an (123), covenience (123), 1,073,744,824 (124), noticable (126), INPUT***s (127), or (127), SAW***s (127), is (128), Evelope's (129), sufficent (131), in (131), shieded (131), recieves (132), selectes (132), is (137), an (138), premitted (140), chaging (141), acheive (142), Programmimg (143), interferred (144), positve (144), particuler (144), otherwize (145), complimentary (146), and (147), occurance (147), its (149), of (150), of (151), acheived (151), whever (152), convenienient (152), it (152), unprecendented (152), unprecendented (153), acheive (154), invert (155), is (156), Modualtion (156), accomplish (156), used (159), Zones (166), necesarily (168), has (169), is (169), preceeding (171), ouput (172), ben (173), cn (173), each (174), programability (175), esentially (176), Upper (179), Salve (179), fron (180), fron (180), tramsmit (180), accomplihed (180), fron (181), Voice (183), cocerning (185), simultaneaous (186), not (186), of (186), ot (187), its (188), ot (188), to (188), MATIX-12 (189), instuctions (192), approxiamate (194), futher (194).

## Illustrations (46)

Crops at the resolution of the greyscale scan, each checked on a contact sheet; one sheet each in `figures/`.

| File (`images/*.png`, `figures/*.md`) | PDF page | Printed page | Content |
|---|---|---|---|
| `matrix12-om-p001-img01-cover-front-panel-photo` | 1 | 1 | Cover: Matrix-12 logo and photo of the instrument from above |
| `matrix12-om-p011-img01-hookup-diagram` | 11 | 13 | Hook-up diagram: speakers, mixer/amp, MIDI remote keyboard and AC power connected to the Matrix-12 |
| `matrix12-om-p013-img01-rear-panel-diagram` | 13 | 15 | Rear panel diagram with the name and use of each jack and switch |
| `matrix12-om-p018-img01-vco1-vco2-page-1` | 18 | 20 | VCO 1 / VCO 2 Page 1 displays |
| `matrix12-om-p018-img02-vco1-vco2-page-2` | 18 | 20 | VCO 1 Page 2 and VCO 2 Page 2 displays |
| `matrix12-om-p023-img01-programmer-section` | 23 | 25 | PROGRAMMER section of the front panel: display, patch mode, patch edit and store buttons, keypad |
| `matrix12-om-p033-img01-basic-patch-block-diagram` | 33 | 35 | Block diagram of the OBERHEIM Basic Patch: VCO1 and VCO2, filter, VCA1, VCA2, ENV1, ENV2 and keyboard |
| `matrix12-om-p036-img01-master-page-displays` | 36 | 39 | MASTER PAGE displays in the PAGE MODIFIER section |
| `matrix12-om-p043-img01-tune-page-displays` | 43 | 47 | TUNE PAGE displays |
| `matrix12-om-p044-img01-tune-page-tuning-in-progress` | 44 | 48 | TUNE PAGE displays during the Auto-Tune routine |
| `matrix12-om-p046-img01-master-page-displays` | 46 | 50 | MASTER PAGE displays |
| `matrix12-om-p053-img01-midi-ctrls-displays` | 53 | 57 | MIDI CTRLS displays |
| `matrix12-om-p055-img01-midi-enables-displays` | 55 | 59 | MIDI ENABLES displays |
| `matrix12-om-p060-img01-velocity-processing-flow-chart` | 60 | 64 | Flow chart of Velocity processing: MIDI IN path and keyboard path to the Voice and MIDI OUT |
| `matrix12-om-p061-img01-midi-send-patch-displays` | 61 | 65 | MIDI SEND PATCH displays |
| `matrix12-om-p064-img01-misc-page-1-velocity-scales-displays` | 64 | 68 | MISC Page 1 VELOCITY SCALES displays |
| `matrix12-om-p065-img01-velocity-scales-graph` | 65 | 69 | Graph of the five Velocity Scales: perceived versus played dynamics |
| `matrix12-om-p066-img01-velocity-sensitivity-graph` | 66 | 70 | Graph of Velocity Sensitivity from -63 to +63 |
| `matrix12-om-p066-img02-misc-page-2-polarities-displays` | 66 | 70 | MISC Page 2 POLARITIES displays |
| `matrix12-om-p077-img01-pan-displays` | 77 | 81 | PAN displays for Voices 7 to 12 |
| `matrix12-om-p078-img01-pan-positions-diagram` | 78 | 82 | Diagram of the pan positions in the mixed outputs and of the optional direct output of each Voice |
| `matrix12-om-p079-img01-vib-displays` | 79 | 83 | VIB Page 1 and Page 2 displays |
| `matrix12-om-p081-img01-vassign-displays` | 81 | 87 | VASSIGN displays for Voices 1 to 6 |
| `matrix12-om-p082-img01-zone-displays` | 82 | 88 | ZONE Page 1 and Page 2 displays |
| `matrix12-om-p086-img01-midi-note-number-keyboard-chart` | 86 | 90 | Chart of the MIDI note numbers 0 to 127 against the grand piano, the Matrix-12 keyboard and the Tracking Generator range |
| `matrix12-om-p087-img01-zone-limits-keyboard` | 87 | 91 | Keyboard drawing: only notes within the ZONE will play |
| `matrix12-om-p104-img01-vco1-vco2-page-1` | 104 | 108 | VCO 1 / VCO 2 Page 1 displays |
| `matrix12-om-p105-img01-vco1-vco2-page-2` | 105 | 109 | VCO 1 Page 2 and VCO 2 Page 2 displays |
| `matrix12-om-p106-img01-vco-triangle-wave` | 106 | 110 | VCO Triangle Wave |
| `matrix12-om-p107-img01-vco-sawtooth-and-pulse-waves` | 107 | 111 | VCO Sawtooth Wave, Pulse Wave set at 31 (square) and Pulse Wave set at 15 (narrow) |
| `matrix12-om-p109-img01-vcf-filter-mode-diagrams` | 109 | 113 | Eight filter mode diagrams: Low Pass, High Pass, Band Pass, Notch, Phase, High + Low, Notch + Low, Phase + Low |
| `matrix12-om-p110-img01-vcf-filter-poles-comparison` | 110 | 114 | Graph "More Poles = Sharper Filter Cutoff": slopes of the 1, 2, 3 and 4 pole low pass filters |
| `matrix12-om-p122-img01-tracking-generator-output-positive` | 122 | 126 | Graph "Tracking Generator Output from a Positive input such as a KEYBOARD or ENVELOPE" |
| `matrix12-om-p123-img01-tracking-generator-output-positive-negative` | 123 | 127 | Graph "Tracking Generator Output from a Positive/Negative input such as an LFO or BENDER" |
| `matrix12-om-p124-img01-envelope-stages-diagram` | 124 | 128 | Envelope diagram: Delay, Attack, Decay, Sustain and Release stages between NOTE ON and NOTE OFF |
| `matrix12-om-p129-img01-lfo-triangle-and-square-waves` | 129 | 133 | LFO Triangle Wave and Square Wave |
| `matrix12-om-p130-img01-lfo-up-saw-and-down-saw-waves` | 130 | 134 | LFO Up Saw Wave and Down Saw Wave |
| `matrix12-om-p130-img02-lfo-random-and-noise-waves` | 130 | 134 | LFO Random (typical) and Noise (typical) waves |
| `matrix12-om-p130-img03-lfo-sample-mode-illustration` | 130 | 134 | LFO SAMPLE illustration: "Sampling this wave, at this rate, gives this result." |
| `matrix12-om-p132-img01-square-wave-before-and-after-lag` | 132 | 136 | Square Wave before and after Lag Processor |
| `matrix12-om-p134-img01-ramp-rate-diagram` | 134 | 138 | Diagram "RATE = Ramp Time": ramp output against time from NOTE ON (Trigger) to NOTE OFF |
| `matrix12-om-p136-img01-modulation-routings-displays` | 136 | 140 | MODULATION ROUTINGS displays |
| `matrix12-om-p154-img01-multi-patch-signal-flow-diagram` | 154 | 158 | MULTI PATCH block diagram: keyboard and MIDI IN, Zones, V. Assign, Transpose + Detune, Voices, Volume, Pan, mixed and individual outputs |
| `matrix12-om-p168-img01-multi-patch-trans-displays` | 168 | 172 | MULTI PATCH TRANS displays for Voices 1 to 6 |
| `matrix12-om-p170-img01-multi-patch-volume-displays` | 170 | 174 | MULTI PATCH VOLUME displays for Voices 7 to 12 |
| `matrix12-om-p186-img01-modulation-matrix-block-diagram` | 186 | 190 | THE MODULATION MATRIX: block diagram of the Voice, its modulation inputs and the modulation sources |
