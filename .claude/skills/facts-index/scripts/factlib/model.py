"""Data types shared by the extractors and the registry (RQ-IDX-001, RQ-IDX-003, ADR-IDX-001)."""
from dataclasses import dataclass
from pathlib import Path

INDEX_FOLDER = "_index"


@dataclass(frozen=True)
class Source:
    """One declared source: its trigram, the files it covers, its rights and its reliability (DEC-IDX-003, DEC-IDX-010, DEC-IDX-011, DEC-IDX-012)."""
    tri: str
    title: str
    paths: tuple
    origin: str = ""
    rights: str = ""
    public: bool = False
    reliability: str = ""
    ocr: str = ""
    rows: bool = False
    local: bool = False


@dataclass(frozen=True)
class SourceFile:
    """One file of the facts folder with its declared source (RQ-IDX-001)."""
    root: Path
    rel: str
    source: Source

    @property
    def path(self):
        """Absolute path of the file (RQ-IDX-003)."""
        return self.root / self.rel


@dataclass(frozen=True)
class Draft:
    """One extracted fact, before it gets an identifier (DEC-IDX-004)."""
    key: str
    pos: str
    kind: str
    title: str
    text: str
    ocr: bool = False
