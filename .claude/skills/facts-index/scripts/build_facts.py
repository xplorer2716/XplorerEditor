"""Builds the source fact index of agnos-process/0.facts (FTR-IDX-001, ADR-IDX-001).

Usage: python build_facts.py [--root <facts folder>]
"""
import argparse
import sys
import time
from pathlib import Path

from factlib import extractors, registry
from factlib.model import INDEX_FOLDER
from factlib.sources import UndeclaredFilesError, list_files

DEFAULT_ROOT = "agnos-process/0.facts"
REGISTRY_FILE = "facts.jsonl"
EXIT_OK = 0
EXIT_ERROR = 1


def build(root):
    """Extracts every file, then writes the registry; nothing is written on error (RQ-IDX-001, RQ-IDX-008, RQ-IDX-014)."""
    path = root / INDEX_FOLDER / REGISTRY_FILE
    extracted = [(file, extractors.extract(file)) for file in list_files(root)]
    facts, counts = registry.merge(registry.load(path), extracted)
    return registry.save(path, facts), len(extracted), counts


def main(arguments=None):
    """Command line entry: 0 when done, 1 on error (RQ-IDX-008)."""
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--root", type=Path, default=Path(DEFAULT_ROOT))
    root = parser.parse_args(arguments).root
    start = time.perf_counter()
    try:
        written, files, counts = build(root)
    except (UndeclaredFilesError, ValueError, TypeError, KeyError, OSError) as error:
        print(f"facts-index: nothing written: {error}", file=sys.stderr)
        return EXIT_ERROR
    changes = ", ".join(f"{counts[name]} {name}" for name in ("new", "changed", "unchanged", "newly retired"))
    state = "updated" if written else "unchanged"
    print(f"facts-index: {files} files; facts: {changes}; {REGISTRY_FILE} {state} in {time.perf_counter() - start:.1f} s")
    return EXIT_OK


if __name__ == "__main__":
    sys.exit(main())
