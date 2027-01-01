#!/usr/bin/env python3
"""Checks of the user manual that need neither Pandoc nor Typst (RQ-DOC-001, RQ-DOC-002).

Adapted from SuperJX, same owner and licence: tests/manual/build_manual_tests.py.

Run:  python docs/manual/tools/test_build_manual.py
"""
import pathlib
import sys
import tempfile
import unittest

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import build_manual  # noqa: E402  the folder comes first

ROOT = build_manual.ROOT
FOLDER = pathlib.PurePosixPath("docs/manual")

# Texts of the program that the manual quotes (RQ-DOC-001)
QUOTED = [
    "Synth output", "Synth input", "Automation input", "(none)", "MIDI channel", "Synth type", "SysEx transmit delay (ms)",
    "Default patch number", "Smart all notes off", "MIDI automation table", "Reset all to unassigned", "Export as HTML", "None",
    "Reset to defaults", "Randomize all", "Free", "SameNote", "Third", "Fifth", "Seventh", "Octave", "Ninth", "Eleventh", "Digital", "Analog",
    "Organ", "Strings", "Percusive", "Percusive with release", "FM", "Noise", "Sync", "Amount", "Quantize", "source & dest.",
    "VCO frequency", "VCO detune", "VCA2 envelope", "VCO2 random", "Matrix random", "Log severity", "Off", "Verbose", "Log MIDI I/O", "Browse...",
    "New", "Open", "Save", "Exit", "Previous", "Next", "Go to patch...", "Randomize", "Rename", "Store", "Synchronize", "Full screen", "Settings",
    "Single patches...", "Extract all single patches from file", "Backup/Restore...", "Backup all data", "Restore all data", "Tune Request",
    "Piano keyboard", "Test display", "Xplorer help", "Check for new releases", "Go to website", "About...", "Copy Page", "Paste Page",
    "Use the synthesizer's", "Send the project's", "Later", "OK", "Cancel", "Ctrl+N", "Ctrl+O", "Ctrl+S", "Ctrl+G", "F1", "F4", "F5", "F6", "F7",
    "F8", "F9", "F10", "F12",
]
# Parts of a message, found inside a longer text of the program
QUOTED_PARTS = ["is not available", "is already used by another Xplorer plugin", "The synthesizer did not answer"]


def program() -> str:
    """The source code of the application and of the plugin (RQ-DOC-001)."""
    return "\n".join(path.read_text(encoding="utf-8") for path in sorted((ROOT / "juce" / "app").rglob("*.[ch]pp")))


class Source(unittest.TestCase):
    """The manual of the project (RQ-DOC-001)."""

    def setUp(self):
        self.text = (ROOT / build_manual.SOURCE).read_text(encoding="utf-8")

    def test_given_the_manual_then_its_pictures_and_links_exist(self):
        """RQ-DOC-001"""
        build_manual.check_links(self.text)
        text = build_manual.with_markdown_pictures(self.text)
        self.assertNotIn("<img", text)
        self.assertGreater(len(build_manual.pictures_of(text, FOLDER, ROOT)), 0)

    def test_given_a_text_of_the_interface_then_the_program_has_it(self):
        """RQ-DOC-001"""
        code = program()
        for quoted in QUOTED:
            with self.subTest(quoted):
                self.assertIn(quoted, self.text, "not in the manual")
                self.assertIn(f'"{quoted}"', code, "not in the program")
        for part in QUOTED_PARTS:
            with self.subTest(part):
                self.assertIn(part, self.text, "not in the manual")
                self.assertIn(part, code, "not in the program")

    def test_given_the_manual_then_every_word_of_the_index_is_found(self):
        """RQ-DOC-002"""
        self.assertEqual("# Xplorer User Manual", next(line for line in self.text.split("\n") if line.startswith("#")))
        marked = build_manual.with_index_marks(self.text)
        for word in build_manual.INDEX:
            with self.subTest(word):
                self.assertIn(f'#metadata("{word}")', marked)


class Index(unittest.TestCase):
    """Marks of the index (RQ-DOC-002)."""

    def setUp(self):
        self.mark = build_manual.mark_of("Cubase")

    def test_given_a_word_twice_in_a_chapter_then_it_is_marked_once(self):
        """RQ-DOC-002"""
        text = "## One\n\nUse Cubase.\nCubase again.\n\n```\nCubase\n```\n\n## Other\n\nCubase there."
        self.assertEqual(text.replace("Use Cubase.", f"Use {self.mark}Cubase.").replace("Cubase there.", f"{self.mark}Cubase there."),
                         build_manual.with_index_marks(text))

    def test_given_a_word_in_a_title_then_the_next_line_has_the_mark(self):
        """RQ-DOC-002"""
        self.assertEqual(f"## Cubase\n\n1. {self.mark}First line.\nCubase.",
                         build_manual.with_index_marks("## Cubase\n\n1. First line.\nCubase."))

    def test_given_a_word_in_a_table_then_its_row_has_the_mark(self):
        """RQ-DOC-002"""
        self.assertEqual(f"| A | B |\n|---|---|\n| {self.mark}Cubase | none |",
                         build_manual.with_index_marks("| A | B |\n|---|---|\n| Cubase | none |"))


class Faults(unittest.TestCase):
    """What the command refuses (RQ-DOC-002)."""

    def test_given_a_missing_picture_then_it_is_named(self):
        """RQ-DOC-002"""
        with tempfile.TemporaryDirectory() as root:
            with self.assertRaisesRegex(build_manual.ManualError, "images/none.svg"):
                build_manual.pictures_of("![Nothing](images/none.svg)", FOLDER, pathlib.Path(root))

    def test_given_a_link_to_a_missing_chapter_then_it_is_named(self):
        """RQ-DOC-002"""
        build_manual.check_links("# What is a port?\n\nSee [there](#what-is-a-port).")
        with self.assertRaisesRegex(build_manual.ManualError, "#nowhere"):
            build_manual.check_links("# Here\n\nSee [there](#nowhere).")

    def test_given_a_picture_then_typst_finds_it_from_the_root(self):
        """RQ-DOC-002, DEC-DOC-002"""
        with tempfile.TemporaryDirectory() as name:
            root = pathlib.Path(name)
            (root / "docs/assets").mkdir(parents=True)
            (root / "docs/manual").mkdir()
            (root / "docs/assets/one.jpg").write_bytes(b"")
            self.assertEqual("![One](/docs/assets/one.jpg)",
                             build_manual.with_root_pictures("![One](../assets/one.jpg)", FOLDER, root))


if __name__ == "__main__":
    unittest.main()
