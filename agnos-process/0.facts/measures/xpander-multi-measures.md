# Measures on the multi mode of the Xpander

## Conditions of the multi mode measures of 2027-01-01
Xpander of the owner of the project, ESI M8U interface. The owner set a multi patch on the front panel, each value chosen beforehand, while every message
sent by the synthesizer was recorded (`xpander-multi-capture.txt`, 1099 messages, TASK-MLT-007). Nothing was sent to it. The patch was stored in M01,
then the whole memory received; `xpander-multi-witness-m01.syx` is its dump. One instrument. Nothing here was tried on a Matrix-12.
The owner then read M01 on the screen: pan, CV/MIDI and vibrato (wave, two sources) are those given below.

## Fields of the multi patch dump proven by the witness patch
58 values, each in two bytes, bits 0 to 6 then bit 7. Set on the panel, then read in the dump, voices 1 to 6 or zones 1 to 3 in order:
- 0-5 transpose: +1 +2 +3 -1 -2 -3 read 1 2 3 255 254 253, a signed number of 8 bits.
- 6-11 volume: 11 to 16 read 11 to 16.
- 12-17 pan: LEFT LF2 LF1 MID RT1 RT2 read 0 1 2 3 4 5.
- 18-21 vibrato speed 41, lag on, square wave, amplitude 42 read 41 1 3 42.
- 22-25 speed by LEV2, amplitude by PED2, amounts 20 and 30 read 1 2 20 30: the two sources, then the two amounts.
- 26-31 CV/MIDI: zone 1, zone 3, CV 1, CV 6, CH 1, CH 16 (the screen shows CH for a MIDI channel) read 0 2 3 8 9 24: zones 0-2, CV 3-8, CH 9-24.
  The gaps agree: 6 values from 3 to 8 for 6 CV, 16 values from 9 to 24 for 16 channels.
- 32-34 zone input: channel 5 for zone 2, OMNI for zone 3 read 4 and 16. Zone 1 was not turned and read 0.
- 35-40 zone limits: 30-40, 50-60, 70-80 read 30 40 50 60 70 80, low then high of each zone.
- 44-49 single patch of each voice: 22 to 26 read 22 to 26 for voices 2 to 6.
- 50-57 name: ABCDEFGH read 65 to 72.
The zone modes and the other choices of pan and wave are in the next measure, last section of this file.

## Pages of the multi mode sent by the Xpander
VOLUME 103, PAN 97, TRANSPOSE 96, VIB 104 subpages 0 and 1, CV/MIDI 98, ZONE 99, then 100 input and 101 limits, MISC 105, then NAME 89. Zone mode
was not opened. Page 105, given for the Matrix-12 only by the specification, is sent by the Xpander when MISC is pressed.

## Edit messages of the multi pages
A knob sends `F0 10 02 0A 00 <18 to 1D> 00 <rot> 00 00 F7`: the movement only, the value is always 0 (1043 messages).
On VOLUME, a value entered with a button under the display sends `F0 10 02 0A 00 <08 to 0D> 00 00 00 <value> F7`: the value itself, without movement.
The lag of the vibrato sends the top button `00` with the value 0 or 1.

## Controls of each multi page
Knobs 1 to 6 are `18` to `1D`.
- Volume, pan, transpose, CV/MIDI: knob n for voice n.
- VIB, subpage 0: knob 1 speed, knob 2 wave, knob 6 amplitude.
- VIB, subpage 1: top button 1 lag, knob 2 source of the speed, knob 3 its amount, knob 5 source of the amplitude, knob 6 its amount.
- Zone input: knob 3 zone 2, knob 5 zone 3. Zone 1 not turned.
- Zone limits: knobs 1 and 2 for zone 1, 3 and 4 for zone 2, 5 and 6 for zone 3, low then high.
- Name: knob 1 cursor, knob 3 character.

## Selection of a multi patch and of the single patch of a voice
MULTI sends `F0 10 02 0D 02 00 F7`; typing 01 then sends the program change 1 on channel 1. PATCH EDIT n sends `F0 10 02 0D` with its bit; typing a number
then sends a program change, here 21 to 26, which gives this single patch to the voice: the same message has two meanings, by what is selected.

## Store with a voice selected writes a single patch
With PATCH EDIT 1 selected and single patch 21 on this voice, STORE 01 sent `F0 10 02 07 01 F7`. Afterwards single patch 01 was byte for byte a copy of
21, and voice 1 of the multi patch held 1 instead of 21. After MULTI, STORE 01 sent the same message and wrote multi patch 01.

## Messages of the plus and minus keys
The Xpander sent `F0 10 02 0E 04 F7` and `F0 10 02 0E 08 F7`. Which key is which: see "Message of the plus key".

## Zone modes, pan and waves proven by the second witness patch
Second patch, set on the panel, stored in M02 and read in the memory received, 2027-01-01 (`xpander-multi-capture-2.txt`, 162 messages;
`xpander-multi-witness-m02.syx`). The store changed M02 only. The owner wrote down the choices in the order of the screen; numbered from 0, they agree
with each value read in the two patches.
- 41-43 zone modes: REASSIGN, RESET, UNI-LAST read 1 2 5. Order: ROTATE, REASSIGN, RESET, UNI-LOW, UNI-HIGH, UNI-LAST.
- 12-17 pan: RIGHT for voice 1, DIR (its own output) for voice 2 read 6 7. Order: LEFT, LF2, LF1, MID, RT1, RT2, RIGHT, DIR.
- 20 wave of the vibrato: NOISE read 5. Order: TRIANGLE, UP SAW, DOWN SAW, SQUARE, RANDOM, NOISE.
Zone modes are on page 102, knobs 1, 3 and 5 for zones 1, 2 and 3.

