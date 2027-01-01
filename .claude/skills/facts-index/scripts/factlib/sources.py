"""Declared sources and their files (RQ-IDX-001, RQ-IDX-008, RQ-IDX-013, RQ-IDX-014, RQ-IDX-015, DEC-IDX-003, DEC-IDX-010)."""
import json
import re
from fnmatch import fnmatchcase

from .model import INDEX_FOLDER, Source, SourceFile

SOURCES_FILE = "sources.json"
TRIGRAM = re.compile(r"[A-Z]{3}")
RELIABILITY = ("assumed", "documented", "dumps", "measured")


class UndeclaredFilesError(Exception):
    """Files of the facts folder that no source declares (RQ-IDX-008)."""


def _faults(source):
    """What keeps a source out of a public index (RQ-IDX-013, RQ-IDX-014, RQ-IDX-015, RQ-IDX-017)."""
    faults = [f"{field} is missing" for field in ("origin", "rights") if not str(getattr(source, field)).strip()]
    if source.local is True and source.public is True:
        faults.append("local and public are both true: a local source is never published")
    if source.public is not True and source.local is not True:
        faults.append('public is not true: this repository is public, so the document must not be in it')
    if source.reliability not in RELIABILITY:
        faults.append(f"reliability must be one of {', '.join(RELIABILITY)}")
    return faults


def load_sources(root):
    """Reads and checks `_index/sources.json` (DEC-IDX-003, DEC-IDX-010)."""
    entries = json.loads((root / INDEX_FOLDER / SOURCES_FILE).read_text(encoding="utf-8"))
    sources = [Source(**{**entry, "paths": tuple(entry["paths"])}) for entry in entries]
    trigrams = [source.tri for source in sources]
    invalid = [tri for tri in trigrams if not TRIGRAM.fullmatch(tri) or trigrams.count(tri) > 1]
    if invalid:
        raise ValueError(f"invalid or repeated trigrams in {SOURCES_FILE}: {sorted(set(invalid))}")
    faults = [f"{source.tri}: {'; '.join(found)}" for source in sources if (found := _faults(source))]
    if faults:
        raise ValueError(f"sources refused in {SOURCES_FILE}:\n  " + "\n  ".join(faults))
    return sources


def list_files(root):
    """Gives every source file in a fixed order; the first matching source owns it, a local one is left out (RQ-IDX-001, RQ-IDX-008, RQ-IDX-017)."""
    sources = load_sources(root)
    names = sorted(
        path.relative_to(root).as_posix() for path in root.rglob("*")
        if path.is_file() and path.relative_to(root).parts[0] != INDEX_FOLDER)
    files, undeclared = [], []
    for name in names:
        owner = next((s for s in sources if any(fnmatchcase(name, pattern) for pattern in s.paths)), None)
        if owner is None:
            undeclared.append(name)
        elif owner.local is not True:
            files.append(SourceFile(root, name, owner))
    if undeclared:
        raise UndeclaredFilesError(f"files declared by no source of {SOURCES_FILE}:\n  " + "\n  ".join(undeclared))
    return files
