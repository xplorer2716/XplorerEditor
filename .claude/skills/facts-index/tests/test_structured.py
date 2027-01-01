"""Structured extractor tests: RQ-IDX-001, RQ-IDX-003, RQ-IDX-005, RQ-IDX-006 (DEC-IDX-005)."""
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "scripts"))

from factlib import code, extractors, sheet, sysex  # noqa: E402
from factlib.model import Source, SourceFile  # noqa: E402

FIXTURES = Path(__file__).resolve().parents[4] / "juce" / "tests" / "fixtures"
SOURCE = Source("TST", "Test source", ())
ROWS = [["Parameter", "Page", "Value"], ["VCF FREQ", "0AH", 63], ["PAN", "0BH", 7]]


class FolderTest(unittest.TestCase):
    """Base of the tests that write a file (RQ-IDX-001)."""

    def setUp(self):
        """Creates an empty folder (RQ-IDX-001)."""
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.root = Path(folder.name)

    def file(self, name, data=b""):
        """Writes a source file (RQ-IDX-001)."""
        (self.root / name).write_bytes(data)
        return SourceFile(self.root, name, SOURCE)


class CodeTest(FolderTest):
    """RQ-IDX-005."""

    def test_every_declaration_kind_is_extracted(self):
        """RQ-IDX-005: Given each kind of declaration, When extracted, Then each one is a fact."""
        facts = code.extract(self.file("a.cs", (
            "namespace N { class C { int x, y; public int P { get; set; } C() {} void M(int a) {} void M() {}\n"
            "enum E { One, Two } } interface I { } struct S { } delegate void D(); }").encode("utf-8")))
        titles = [fact.title for fact in facts]
        for title in ("C", "C.x", "C.y", "C.P", "C.C", "C.M", "C.E", "C.E.One", "C.E.Two", "I", "S", "D"):
            self.assertIn(title, titles)
        self.assertEqual(titles.count("C.M"), 2)


class SysexTest(FolderTest):
    """RQ-IDX-006."""

    def text(self, data):
        """Text of the fact of a patch file (RQ-IDX-006)."""
        return sysex.extract(self.file("a.syx", bytes(data)))[0].text

    def test_single_patch_gives_its_program_and_name(self):
        """RQ-IDX-006: Given the default patch of the program, When extracted, Then its fact holds type, program, size and name."""
        fact, = sysex.extract(SourceFile(FIXTURES, "single_patch_oberheim.syx", SOURCE))
        self.assertEqual((fact.title, fact.pos), ("OBERHEIM", "bytes 0-405"))
        for part in ("single patch dump, device 02H, program 99, 196 data bytes", "page select 05 00", "406 bytes", "2 messages"):
            self.assertIn(part, fact.text)

    def test_multi_patch_is_described_and_not_interpreted(self):
        """RQ-IDX-006: Given multi patch dumps, When extracted, Then device, program and size are given, without a name."""
        text = self.text([0xF0, 0x10, 0x04, 0x01, 0x01, 0x07, *[0x41, 0x00] * 20, 0xF7])
        self.assertIn("multi patch dump, device 04H, program 7, 20 data bytes", text)

    def test_unknown_and_repeated_messages(self):
        """RQ-IDX-006: Given another maker and repeated messages, When extracted, Then first bytes and count are shown."""
        text = self.text([0xF0, 0x41, 0x35, 0xF7] + [0xF0, 0x10, 0x02, 0x0A, 0x01, 0xF7] * 3)
        self.assertIn("unknown message f0 41 35 f7", text)
        self.assertIn("3 x parameter edit 01", text)


class SheetTest(FolderTest):
    """RQ-IDX-001, RQ-IDX-003."""

    def check(self, name):
        """A row holds every value with its column name (RQ-IDX-001)."""
        facts = {fact.title: fact for fact in sheet.extract(SourceFile(self.root, name, SOURCE))}
        self.assertEqual((facts["PAN"].pos, facts["PAN"].text), ("sheet Pages row 3", "Page=0BH; Value=7"))

    def test_xlsx_row(self):
        """RQ-IDX-001, RQ-IDX-003: Given an XLSX file, When extracted, Then each data row is a fact."""
        from openpyxl import Workbook
        book = Workbook()
        book.active.title = "Pages"
        for row in ROWS:
            book.active.append(row)
        book.save(self.root / "a.xlsx")
        self.check("a.xlsx")

    def test_ods_row(self):
        """RQ-IDX-001, RQ-IDX-003: Given an ODS file, When extracted, Then each data row is a fact."""
        from odf.opendocument import OpenDocumentSpreadsheet
        from odf.table import Table, TableCell, TableRow
        from odf.text import P
        book, table = OpenDocumentSpreadsheet(), Table(name="Pages")
        for values in ROWS:
            row = TableRow()
            for value in values:
                cell = TableCell()
                cell.addElement(P(text=str(value)))
                row.addElement(cell)
            table.addElement(row)
        book.spreadsheet.addElement(table)
        book.save(str(self.root / "a.ods"))
        self.check("a.ods")


class FormatTest(FolderTest):
    """RQ-IDX-001."""

    def test_unknown_format_has_one_fact(self):
        """RQ-IDX-001: Given a file without extractor, When extracted, Then one fact states its existence."""
        fact, = extractors.extract(self.file("a.bin", b"12"))
        self.assertEqual((fact.kind, fact.title), ("file", "a.bin"))
        self.assertIn("2 bytes", fact.text)


if __name__ == "__main__":
    unittest.main()
