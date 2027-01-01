#!/usr/bin/env python3
"""Unit tests of check_multi.py (RQ-TST-011), on a simulated Xpander.

Run:  python juce/tools/capture_midi/test_check_multi.py
"""
import pathlib
import sys
import unittest

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import check_multi as ck  # noqa: E402

SINGLE_VALUES = 196


class FakeXpander:
    """RQ-TST-011: memory, edit buffer and selection, as far as they are known or supposed."""

    def __init__(self, **faults):
        self.faults = faults
        self.now = 0.0
        self.answers = []
        self.written = []
        self.memory = {}
        for program in range(100):
            self.memory[0, program] = [program] * SINGLE_VALUES
            self.memory[1, program] = [0] * 50 + [65 + program % 20] * 8
        self.program, self.voice, self.page = 0, None, (0x20, 0)
        self.edited = list(self.memory[1, 0])
        self.single_mode, self.comparing = self.faults.get("starts_in_single", False), False
        self.refused = 0

    def clock(self):
        """RQ-TST-011: simulated time."""
        return self.now

    def sleep(self, seconds):
        """RQ-TST-011: simulated wait."""
        self.now += seconds

    def poll(self):
        """RQ-TST-011: messages waiting."""
        answers, self.answers = self.answers, []
        return answers

    def dump(self, key):
        """RQ-TST-011: dump of a stored patch."""
        values = list(self.memory[key])
        if key == (0, 0) and self.page != (0x20, 0):
            values[103] = 25  # FACT-MSR-071: depends on the page shown
        return ck.make_dump(*key, values)

    def send(self, message):
        """RQ-TST-011: act on a message."""
        if message[0] & 0xF0 == 0xC0:
            self.change_program(message[1])
            return
        command, data = message[3], message[4:-1]
        if command == 0x02:
            keys = sorted(self.memory)
            self.answers += [self.dump(key) for key in keys[:self.faults.get("dumps", 200)]]
        elif command == 0x00:
            self.answers += [bytes.fromhex("F010020A00F7"), self.dump((data[0], data[1]))]
        elif command == 0x01:
            self.written.append((data[0], data[1]))
            self.memory[data[0], data[1]] = ck.values_of(message)
        elif command == 0x07:
            self.store(data[0])
        elif command == 0x0B:
            self.page = (data[0], data[1])
        elif command == 0x0D:
            self.press(data[0] | data[1] << 7)
        elif command == 0x0A:
            if self.faults.get("breaks"):
                raise OSError("port lost")
            self.edit(data)

    def press(self, bits):
        """RQ-TST-011: MULTI again on an edited multi patch compares it with the stored one (FACT-OWM-087)."""
        if bits == 1:
            self.single_mode, self.voice, self.comparing = True, None, False
        elif bits == 2 and not self.faults.get("multi_ignored"):
            if self.single_mode or self.voice is not None:
                self.single_mode, self.voice = False, None
            elif self.edited != self.memory[1, self.program]:
                self.comparing = not self.comparing
        elif bits >= 4:
            self.voice = bits.bit_length() - 3

    def change_program(self, number):
        """RQ-TST-011: a multi patch, or the single patch of the selected voice; refused while comparing (FACT-OWM-216)."""
        if self.comparing:
            self.refused += 1
        elif self.single_mode:
            pass
        elif self.voice is None:
            self.program, self.edited = number, list(self.memory[1, number])
        else:
            self.edited[44 + self.voice] = number

    def store(self, number):
        """RQ-TST-011: the multi patch, or the sound of the selected voice; refused while comparing (FACT-OWM-216)."""
        if self.comparing:
            self.refused += 1
        elif self.voice is None and not self.single_mode:
            self.written.append((1, number))
            self.memory[1, number] = list(self.edited)
        else:
            self.written.append((0, number))
            self.memory[0, number] = [7] * SINGLE_VALUES

    def edit(self, data):
        """RQ-TST-011: knobs by movement, buttons by value, except on the pan."""
        control, moved, value = data[1], data[3] | data[4] << 7, data[5] | data[6] << 7
        for edit in ck.EDITS:
            if (edit.page, edit.subpage) != self.page:
                continue
            if edit.button and control == edit.control:
                self.edited[edit.index] = value
            elif not edit.button and control == ck.FIRST_KNOB + edit.control:
                self.edited[edit.index] = (self.edited[edit.index] + moved) & 0xFF
            elif not edit.button and control == ck.FIRST_BUTTON + edit.control and edit.page != 97:
                self.edited[edit.index] = value


