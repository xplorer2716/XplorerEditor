"""Markdown extractor tests: RQ-IDX-003, RQ-IDX-012 (DEC-IDX-008)."""
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "scripts"))

from factlib import markdown  # noqa: E402
from factlib.model import Source, SourceFile  # noqa: E402

DOCUMENT = """# RQ-FMW - Framework

Scope text.

## Transmit worker

- **RQ-FMW-040** - While running, the worker shall scan.
  - *Amended*: one message for each tick.
- **RQ-FMW-041** - When it stops, the queue shall be cleared.

### DEC-FMW-001: Queue

```bash
# not a title
- **RQ-FMW-099** - not an item
```
- plain item
"""


class MarkdownTest(unittest.TestCase):
    """RQ-IDX-012."""

    def extract(self, text):
        """Extracts a document, without the fact of the file (RQ-IDX-012)."""
        with tempfile.TemporaryDirectory() as folder:
            Path(folder, "a.md").write_bytes(text.encode("utf-8"))
            return markdown.extract(SourceFile(Path(folder), "a.md", Source("TST", "Test", ())))[1:]

    def test_sections_and_identified_items_are_facts(self):
        """RQ-IDX-012: Given titles and identified items, When extracted, Then each is a fact with its whole text and lines."""
        facts = {fact.title: fact for fact in self.extract(DOCUMENT)}
        self.assertEqual(list(facts), [
            "RQ-FMW - Framework", "RQ-FMW - Framework > Transmit worker > RQ-FMW-040",
            "RQ-FMW - Framework > Transmit worker > RQ-FMW-041", "Transmit worker > DEC-FMW-001: Queue"])
        item = facts["RQ-FMW - Framework > Transmit worker > RQ-FMW-040"]
        self.assertEqual((item.kind, item.pos), ("item", "lines 7-8"))
        self.assertIn("one message for each tick", item.text)

    def test_code_block_opens_nothing(self):
        """RQ-IDX-012: Given a code block with "#" and an identifier, When extracted, Then it stays in its section."""
        last = self.extract(DOCUMENT)[-1]
        self.assertIn("# not a title", last.text)
        self.assertIn("RQ-FMW-099", last.text)
        self.assertIn("- plain item", last.text)
        self.assertEqual(last.pos, "lines 13-17")

    def test_code_closed_on_its_line_hides_no_title(self):
        """RQ-IDX-012: Given code opened and closed on one line, When extracted, Then the next title opens its section."""
        facts = self.extract("# T\n```MAXIMUM OF 20```\n## Zones\ntext\n````md\n# not a title\n````\n")
        self.assertEqual([fact.title for fact in facts], ["T", "T > Zones"])

    def test_long_section_keeps_exact_line_ranges(self):
        """RQ-IDX-003: Given a long section, When extracted, Then its parts follow each other without loss."""
        lines = [f"line number {number} of the text" for number in range(200)]
        facts = self.extract("# Title\r\n" + "\r\n".join(lines) + "\r\n")
        self.assertGreater(len(facts), 1)
        self.assertEqual("\n".join(fact.text for fact in facts).split("\n"), lines)
        self.assertEqual((facts[0].pos.split("-")[0], facts[-1].pos.split("-")[1]), ("lines 2", "201"))

    def test_rows_of_a_long_table_are_also_facts(self):
        """RQ-IDX-012, RQ-IDX-003: Given a table of more than 3 rows, When extracted, Then each row is a fact with its columns and its line."""
        table = "# Pages\n\n| dec | hex | page |\n| --- | --- | --- |\n" + "".join(f"| {n} | {n:X}H | **LFO {n}**<br>x |\n" for n in range(48, 52))
        section, *rows = self.extract(table)
        self.assertIn("| 49 | 31H |", section.text)
        self.assertEqual([(row.kind, row.pos, row.title, row.text) for row in rows][1],
                         ("row", "line 6", "Pages > 49 31H LFO 49 x", "dec=49; hex=31H; page=LFO 49 x"))
        self.assertEqual(len(rows), 4)

    def test_short_table_and_table_in_code_give_no_row(self):
        """RQ-IDX-012: Given 3 rows, or a table in a code block, When extracted, Then only the section is a fact."""
        short = "| a | b |\n|---|---|\n" + "| 1 | 2 |\n" * 3
        self.assertEqual(len(self.extract("# T\n" + short)), 1)
        self.assertEqual(len(self.extract("# T\n```\n" + short * 3 + "```\n")), 1)


if __name__ == "__main__":
    unittest.main()
