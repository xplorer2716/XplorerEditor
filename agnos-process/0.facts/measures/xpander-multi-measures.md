# Measures on the multi mode of the Xpander

## Conditions of the multi mode measures of 2027-01-01
Xpander of the owner of the project, ESI M8U interface. The owner set a multi patch on the front panel, each value chosen beforehand, while every message
sent by the synthesizer was recorded (`xpander-multi-capture.txt`, 1099 messages, TASK-MLT-007). Nothing was sent to it. The patch was stored in M01,
then the whole memory received; `xpander-multi-witness-m01.syx` is its dump. One instrument. Nothing here was tried on a Matrix-12.
The owner then read M01 on the screen: pan, CV/MIDI and vibrato (wave, two sources) are those given below. Only the order of the + and - keys is not confirmed.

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
The owner was asked to press + then -, an order not confirmed: the Xpander sent `F0 10 02 0E 04 F7`, then `F0 10 02 0E 08 F7`.

## Zone modes, pan and waves proven by the second witness patch
Second patch, set on the panel, stored in M02 and read in the memory received, 2027-01-01 (`xpander-multi-capture-2.txt`, 162 messages;
`xpander-multi-witness-m02.syx`). The store changed M02 only. The owner wrote down the choices in the order of the screen; numbered from 0, they agree
with each value read in the two patches.
- 41-43 zone modes: REASSIGN, RESET, UNI-LAST read 1 2 5. Order: ROTATE, REASSIGN, RESET, UNI-LOW, UNI-HIGH, UNI-LAST.
- 12-17 pan: RIGHT for voice 1, DIR (its own output) for voice 2 read 6 7. Order: LEFT, LF2, LF1, MID, RT1, RT2, RIGHT, DIR.
- 20 wave of the vibrato: NOISE read 5. Order: TRIANGLE, UP SAW, DOWN SAW, SQUARE, RANDOM, NOISE.
Zone modes are on page 102, knobs 1, 3 and 5 for zones 1, 2 and 3.
