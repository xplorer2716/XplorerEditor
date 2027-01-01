# Measures on the Xpander

## Conditions of the measures of 2026-12-30
Xpander of the owner of the project, ESI M8U interface, real MIDI ports, messages sent by a test program on a **virtual machine** (TASK-VST-016,
`juce/tests/hardware/HardwareValidation.cpp`). One instrument, one interface. The delays are those between two sends of the program, not measured on
the cable. Nothing here was tried on a Matrix-12.

## Single patch dump written to memory without a store
A single patch dump (`F0 10 02 01 00 63 ... F7`) sent alone, without a store command, replaced program 99 in the memory.
How: dump sent, another program selected, program 99 requested: 0 byte differed from the dump. Not tried with a multi patch.

## Edit buffer unchanged by a received dump
A store command sent after a single patch dump wrote the sound being played, not the dump just received.
How: seen in the first run of the test program, which failed to put program 99 back in this way. Not tried with a multi patch.

## Whole memory received in 200 dumps
The request of the whole memory gives 52200 bytes: 100 single patches of 399 bytes and 100 multi patches of 123 bytes.
How: memory received twice, before and after the next measure: 0 byte of 52200 differed.

## Whole memory sent back in 200 dumps
200 dumps, single and multi, sent one after the other in 30 s left the memory equal to the file sent.
How: memory received again and compared, 0 byte of 52200 differed. Limit: the file sent was the content already there, so this does not prove that
each multi patch was written.

## Edits after a change of page by delay
A page select followed by an edit on this page, repeated on 4 pages with random matrix edits, then a store and a request of the program.
At 50 ms and 100 ms between two messages, all the parameters and the whole matrix were right. At 20 ms and 30 ms, some edits were applied to the page
selected before, on the control with the same number: ENV 3 attack found in VCF resonance (button `09`), LFO 2 speed found in ENV 3 delay (button `08`).
How: one run for each delay. Limit: on a virtual machine, whose USB may group the messages; not tried from another computer.

## Short page edit message sent by the Xpander
The Xpander answers `F0 10 02 0A 00 F7`, without control nor value, to parameter messages.
How: seen in the messages received during the trials.
