# FTR-CTL-001: Xplorer Controller (Features & Bidirectional Sync)

Scope: C++ port of `Xplorer/Controller` (XpanderController and helpers). Extends the framework controller (RQ-FMW).

## Patch operations

### RQ-CTL-001: Load a `.syx` file according to its type

When loading a `.syx` file, the controller shall detect its type (RQ-MOD-043); a single patch shall replace the edited tone and be transmitted to the synth; an all-data dump shall be rejected with a user-reportable error suggesting extraction.

### RQ-CTL-002: Save the edited tone

When saving, the controller shall write the edited tone via the tone writer, defaulting the tone name to the file name when empty.

### RQ-CTL-003: Extract single patches from an all-data-dump file

The controller shall extract all single patches from an all-data-dump file into a chosen directory, one uniquely-named `.syx` per patch.

### RQ-CTL-004: Save all single patches from the synth

The controller shall request and save all single patches from the synth into a chosen directory (iterating program numbers with per-patch dump requests).

### RQ-CTL-005: Back up and restore the synth's full memory

The controller shall back up the synth's full memory (all-data dump request) to a `.syx` file, and restore such a file to the synth with per-message pacing and a progression callback, without freezing the caller.

### RQ-CTL-006: Store to and go to a synth program

The controller shall store the edited tone into a given synth program slot, and switch the synth to a given program (program change + single-patch request) keeping PC and synth synchronized.

### RQ-CTL-007: Program increment and decrement with wrapping

The controller shall support program increment/decrement wrapping within 0–99, updating the synth accordingly.

### RQ-CTL-008: Send the edited tone in programmer mode

The controller shall send the edited tone as a programmer-mode single patch (full-tone transmission without storing).

## Real-time editing & sync

### RQ-CTL-020: Page select sent before a parameter edit

While the edited page/sub-page differs from the synth's current one, the controller shall send a page-select SysEx before a parameter-edit SysEx, as the reference worker does.

### RQ-CTL-021: Single-patch dump received from the synth

When the synth sends a single-patch program dump, the controller shall stop the worker, reload the full tone from the dump, notify a full-tone-change event, and restart the worker.

### RQ-CTL-022: Panel edit received from the synth

When the synth sends a panel edit (page-edit-follows SysEx, button or rotary), the controller shall update the matching parameter for the page/sub-page/ID and raise a parameter-change notification.

### RQ-CTL-023: Page select received from the synth

When the synth sends a page/sub-page select SysEx, the controller shall raise a page-change event.

### RQ-CTL-024: Program up/down received from the synth

When the synth sends program-up/program-down SysEx, the controller shall update the current program number accordingly.

### RQ-CTL-025: Modulation edit received from the synth

When the synth sends modulation-edit SysEx, the controller shall apply the command (change source, delete source, dial amount, set quantize, set sign, set unsigned value, toggle quantize) to the local matrix and raise a modulation-entry-change event.

### RQ-CTL-026: Multi-patch dump ignored

When a multi-patch dump is detected, the controller shall ignore it without corrupting the edited tone. Applies to the plugin, and to the application outside the MULTI tab; in that tab, RQ-MLT-003 and RQ-MLT-014 apply.

### RQ-CTL-027: MIDI-activity event

The controller shall raise a MIDI-activity event on message send/receive (drives the UI LED indicators).

### RQ-CTL-028: Page select sent on page-family instance selection

When the user selects a page-family instance in the UI (e.g. clicking "ENV 2"), the controller shall send a page-select SysEx for that instance's own page — not the page/sub-page last tracked from an unrelated edit or synth echo — and update its tracked current page/sub-page to match.

## Modulation matrix operations

### RQ-CTL-030: Modulation matrix entry operations

The controller shall expose change-source, change-destination, change-amount and change-quantize operations for a matrix entry, delegating to the tone rules (RQ-MOD-031/032) and transmitting the resulting SysEx.

## Clipboard

### RQ-CTL-040: Copy and paste of page instances

The controller shall copy all parameters of one page instance (page families TRACK, ENV, LFO, RAMP) and paste them onto another instance of the same family, transmitting updated parameters; paste eligibility shall be queryable.

## Randomizer & morphing

### RQ-CTL-050: Randomize the edited tone

The controller shall randomize the edited tone per RQ-FMW-011/RQ-MOD-033 options (excluded parameters, humanize, VCO tuning strategy, forced VCA envelope), rename it "RANDOM", and retransmit the full tone.

### RQ-CTL-051: Morph two tone files

The controller shall morph two tone files with a factor and make the result the edited tone, transmitted to the synth (RQ-FMW-012).

## Synth utilities

### RQ-CTL-060: Tune request, all notes off and program change

The controller shall send: Tune Request; All Notes Off — "smart" variant per the reference when enabled in settings; and a Program Change on the tone's channel.

### RQ-CTL-061: Text and greeting on the synth VFD

The controller shall display text on the synth VFD (a greeting — product name/version plus the project's GitHub URL — and typewriter mode), using display-control command 0x05 for Xpander and 0x06 for Matrix-12 per the synth-type setting. The greeting's first line (product name/version) SHALL be the same string the About dialog shows (RQ-GUI-025); IF that string does not fit the display's fixed line width, THEN the controller SHALL drop its `-<stream>` suffix (e.g. `-canary`, `-preprod`) before sending, rather than let it overrun onto the second line. *(Corrected 2026-08-18, session GUI: "greetings at startup" was inaccurate — the reference (`XpanderController.cs:756`, `SendGreetingsToSynth`) has exactly one caller, `AboutForm.OnLoad()`; nothing calls it at application launch. The UI-side trigger is RQ-GUI-076.)* *(Corrected again 2026-08-18, same session, TASK-GUI-039: the line-1 content itself was defective — the caller passed the literal `"XPLORER"` with no version at all, and the line-construction code had no length guard, so an overlong string would have silently overrun the second line. Both closed; the length-guard behaviour is now stated above rather than left implicit.)*

### RQ-CTL-062: Xpander and Matrix-12 protocol variants

The controller shall support both Xpander and Matrix-12 protocol variants selected by configuration everywhere they differ.

## Events (to UI)

### RQ-CTL-070: Controller events raised to the UI

The controller shall raise: full-tone-change, page-change, modulation-entry-change, all-data-dump progression, MIDI-activity, and parameter-change events, each carrying the same payload semantics as the reference event args.