def run(synth, answer="11"):
    """RQ-TST-011: whole check on a simulated synthesizer."""
    link = ck.Link(synth.send, synth.poll, synth.sleep, synth.clock)
    saved = []
    results = ck.check(link, saved.append, lambda question: answer)
    return results, saved


class MessageTests(unittest.TestCase):
    """RQ-TST-011: messages sent."""

    def test_dump_round_trip(self):
        # Given 58 values, one above 127, When put in a dump, Then the size is right and the values come back
        values = list(range(57)) + [253]
        message = ck.make_dump(1, 99, values)
        self.assertEqual(123, len(message))
        self.assertEqual(values, ck.values_of(message))

    def test_edits_match_the_capture(self):
        # Given messages seen from the Xpander (FACT-MSR-042), When built here, Then they are the same
        self.assertEqual("f010020a001d007f010000f7", ck.make_edit(0x1D, -1, 0).hex())
        self.assertEqual("f010020a00080000000b00f7", ck.make_edit(0x08, 0, 11).hex())

    def test_base_and_targets_are_valid(self):
        # Given the edits, When applied, Then each one changes its value, and no value is edited twice
        self.assertEqual(ck.MULTI_VALUES, len(ck.BASE))
        self.assertEqual(len(ck.EDITS), len({edit.index for edit in ck.EDITS}))
        self.assertTrue(all(edit.delta for edit in ck.EDITS))


class CheckTests(unittest.TestCase):
    """RQ-TST-011: results and protection of the memory."""

    def test_everything_accepted(self):
        # Given a synthesizer that follows the specification, When checked, Then the results say so and the memory is back
        synth = FakeXpander()
        before = {key: list(value) for key, value in synth.memory.items()}
        results, saved = run(synth)
        text = "\n".join(results)
        self.assertEqual(52200, len(saved[0]))
        self.assertIn("Request of one multi patch: right", text)
        self.assertIn("Multi dump stored as sent, without a store: right", text)
        self.assertIn("Edits not stored in the patch requested: no", text)
        self.assertIn("Single patch of a voice by program change: right", text)
        self.assertIn("0E 04 from program 10 gives: 11", text)
        self.assertIn("Memory at the end: equal to the saved one", text)
        self.assertEqual(before, synth.memory)

    def test_never_stores_while_comparing(self):
        # Given a synthesizer in multi or single mode, When checked, Then no store nor program change is refused
        for single in (False, True):
            with self.subTest(starts_in_single=single):
                synth = FakeXpander(starts_in_single=single)
                results, _ = run(synth)
                self.assertEqual(0, synth.refused)
                self.assertIn("VOLUME 1: right", "\n".join(results))

    def test_page_shown_does_not_look_like_a_change(self):
        # Given single patch 00 whose dump depends on the page shown, When checked, Then the memory is found equal
        results, _ = run(FakeXpander())
        self.assertIn("Memory at the end: equal to the saved one", "\n".join(results))

    def test_refused_way_is_reported(self):
        # Given a pan that ignores the buttons, When checked, Then only this way is reported as ignored
        results, _ = run(FakeXpander())
        pan = [line for line in results if "PAN 1" in line]
        self.assertEqual(3, len(pan))
        self.assertIn("right", pan[0])
        self.assertIn("ignored", pan[1])

    def test_only_multi_99_is_written(self):
        # Given a right synthesizer, When checked, Then no other patch is ever written
        synth = FakeXpander()
        run(synth)
        self.assertEqual({(1, 99)}, set(synth.written))

    def test_incomplete_save_writes_nothing(self):
        # Given 150 dumps received instead of 200, When checked, Then it stops before any write
        synth = FakeXpander(dumps=150)
        with self.assertRaises(ck.CheckStopped):
            run(synth)
        self.assertEqual([], synth.written)

    def test_single_patch_overwritten_is_repaired(self):
        # Given a synthesizer that ignores MULTI with a voice selected, When a store writes single patch 99, Then it stops and repairs
        synth = FakeXpander(multi_ignored=True)
        before = {key: list(value) for key, value in synth.memory.items()}
        results, _ = run(synth)
        self.assertIn("STOPPED", "\n".join(results))
        self.assertEqual(before, synth.memory)

    def test_lost_port_still_restores(self):
        # Given an error in the middle, When the check ends, Then multi patch 99 is back
        synth = FakeXpander(breaks=True)
        before = {key: list(value) for key, value in synth.memory.items()}
        results, _ = run(synth)
        self.assertIn("STOPPED", "\n".join(results))
        self.assertEqual(before, synth.memory)


if __name__ == "__main__":
    unittest.main()
