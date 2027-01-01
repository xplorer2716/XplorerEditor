#!/usr/bin/env python3
"""Check on a real Xpander what the multi editor supposes (RQ-TST-012). Needs `mido` and `python-rtmidi`.

Same protection as check_multi.py: the whole memory is saved first, only multi patch 99 is written, then put back.
Close Xplorer before, and do not touch the Xpander, except to answer the question asked.

    python check_multi_editor.py --input "<port>" --output "<port>" --folder <new folder>

Without any argument, the ports are asked. The whole memory is compared after each group of steps.
"""
import sys

import check_multi as ck

PAGE_VOLUME, PAGE_ZONE_LIMITS = 103, 101
VOLUME_1, VOLUME_2, ZONE_1_LOW, ZONE_1_HIGH = 6, 7, 35, 36
MARK, OTHER_MARK = 51, 17  # volumes that neither the base nor the edits use
VOICE_PATCHES = [71, 72, 73, 74, 75, 76]
SAFE_DELAY = ck.DELAY_SECONDS
DELAYS = (0.1, 0.05, 0.03)  # RQ-MLT-018 asks for 50 ms; 30 ms to know the margin
SEQUENCE_DELAYS = (0.1, 0.05)
RUNS = 3
EDIT_COUNT = 100


def alternate_edits():
    """RQ-TST-012: the edits in an order that changes page each time. The name is left out: its place is the cursor."""
    pages = {}
    for edit in ck.EDITS:
        if not edit.name.startswith("NAME"):
            pages.setdefault((edit.page, edit.subpage), []).append(edit)
    ordered = []
    while any(pages.values()):
        # the fullest page first, never the one just used, so that none is left alone at the end
        last = (ordered[-1].page, ordered[-1].subpage) if ordered else None
        page = max((key for key in pages if pages[key] and key != last), key=lambda key: len(pages[key]))
        ordered.append(pages[page].pop(0))
    return ordered


