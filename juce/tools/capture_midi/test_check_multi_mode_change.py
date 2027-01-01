#!/usr/bin/env python3
"""Unit tests of check_multi_mode_change.py (RQ-TST-012), on a simulated Xpander."""
import pathlib
import sys
import unittest

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import check_multi as ck  # noqa: E402
import check_multi_mode_change as cm  # noqa: E402
from test_check_multi_editor import TimedXpander  # noqa: E402


class FaultyXpander(TimedXpander):
    """RQ-TST-012: never takes one kind of message."""

    def send(self, message):
        """RQ-TST-012: the faults."""
        command = message[3] if message[0] == 0xF0 else None
        is_single = command == ck.COMMAND_MODE_BUTTONS and message[4] == ck.BUTTON_SINGLE
        if not (command == ck.COMMAND_PAGE_EDIT and self.faults.get("drops_edits")
                or is_single and self.faults.get("ignores_single")):
            super().send(message)

def run(synth):
    """RQ-TST-012: whole check, as one text."""
    return "\n".join(cm.check(ck.Link(synth.send, synth.poll, synth.sleep, synth.clock), 1))


class ModeChangeTests(unittest.TestCase):
    """RQ-TST-012: the loss is named, and patch 99 is back."""

    def test_nothing_lost(self):
        # Given a right Xpander, When checked, Then the 8 lines say right 10 times and only multi 99 was written
        synth = TimedXpander()
        before = {key: list(value) for key, value in synth.memory.items()}
        text = run(synth)
        self.assertEqual(8, text.count(": right 10"))
        self.assertEqual(before, synth.memory)
        self.assertEqual({(1, 99)}, set(synth.written))

    def test_lost_edit_is_named(self):
        # Given edits never taken, When checked, Then each gesture says edit lost
        self.assertEqual(8, run(FaultyXpander(drops_edits=True)).count(": edit lost 10"))

    def test_comparison_is_named(self):
        # Given SINGLE never taken, When MULTI comes twice, Then the patch is compared, and named so
        self.assertIn("comparing", run(FaultyXpander(ignores_single=True)))

    def test_no_answer_writes_nothing(self):
        # Given an Xpander that is off, When checked, Then it stops before any write
        synth = TimedXpander()
        link = ck.Link(lambda message: None, lambda: [], synth.sleep, synth.clock)
        with self.assertRaises(ck.CheckStopped):
            cm.check(link, 1)


if __name__ == "__main__":
    unittest.main()
