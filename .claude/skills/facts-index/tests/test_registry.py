"""Registry core tests: RQ-IDX-001, RQ-IDX-002, RQ-IDX-003, RQ-IDX-008, RQ-IDX-010, RQ-IDX-013 to 015 (DEC-IDX-001, DEC-IDX-003, DEC-IDX-004)."""
import json
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "scripts"))

import build_facts  # noqa: E402
from factlib.sources import UndeclaredFilesError  # noqa: E402

RIGHTS = {"origin": "a place", "rights": "GPL-3.0", "public": True, "reliability": "documented"}
SOURCES = [
    {"tri": "AAA", "title": "Source A", "paths": ["a/*"], **RIGHTS},
    {"tri": "BBB", "title": "Source B", "paths": ["b/*"], **RIGHTS},
]


class RegistryTest(unittest.TestCase):
    """RQ-IDX-001, RQ-IDX-002, RQ-IDX-003, RQ-IDX-008, RQ-IDX-010."""

    def setUp(self):
        """Creates a facts folder with two declared sources (RQ-IDX-001)."""
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.root = Path(folder.name)
        self.registry = self.root / "_index" / "facts.jsonl"
        self.registry.parent.mkdir()
        (self.root / "_index" / "sources.json").write_text(json.dumps(SOURCES), encoding="utf-8")
        self.add("a/m.bin")
        self.add("b/n.bin")

    def add(self, name, data=b"data"):
        """Writes one source file (RQ-IDX-001)."""
        path = self.root / name
        path.parent.mkdir(exist_ok=True)
        path.write_bytes(data)
        return path

    def facts(self):
        """Reads the registry as {source path: fact} (RQ-IDX-003)."""
        lines = self.registry.read_text(encoding="utf-8").splitlines()
        return {fact["src"]: fact for fact in map(json.loads, lines)}

    def test_every_file_gives_a_located_fact(self):
        """RQ-IDX-001, RQ-IDX-003: Given two files, When built, Then each has a fact with its source trigram and position."""
        build_facts.build(self.root)
        facts = self.facts()
        self.assertEqual(facts["a/m.bin"]["id"], "FACT-AAA-001")
        self.assertEqual(facts["b/n.bin"]["id"], "FACT-BBB-001")
        self.assertTrue(all(fact["pos"] for fact in facts.values()))

    def test_added_file_keeps_earlier_identifiers(self):
        """RQ-IDX-002: Given a registry, When a file sorted first is added, Then earlier identifiers do not change."""
        build_facts.build(self.root)
        self.add("a/a.bin")
        build_facts.build(self.root)
        self.assertEqual(self.facts()["a/m.bin"]["id"], "FACT-AAA-001")
        self.assertEqual(self.facts()["a/a.bin"]["id"], "FACT-AAA-002")

    def test_removed_fact_is_retired_and_number_not_reused(self):
        """RQ-IDX-002: Given a removed file, When another is added, Then the old fact is retired and its number stays taken."""
        path = self.add("a/z.bin")
        build_facts.build(self.root)
        path.unlink()
        self.add("a/new.bin")
        build_facts.build(self.root)
        self.assertEqual(self.facts()["a/z.bin"]["status"], "retired")
        self.assertEqual(self.facts()["a/new.bin"]["id"], "FACT-AAA-003")

    def test_restored_file_recovers_its_identifier(self):
        """RQ-IDX-002: Given a retired fact, When its file comes back, Then it is active again with the same identifier."""
        path = self.root / "a/m.bin"
        path.unlink()
        self.add("a/other.bin")
        build_facts.build(self.root)
        self.add("a/m.bin")
        build_facts.build(self.root)
        (self.root / "a/m.bin").unlink()
        build_facts.build(self.root)
        self.add("a/m.bin")
        build_facts.build(self.root)
        self.assertEqual((self.facts()["a/m.bin"]["id"], self.facts()["a/m.bin"]["status"]), ("FACT-AAA-002", "active"))

    def test_undeclared_file_writes_nothing(self):
        """RQ-IDX-008: Given an undeclared file, When built, Then it is named and the registry is unchanged."""
        build_facts.build(self.root)
        before = self.registry.read_bytes()
        self.add("c/lost.bin")
        self.add("a/new.bin")
        with self.assertRaises(UndeclaredFilesError) as raised:
            build_facts.build(self.root)
        self.assertIn("c/lost.bin", str(raised.exception))
        self.assertEqual(self.registry.read_bytes(), before)
        self.assertNotEqual(build_facts.main(["--root", str(self.root)]), 0)

    def test_source_without_rights_or_level_writes_nothing(self):
        """RQ-IDX-013, RQ-IDX-014, RQ-IDX-015: Given a source that lacks a field, or is not public, When built, Then it is named and nothing is written."""
        faults = [{field: None} for field in RIGHTS] + [{"public": False}, {"public": "yes"}, {"reliability": "sure"}, {"origin": " "}]
        for fault in faults:
            with self.subTest(fault):
                broken = {name: value for name, value in {**SOURCES[0], **fault}.items() if value is not None}
                (self.root / "_index" / "sources.json").write_text(json.dumps([broken, SOURCES[1]]), encoding="utf-8")
                with self.assertRaisesRegex(ValueError, "AAA.*" + next(iter(fault))):
                    build_facts.build(self.root)
                self.assertFalse(self.registry.exists())

    def test_local_source_stays_out_of_the_index(self):
        """RQ-IDX-017: Given a source marked local and not public, When built, Then its files are accepted and give no fact."""
        local = {"tri": "CCC", "title": "Source C", "paths": ["c/*"], **RIGHTS, "public": False, "local": True}
        (self.root / "_index" / "sources.json").write_text(json.dumps([*SOURCES, local]), encoding="utf-8")
        self.add("c/kept.bin")
        build_facts.build(self.root)
        self.assertEqual(set(self.facts()), {"a/m.bin", "b/n.bin"})

    def test_source_both_local_and_public_writes_nothing(self):
        """RQ-IDX-017: Given a source marked local and public, When built, Then it is named and nothing is written."""
        both = {**SOURCES[0], "local": True}
        (self.root / "_index" / "sources.json").write_text(json.dumps([both, SOURCES[1]]), encoding="utf-8")
        with self.assertRaisesRegex(ValueError, "AAA.*local"):
            build_facts.build(self.root)
        self.assertFalse(self.registry.exists())

    def test_second_run_is_byte_identical(self):
        """RQ-IDX-010: Given unchanged inputs, When built twice, Then the registry bytes are the same."""
        build_facts.build(self.root)
        before = self.registry.read_bytes()
        build_facts.build(self.root)
        self.assertEqual(self.registry.read_bytes(), before)
        self.assertNotIn(b"\r", before)


if __name__ == "__main__":
    unittest.main()
