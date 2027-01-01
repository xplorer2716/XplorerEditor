#!/usr/bin/env python3
"""Unit tests of check_multi_editor.py (RQ-TST-012), on a simulated Xpander.

Run:  python juce/tools/capture_midi/test_check_multi_editor.py
"""
import pathlib
import sys
import unittest

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import check_multi as ck  # noqa: E402
import check_multi_editor as ce  # noqa: E402
from test_check_multi import FakeXpander  # noqa: E402


class TimedXpander(FakeXpander):
    """RQ-TST-012: an edit that comes too soon after its page goes to the page before, as FACT-MSR-007 saw."""

    def __init__(self, **faults):
        super().__init__(**faults)
        self.page_before, self.page_time, self.voice_time = self.page, -1.0, -1.0

    def send(self, message):
        """RQ-TST-012: notes when the page changes."""
        if message[0] == 0xF0 and message[3] == ck.COMMAND_PAGE_SELECT:
            self.page_before, self.page_time = self.page, self.now
        super().send(message)

    def press(self, bits):
        """RQ-TST-012: some faults of the modes."""
        if bits == ck.BUTTON_SINGLE and self.faults.get("loses_edits"):
            self.edited = list(self.memory[1, self.program])
        if bits >= ck.BUTTON_VOICE_1:
            if self.now - self.voice_time < self.faults.get("damages", 0.0):
                self.memory[0, 97][74] = 73
            self.voice_time = self.now
        super().press(bits)

    def change_program(self, number):
        """RQ-TST-012: may ignore the number already selected."""
        same = self.voice is None and not self.single_mode and number == self.program
        if not (same and self.faults.get("ignores_same_number")):
            super().change_program(number)

    def edit(self, data):
        """RQ-TST-012: the value itself, on every page."""
        page = self.page_before if self.now - self.page_time < self.faults.get("needs", 0.0) else self.page
        control, value = data[1], data[5] | data[6] << 7
        for edit in ck.EDITS:
            if (edit.page, edit.subpage) == page and control == edit.control + (0 if edit.button else ck.FIRST_BUTTON):
                self.edited[edit.index] = max(value, self.faults.get("lowest_limit", 0)) if edit.page == 101 else value


def run(synth, answer="n"):
    """RQ-TST-012: whole check on a simulated synthesizer, as one text."""
    link = ck.Link(synth.send, synth.poll, synth.sleep, synth.clock)
    return "\n".join(ck.check(link, lambda data: None, lambda question: answer, session_class=ce.EditorSession))


class EditListTests(unittest.TestCase):
    """RQ-TST-012: the 100 edits."""

    def test_each_edit_changes_page(self):
        # Given the 100 edits, When read in order, Then two in a row never have the same page
        edits = [edit for edit, _ in ce.hundred_edits()]
        self.assertEqual(100, len(edits))
        self.assertTrue(all((a.page, a.subpage) != (b.page, b.subpage) for a, b in zip(edits, edits[1:])))

    def test_every_setting_but_the_name_and_patches(self):
        # Given the 50 first values of the patch, When edited, Then only the single patches of the voices are left out
        self.assertEqual(set(range(44)), {edit.index for edit, _ in ce.hundred_edits()})


class EditorCheckTests(unittest.TestCase):
    """RQ-TST-012: results and protection of the memory."""

    def test_everything_as_supposed(self):
        # Given an Xpander as the decisions suppose it, in either mode, When checked, Then all is right and the memory is back
        for single in (False, True):
            with self.subTest(starts_in_single=single):
                synth = TimedXpander(starts_in_single=single)
                before = {key: list(value) for key, value in synth.memory.items()}
                text = run(synth)
                self.assertNotIn("WRONG", text)
                self.assertNotIn("STOPPED", text)
                self.assertEqual(0, synth.refused)
                self.assertEqual(before, synth.memory)
                self.assertEqual({(1, 99)}, set(synth.written))

    def test_lost_edits_are_seen(self):
        # Given an Xpander that loses its edits with the mode, When checked, Then this line only says it
        text = run(TimedXpander(loses_edits=True))
        self.assertIn("Edit kept after SINGLE then MULTI by MIDI: WRONG", text)
        self.assertEqual(1, text.count("WRONG"))

    def test_same_number_ignored_is_seen(self):
        # Given an Xpander that ignores the number already selected, When checked, Then the storage is told wrong
        text = run(TimedXpander(ignores_same_number=True))
        self.assertIn("Same number selected again by MIDI loads the stored patch: WRONG", text)
        self.assertIn("puts the dump in the edited patch: WRONG", text)

    def test_short_delay_is_seen(self):
        # Given an Xpander that needs 40 ms after a page, When checked, Then only the edits at 30 ms are wrong
        text = run(TimedXpander(needs=0.04))
        self.assertIn("100 ms: right", text)
        self.assertIn("100 edits, page changed each time, 50 ms: right", text)
        self.assertIn("100 edits, page changed each time, 30 ms: WRONG", text)

    def test_lowest_limit_is_seen(self):
        # Given an Xpander whose lowest limit is 1, When checked, Then the line of the limits says it
        self.assertIn("Zone limits 0 and 127: WRONG (place, wanted, found): [(35, 0, 1)]", run(TimedXpander(lowest_limit=1)))

    def test_patch_changed_by_the_xpander_is_named_and_put_back(self):
        # Given an Xpander that damages single patch 97 when the patches of the voices change fast, When checked, Then the
        # group is named and the patch is back
        synth = TimedXpander(damages=0.18)
        before = {key: list(value) for key, value in synth.memory.items()}
        text = run(synth)
        self.assertIn("Memory after the voices at 100 ms: equal", text)
        self.assertIn("Memory after the voices at 50 ms: S97 CHANGED (place, before, after): [(74, 97, 73)], put back", text)
        self.assertIn("Memory at the end: equal", text)
        self.assertEqual(before, synth.memory)

    def test_ports_are_asked_without_argument(self):
        # Given the answers 2, a wrong one, 1 and no channel, When asked, Then the command line holds these ports
        answers = iter(["2", "9", "1", ""])
        arguments = ck.ask_arguments(["in A", "in B"], ["out A"], lambda question: next(answers))
        self.assertEqual(["--input", "in B", "--output", "out A", "--channel", "1", "--folder"], arguments[:7])
    def test_store_outside_the_multi_mode_stops(self):
        # Given an Xpander that ignores MULTI, When a store writes single patch 99, Then it stops and puts it back
        synth = TimedXpander(multi_ignored=True)
        before = {key: list(value) for key, value in synth.memory.items()}
        self.assertIn("STOPPED", run(synth))
        self.assertEqual(before, synth.memory)

    def test_incomplete_save_writes_nothing(self):
        # Given 150 dumps received instead of 200, When checked, Then it stops before any write
        synth = TimedXpander(dumps=150)
        with self.assertRaises(ck.CheckStopped):
            run(synth)
        self.assertEqual([], synth.written)


if __name__ == "__main__":
    unittest.main()
