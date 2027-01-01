#!/usr/bin/env python3
"""Unit tests of capture_midi.py (RQ-TST-010), without any MIDI port.

Run:  python juce/tools/capture_midi/test_capture_midi.py
"""
import io
import pathlib
import sys
import unittest

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import capture_midi as cm  # noqa: E402

PAGE_VOLUME = "F0 10 02 0B 67 00 F7"
PAGE_PAN = "F0 10 02 0B 61 00 F7"


def describe(text):
    """RQ-TST-010: meaning of a message written in hexadecimal."""
    return cm.describe(bytes.fromhex(text))


class DescribeTests(unittest.TestCase):
    """RQ-TST-010: each message is explained."""

    def test_page_select(self):
        # Given the selection of page 103, When it is described, Then its name and subpage are given
        self.assertEqual("page 103 VOLUME, subpage 0", describe(PAGE_VOLUME))

    def test_rotary_with_negative_movement(self):
        # Given knob 1 turned by -2 up to 11, When described, Then the movement keeps its sign
        self.assertEqual("knob 1, moved -2, value 11", describe("F0 10 02 0A 00 18 00 7E 01 0B 00 F7"))

    def test_negative_value(self):
        # Given knob 6 on transpose -3, When described, Then the value is negative
        self.assertEqual("knob 6, moved -1, value -3", describe("F0 10 02 0A 00 1D 00 7F 01 7D 01 F7"))

    def test_buttons(self):
        # Given a top then a bottom button, When described, Then the row is named
        self.assertEqual("top button 2, moved 0, value 1", describe("F0 10 02 0A 00 01 00 00 00 01 00 F7"))
        self.assertEqual("bottom button 6, moved 0, value 0", describe("F0 10 02 0A 00 0D 00 00 00 00 00 F7"))

    def test_mode_buttons(self):
        # Given MULTI, then PATCH EDIT 1 with 6, When described, Then every button is named
        self.assertEqual("buttons MULTI", describe("F0 10 02 0D 02 00 F7"))
        self.assertEqual("buttons PATCH EDIT 1, PATCH EDIT 6", describe("F0 10 02 0D 04 01 F7"))

    def test_store_keys_and_dump(self):
        # Given other known messages, When described, Then their numbers are given
        self.assertEqual("store in program 1", describe("F0 10 02 07 01 F7"))
        self.assertEqual("+/- key, value 04H", describe("F0 10 02 0E 04 F7"))
        self.assertEqual("multi patch dump, program 1, 2 data bytes", describe("F0 10 02 01 01 01 41 00 F7"))

    def test_matrix_12_dump_is_named(self):
        # Given the device byte of the Matrix-12, When described, Then it is told apart
        self.assertEqual("multi patch dump (Matrix-12), program 1, 2 data bytes", describe("F0 10 04 01 01 01 41 00 F7"))

    def test_channel_messages(self):
        # Given channel messages, When described, Then channel and numbers are given
        self.assertEqual("program change 21, channel 1", describe("C0 15"))
        self.assertEqual("controller 1, value 64, channel 2", describe("B1 01 40"))

    def test_unknown_or_cut_message(self):
        # Given messages the specification does not describe, When described, Then nothing is guessed
        for text in ("F0 10 02 7E F7", "F0 10 02 0A 00 18 F7", "F0 10 02 F7", "F0 41 02 0B 67 00 F7"):
            with self.subTest(text=text):
                self.assertEqual("unknown", describe(text))


class LogTests(unittest.TestCase):
    """RQ-TST-010: a written message is read back."""

    def test_round_trip(self):
        # Given a message written in the log, When it is read, Then time and bytes are the same
        stream = io.StringIO()
        cm.write_entry(stream, 1.5, bytes.fromhex(PAGE_VOLUME))
        self.assertEqual([(1.5, bytes.fromhex(PAGE_VOLUME))], cm.read_entries(stream.getvalue().splitlines()))

    def test_comments_and_blank_lines_are_skipped(self):
        # Given a comment and an empty line, When read, Then there is no entry
        self.assertEqual([], cm.read_entries(["# input: X", ""]))


class ReportTests(unittest.TestCase):
    """RQ-TST-010: the report is sorted by page."""

    def report(self, *texts):
        """RQ-TST-010: report of messages received at 0, 1, 2... seconds."""
        return cm.make_report([(float(i), bytes.fromhex(t)) for i, t in enumerate(texts)], "Trial")

    def test_edit_is_under_its_page(self):
        # Given a page selected, When a knob is turned, Then the report shows it under this page
        text = self.report("F0 10 02 0D 02 00 F7", PAGE_VOLUME, "F0 10 02 0A 00 18 00 01 00 0B 00 F7")
        before, volume = text.split("## Page 103 VOLUME, subpage 0")
        self.assertIn("buttons MULTI", before.split("## Before any page")[1])
        self.assertIn("knob 1, moved +1, value 11", volume)

    def test_titles_are_unique(self):
        # Given a page visited twice, When reported, Then the two titles differ
        text = self.report(PAGE_VOLUME, PAGE_PAN, PAGE_VOLUME)
        titles = [line for line in text.splitlines() if line.startswith("## ")]
        self.assertEqual(["## Page 103 VOLUME, subpage 0", "## Page 97 PAN, subpage 0",
                          "## Page 103 VOLUME, subpage 0, visit 2"], titles)


class RecordTests(unittest.TestCase):
    """RQ-TST-010: every message received is recorded with its time."""

    def test_messages_are_written_as_they_come(self):
        # Given two messages received, When the capture runs, Then both are in the log with their time from the start
        times = iter([10.0, 10.5, 12.0])
        stream = io.StringIO()
        count = cm.record([bytes.fromhex(PAGE_VOLUME), bytes.fromhex("C0 15")], stream, lambda: next(times))
        self.assertEqual(2, count)
        self.assertEqual([(0.5, bytes.fromhex(PAGE_VOLUME)), (2.0, bytes.fromhex("C0 15"))],
                         cm.read_entries(stream.getvalue().splitlines()))


if __name__ == "__main__":
    unittest.main()