## Conditions of the multi mode check of 2027-01-01
Messages sent to the same Xpander by `juce/tools/capture_midi/check_multi.py` (RQ-TST-011, TASK-MLT-008), 100 ms after each one, on multi patch 99, one
run. Each result is read in the memory, by a request of the patch. Detail: `xpander-multi-check-report.md`. Nothing here was tried on a Matrix-12.

## Multi patch requested alone and written by a dump
`F0 10 02 00 01 63 F7` gives the dump of multi patch 99. A multi dump sent alone, without a store, is stored as sent: the 58 values read back are the same.

## Request of a patch gives the stored patch, not the edits
After 45 edits not stored, a request of multi patch 99 gave the stored values; after the store, the edited ones. Same result in 3 runs.

## Multi patch edited from outside in three ways
After a page select, `F0 10 02 0A 00 <control> 00 <rot> <val> F7` changed each value as wanted, on volume, pan, transpose, CV/MIDI, both subpages of the
vibrato, zone input, limits and mode, in each of these ways:
- knob `18` to `1D` with a movement, up to 12 steps in one message, value 0;
- button `08` to `0D`, movement 0, with the value itself;
- knob `18` to `1D`, movement 0, with the value itself.
Transpose takes its value as a signed number of 8 bits. The lag was tried with top button `00` and the value 1 only.

## Name edited from outside at the place of the cursor
On page 89, knob 3 changed the character where the cursor had been left, the eighth: by movement (8 to 9) and by value (85, the letter U). Moving the cursor
from outside was not tried.

## Single patch of a voice changed from outside
`F0 10 02 0D 04 00 F7` (PATCH EDIT 1), program change 42, `F0 10 02 0D 02 00 F7` (MULTI), then store: voice 1 of the multi patch held 42, and single patch 99
was unchanged.

## Echo of the messages received
The Xpander sends back each page select, mode button and program change that it receives, the same bytes, and adds the page select of the mode entered.
For each page edit received it sends `F0 10 02 0A 00 F7`, without content: this is the short message seen before.
ECHO was on (owner): see "Messages sent back only when ECHO is on".

## Message of the plus key
Multi patch 10 selected, `F0 10 02 0E 04 F7` sent: the screen showed 11. So `04` is + and `08` is -.

## Two values of the dump of single patch 00 depend on the page shown
Places 103 and 105 of the dump of single patch 00 (last point of TRACK 1, first point of TRACK 2) change with the page shown when it is requested; the memory
does not change. Read on 2027-01-01: VCO 1 8 and 0, VOLUME 25 and 24 (9 times), PAN 24 and 16 (twice), TRACK 1 14 and 0, TRACK 2 14 and 16.
Back on VCO 1, the whole memory was twice equal to the one saved before. The other 199 patches never differed. Which values are the true ones is not known.

## Messages sent back only when ECHO is on
With ECHO on, the Xpander sent back the messages it received (see "Echo of the messages received"). With ECHO off, it sent back nothing: note off, page select.
It still answered the requests of patches. System exclusive is thus concerned by ECHO, against what FACT-MID-019 says.

## Gestures of the panel sent with ECHO off
With ECHO off and SYSTEMX on, Xplorer follows the controls turned on the Xpander. Tried by the owner on 2027-01-01, in single patch mode as asked.

## Edits not stored kept when the mode changes
Multi patch 99, TRANSPOSE of voice 1 set to +12 on the panel and not stored, then SINGLE, then MULTI: voice 1 still +12. Tried once by the owner on 2027-01-01, read on the screen.

## Multi patch loaded again when its number is typed again
Same patch, voice 1 at +12 not stored, 99 typed again on the keypad: voice 1 back to its value before the edit. Tried once by the owner on 2027-01-01, read on the
screen. Typed on the panel; a program change received by MIDI was not tried.

## Range of the transpose on the panel
On the Xpander of the owner, the transpose of a voice can be set from -36 to +24, seen on the panel on 2027-01-01. The owner's manual of the Xpander says two octaves
each way (FACT-OWM-146); that of the Matrix-12 says -36 to +24 (FACT-MTX-478). By MIDI, -37 gives -36 and +25 gives +24.

## Zone limits pushed by each other on the panel
When the low limit of a zone is raised up to the high one and further, both go up with the same value. The high limit lowered
below the low one takes it along in the same way. Both seen by the owner on the panel on 2027-01-01, as written for the Matrix-12 (FACT-MTX-252). The same by MIDI, by value and by movement.

## Time needed after a change of mode
SINGLE then MULTI, then a program change or not, then an edit and a store; 10 times each, 2027-01-01. With 100 ms after the mode: 3 first stores of 10 not taken, and 5 edits
of 10 lost with the program change; a second store worked. With 250 ms after SINGLE, MULTI and the program change: 30 of 30 right. Without any change of mode, a program change
followed by an edit was right 10 times of 10 at 100 ms. On the other computer, 5 edits of 6 were not in the memory after such a change at 100 ms.

## Delay needed by the single patch of a voice
PATCH EDIT, program change, MULTI for the 6 voices in a row, then a store. 100 ms between the messages: right 6 times of 6. 50 ms: wrong 5 times of 6, on two computers; the
program change was then taken as a multi patch.

## Edits that change page each time, by delay
100 multi edits, each after its page. 100 ms and 50 ms between the messages: all right, on two computers. 30 ms: 16 wrong values on each.

## Single patch changed by edits sent too fast
Single patch 97 changed by one value, place 74 from 0 to 73, in each of the two runs, though no message named it. In the second run the whole memory was compared after each group:
it changed during the 100 edits at 30 ms, and in no other group. How the edits reach this patch is not known.
