"""Python extractor tests: RQ-IDX-005 (DEC-IDX-009)."""
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "scripts"))

from factlib import code  # noqa: E402
from factlib.model import Source, SourceFile  # noqa: E402

SCRIPT = '''"""Module."""
import os

# Cell size
WIDTH, HEIGHT = 8, 16
RATIO: float = 0.5

@dataclass
class Glyph:
    """One glyph."""
    code: int = 0

    def draw(self):
        inner = 1
        return inner

def main():
    local = 2

if __name__ == "__main__":
    main()
'''


class PythonTest(unittest.TestCase):
    """RQ-IDX-005."""

    def test_classes_functions_and_constants_are_facts(self):
        """RQ-IDX-005: Given a script, When extracted, Then classes, functions and constants are facts, local names are not."""
        with tempfile.TemporaryDirectory() as folder:
            Path(folder, "a.py").write_text(SCRIPT, encoding="utf-8")
            facts = code.extract(SourceFile(Path(folder), "a.py", Source("TST", "Test", ())))[1:]
        self.assertEqual([(fact.title, fact.kind) for fact in facts], [
            ("WIDTH", "variable"), ("HEIGHT", "variable"), ("RATIO", "variable"), ("Glyph", "class"), ("Glyph.code", "variable"),
            ("Glyph.draw", "function"), ("main", "function")])
        self.assertIn("# Cell size", facts[0].text)
        self.assertTrue(facts[3].text.startswith("@dataclass"))


if __name__ == "__main__":
    unittest.main()
