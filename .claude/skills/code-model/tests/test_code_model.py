"""Tests of the code-model skill (RQ-QLT-020, TASK-VST-001).

Run:  <python> -m unittest discover .claude/skills/code-model/tests
"""
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "scripts"))
from code_model import CodeBase  # noqa: E402

SAMPLE = b"""#include "other.hpp"
#include <vector>
namespace demo {
    int counter = 0;
    constexpr int LIMIT = 3;
    int helper(int value);
    class Port { public: virtual void send() = 0; };
    class Engine : public Port {
    public:
        // Implements [RQ-ABC-001]
        void send() override { static int calls = 0; static const int MAX = 2; helper(calls); }
    private:
        std::unique_ptr<Port> _next;
        Port& _peer;
        static Engine* instance;
    };
    void run() { helper(counter); }
}
"""


class CodeModelTests(unittest.TestCase):
    """RQ-QLT-020: structure of C++ sources read from their syntax tree."""

    def setUp(self):
        """Given a Git repository with one tracked and one ignored C++ file (RQ-QLT-020)."""
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        root = Path(folder.name)
        (root / "src").mkdir()
        (root / "src/demo.cpp").write_bytes(SAMPLE)
        (root / "src/build").mkdir()
        (root / "src/build/generated.cpp").write_bytes(b"class Generated {};")
        (root / ".gitignore").write_text("build/\n")
        subprocess.run(["git", "init", "-q", str(root)], check=True)
        self.code = CodeBase(root, ["src"])

    def test_ignored_files_are_left_out(self):
        """When the files are listed, then only the tracked ones are (RQ-QLT-020)."""
        self.assertEqual(["src/demo.cpp"], self.code.paths())

    def test_types_and_relations(self):
        """When the types are read, then their bases and members are known (RQ-QLT-020)."""
        types = {each.name: each for each in self.code.types()}
        self.assertEqual({"Port", "Engine"}, set(types))
        self.assertEqual(["Port"], types["Engine"].bases)
        self.assertIn(("owns", "Port"), types["Engine"].members)
        self.assertIn(("refers", "Port"), types["Engine"].members)

    def test_uses_name_the_enclosing_function(self):
        """When a name is looked for, then each use gives its line and its function (RQ-QLT-020)."""
        uses = [(use.line, use.function) for use in self.code.uses("helper")]
        self.assertEqual([(6, ""), (11, "send"), (17, "run")], uses)

    def test_mutable_globals_exclude_constants_and_functions(self):
        """When the shared state is listed, then constants and functions are left out (RQ-QLT-020)."""
        self.assertEqual(["counter", "calls", "instance"], [each.name for each in self.code.mutable_globals()])

    def test_includes(self):
        """When the includes are read, then project and library headers are listed (RQ-QLT-020)."""
        self.assertEqual({"src/demo.cpp": ["other.hpp", "<vector>"]}, self.code.includes())


if __name__ == "__main__":
    unittest.main()
