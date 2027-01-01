"""Tests of the mockup of the MULTI tab (RQ-MLT-016). Run: python test_generate_multi_mockup.py"""
import itertools
import unittest
import xml.dom.minidom

import generate_multi_mockup as mockup

SAMPLES = {"6 voices, 3 zones": mockup.XPANDER, "12 voices, 6 zones": mockup.MATRIX_12}


class MultiMockupTest(unittest.TestCase):
    """RQ-MLT-006, RQ-MLT-007, RQ-MLT-016."""

    def test_no_control_overlaps_another(self):
        """RQ-MLT-016: Given 6 or 12 voices, When the tab is laid out, Then no control covers another."""
        for name, sample in SAMPLES.items():
            for a, b in itertools.combinations(mockup.draw(*sample).controls, 2):
                with self.subTest(name, a=a[0], b=b[0]):
                    apart = (a[1] + a[3] <= b[1] or b[1] + b[3] <= a[1] or a[2] + a[4] <= b[2] or b[2] + b[4] <= a[2])
                    self.assertTrue(apart, f"{a} covers {b}")

    def test_no_control_is_cut(self):
        """RQ-MLT-016: Given 6 or 12 voices, When the tab is laid out, Then each control is between the rails."""
        for name, sample in SAMPLES.items():
            for control, x, y, w, h in mockup.draw(*sample).controls:
                with self.subTest(name, control=control):
                    self.assertGreaterEqual(x, mockup.RAIL)
                    self.assertLessEqual(x + w, mockup.WIDTH - mockup.RAIL)
                    self.assertGreaterEqual(y, 0)
                    self.assertLessEqual(y + h, mockup.HEIGHT)

    def test_keyboard_covers_every_note(self):
        """RQ-MLT-007: Given 128 notes, When the keys are placed, Then they go from the left to the right edge."""
        width = (mockup.RIGHT - mockup.LEFT) / 75
        self.assertEqual(mockup.key_edges(0, width)[0], 0)
        self.assertAlmostEqual(mockup.key_edges(127, width)[1], mockup.RIGHT - mockup.LEFT)

    def test_note_names(self):
        """RQ-MLT-006: Given the lowest, the middle and the highest note, When named, Then they are C-2, C3 and G8."""
        self.assertEqual([mockup.note_name(n) for n in (0, 60, 127)], ["C-2", "C3", "G8"])

    def test_voices_share_the_zone_hues_two_by_two(self):
        """RQ-MLT-004: Given 12 voices, When coloured, Then each pair has the hue of the zone of the same rank."""
        self.assertEqual([mockup.voice_hue(i) for i in range(12)], [hue for hue in mockup.ZONE_HUES for _ in range(2)])
        self.assertEqual(len(set(mockup.ZONE_HUES)), 6)

    def test_document_is_valid_xml(self):
        """RQ-MLT-016: Given each sample, When written, Then the SVG can be read."""
        for sample in SAMPLES.values():
            xml.dom.minidom.parseString(mockup.to_svg(mockup.draw(*sample)))


if __name__ == "__main__":
    unittest.main()