def hundred_edits():
    """RQ-TST-012: (edit, value) 100 times, each setting going to its target, then back, then again."""
    ordered = alternate_edits()
    return [(ordered[i % len(ordered)],
             ck.BASE[ordered[i % len(ordered)].index] + (0 if i // len(ordered) % 2 else ordered[i % len(ordered)].delta))
            for i in range(EDIT_COUNT)]


def differences(wanted, found):
    """RQ-TST-012: (place, wanted, found) of each wrong value."""
    return [(i, w, f) for i, (w, f) in enumerate(zip(wanted, found)) if w != f]


def verdict(wanted, found):
    """RQ-TST-012: "right", or what differs."""
    wrong = differences(wanted, found)
    return "right" if not wrong else f"WRONG (place, wanted, found): {wrong}"


class EditorSession(ck.Session):
    """RQ-TST-012: the steps, on multi patch 99 only."""

    def put(self, page, subpage, control, value):
        """RQ-TST-012: page select, then the value itself, as the editor will send it (FACT-MSR-065)."""
        self.link.send(ck.sysex(ck.COMMAND_PAGE_SELECT, page, subpage),
                       ck.make_edit(ck.FIRST_BUTTON + control, 0, value))

    def put_edit(self, edit, value):
        """RQ-TST-012: the same for one edit of the list; a switch has its own control."""
        self.link.send(ck.sysex(ck.COMMAND_PAGE_SELECT, edit.page, edit.subpage),
                       ck.make_edit(edit.control if edit.button else ck.FIRST_BUTTON + edit.control, 0, value))

    def stored_values(self):
        """RQ-TST-012: what multi patch 99 holds once the edited patch is stored in it."""
        self.store()
        return self.read()

    def expect(self, **volumes):
        """RQ-TST-012: the base, with volume 1 or 2 changed."""
        wanted = list(ck.BASE)
        wanted[VOLUME_1] = volumes.get("first", wanted[VOLUME_1])
        wanted[VOLUME_2] = volumes.get("second", wanted[VOLUME_2])
        return wanted

    def check_mode_change(self):
        """RQ-TST-012: an edit not stored, SINGLE, MULTI: still there? (FACT-MSR-074 saw it on the panel)"""
        self.load_base()
        self.put(PAGE_VOLUME, 0, 0, MARK)
        self.enter_multi()
        return f"- Edit kept after SINGLE then MULTI by MIDI: {verdict(self.expect(first=MARK), self.stored_values())}"

    def check_entry(self, name, buttons, edited):
        """RQ-TST-012: SINGLE, MULTI, then the patch, from a mode that the editor does not know."""
        self.load_base()
        if edited:
            self.put(PAGE_VOLUME, 0, 1, OTHER_MARK)
        for button in buttons:
            self.press(button)
        self.enter_multi()
        self.select(ck.TEST_PROGRAM)
        self.put(PAGE_VOLUME, 0, 0, MARK)
        return f"- Entry by SINGLE, MULTI, program 99, from {name}: {verdict(self.expect(first=MARK), self.stored_values())}"

    def check_known_entry(self):
        """RQ-TST-012: MULTI alone, from the single mode."""
        self.load_base()
        self.press(ck.BUTTON_SINGLE)
        self.press(ck.BUTTON_MULTI)
        self.select(ck.TEST_PROGRAM)
        self.press(ck.BUTTON_SINGLE)
        self.press(ck.BUTTON_MULTI)
        self.put(PAGE_VOLUME, 0, 0, MARK)
        return f"- Back to MULTI from SINGLE, nothing selected: {verdict(self.expect(first=MARK), self.stored_values())}"

    def check_same_number(self):
        """RQ-TST-012: program change to the number already selected (FACT-MSR-075 saw it on the keypad)."""
        self.load_base()
        self.put(PAGE_VOLUME, 0, 0, MARK)
        self.select(ck.TEST_PROGRAM)
        return f"- Same number selected again by MIDI loads the stored patch: {verdict(self.expect(), self.stored_values())}"

    def check_dump_then_select(self):
        """RQ-TST-012: the storage of ADR-MLT-001: a dump, then its number, which was already selected."""
        self.load_base()
        self.put(PAGE_VOLUME, 0, 0, OTHER_MARK)
        self.link.send(ck.make_dump(ck.MULTI, ck.TEST_PROGRAM, self.expect(second=MARK)))
        self.select(ck.TEST_PROGRAM)
        return f"- Dump of 99, then 99 selected, puts the dump in the edited patch: {verdict(self.expect(second=MARK), self.stored_values())}"

    def check_voices(self, delay):
        """RQ-TST-012: single patch of the 6 voices, three messages each, in a row."""
        self.load_base()
        self.link.delay = delay
        try:
            for voice, patch in enumerate(VOICE_PATCHES):
                self.press(ck.BUTTON_VOICE_1 << voice)
                self.select(patch)
                self.press(ck.BUTTON_MULTI)  # leaves the voice: does not compare
        finally:
            self.link.delay = SAFE_DELAY
        wanted = list(ck.BASE)
        wanted[ck.FIRST_VOICE_PATCH_INDEX:ck.FIRST_VOICE_PATCH_INDEX + 6] = VOICE_PATCHES
        return f"- Single patches of the 6 voices, {delay * 1000:.0f} ms: {verdict(wanted, self.stored_values())}"

    def check_hundred_edits(self, delay):
        """RQ-TST-012: 100 edits that change page each time (RQ-MLT-018)."""
        self.load_base()
        wanted = list(ck.BASE)
        self.link.delay = delay
        try:
            for edit, value in hundred_edits():
                self.put_edit(edit, value & 0xFF)
                wanted[edit.index] = value & 0xFF
        finally:
            self.link.delay = SAFE_DELAY
        return f"- {EDIT_COUNT} edits, page changed each time, {delay * 1000:.0f} ms: {verdict(wanted, self.stored_values())}"

    def check_limits(self):
        """RQ-TST-012: notes 0 and 127 as limits of a zone; FACT-MID-016 says 1 to 127, FACT-OWM-153 says 0 to 127."""
        self.load_base()
        self.put(PAGE_ZONE_LIMITS, 0, 0, 0)
        self.put(PAGE_ZONE_LIMITS, 0, 1, 127)
        wanted = list(ck.BASE)
        wanted[ZONE_1_LOW], wanted[ZONE_1_HIGH] = 0, 127
        return f"- Zone limits 0 and 127: {verdict(wanted, self.stored_values())}"

    def check_single_comparison(self, ask):
        """RQ-TST-012: does SINGLE, sent in single mode on an edited patch, leave it compared? Nothing is stored."""
        self.press(ck.BUTTON_SINGLE)
        self.select(ck.TEST_PROGRAM)
        self.put(ck.PAGE_VCO_1, 0, 0, 1)
        self.enter_multi()
        self.press(ck.BUTTON_SINGLE)
        shown = ask("The Xpander shows single patch 99. Does its number flash? (y/n): ").strip().lower()
        if shown.startswith("y"):
            self.press(ck.BUTTON_SINGLE)  # leaves the comparison
        self.select(ck.TEST_PROGRAM)
        return f"- Edited single patch left in comparison after SINGLE, MULTI, SINGLE: {shown or 'not read'}"

    def compare(self, results, steps):
        """RQ-TST-012: whole memory after a group of steps, to know which one changes a patch; put back at once."""
        self.link.send(self.memory[ck.MULTI, ck.TEST_PROGRAM])
        changed = self.repair(self.link.memory())
        results.append(f"- Memory after {steps}: {'; '.join(changed) or 'equal to the saved one'}")
        print(results[-1][2:], flush=True)

    def run(self, results, ask):
        """RQ-TST-012: all the steps, in order."""
        if self.link.program(ck.MULTI, ck.TEST_PROGRAM) != self.memory[ck.MULTI, ck.TEST_PROGRAM]:
            raise ck.CheckStopped("one multi patch cannot be read, so nothing is written")
        results.append(self.check_mode_change())
        self.compare(results, "the change of mode")
        for name, buttons, edited in (("SINGLE", (ck.BUTTON_SINGLE,), False), ("MULTI", (), False),
                                      ("MULTI with an edit", (), True), ("voice 1 selected", (ck.BUTTON_VOICE_1,), False)):
            results.append(self.check_entry(name, buttons, edited))
        self.compare(results, "the entries")
        results += [self.check_known_entry(), self.check_same_number(), self.check_dump_then_select(), self.check_limits()]
        self.compare(results, "the selections and the limits")
        for delay in SEQUENCE_DELAYS:
            results += [self.check_voices(delay) for _ in range(RUNS)]
            self.compare(results, f"the voices at {delay * 1000:.0f} ms")
        for delay in DELAYS:
            results.append(self.check_hundred_edits(delay))
            self.compare(results, f"the edits at {delay * 1000:.0f} ms")
        results.append(self.check_single_comparison(ask))


if __name__ == "__main__":
    asked = len(sys.argv) == 1
    try:
        code = ck.main(EditorSession, __doc__, "Check on the Xpander of what the multi editor supposes")
    except (ck.CheckStopped, OSError) as error:
        code = f"STOPPED: {error}"
        print(code)
    if asked:
        input("\nPress Enter to close.")  # the window of a program started by a double click closes at once
    sys.exit(code)
