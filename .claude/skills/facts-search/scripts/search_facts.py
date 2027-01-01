"""Searches the source fact index by identifier or keywords (RQ-IDX-007, RQ-IDX-015, ADR-IDX-001). Standard library only.

Usage: python search_facts.py [--source TRI] [--kind KIND] [--limit N] <words or FACT identifiers>
"""
import argparse
import contextlib
import hashlib
import json
import os
import re
import sqlite3
import sys
from pathlib import Path

DEFAULT_ROOT = "agnos-process/0.facts"
INDEX_FOLDER = "_index"
REGISTRY_FILE = "facts.jsonl"
SOURCES_FILE = "sources.json"
CACHE_FOLDER = "cache"
CACHE_VERSION = 1
DEFAULT_LIMIT = 10
EXCERPT_LENGTH = 240
EXIT_FOUND = 0
EXIT_NOTHING = 1
EXIT_ERROR = 2
ACTIVE = "active"
ASSUMED = "assumed"
IDENTIFIER = re.compile(r"FACT-[A-Z]{3}-\d{3,}")
SPACED_NUMBER = re.compile(r"\b([A-Za-z]{2,})[ -](\d{1,2})\b")
JOINED_NUMBER = re.compile(r"\b([A-Za-z]{2,})(\d{1,2})\b")
CASE_CHANGE = re.compile(r"(?<=[a-z])(?=[A-Z])")
REPEATED_LETTER = re.compile(r"([^\W\d_])\1")
SCHEMA = """
CREATE TABLE facts (id TEXT PRIMARY KEY, data TEXT);
CREATE VIRTUAL TABLE words USING fts5(id UNINDEXED, title, body, src, tokenize = 'porter unicode61 remove_diacritics 2');
"""
SEARCH = "SELECT id FROM words WHERE words MATCH ? ORDER BY bm25(words, 0, 5, 1, 0.5), rowid"


def plain(text):
    """Same form for spelling variants such as "Cuttoff" and "cutoff" (RQ-IDX-007)."""
    return REPEATED_LETTER.sub(r"\1", text.lower())


def indexed(text):
    """Text with its writing variants added: "DCO 1" and "DCO1", "ToneName" and "Tone Name" (RQ-IDX-007)."""
    variants = [f"{word}{number}" for word, number in SPACED_NUMBER.findall(text)]
    variants += [f"{word} {number}" for word, number in JOINED_NUMBER.findall(text)]
    variants += [CASE_CHANGE.sub(" ", word) for word in re.findall(r"\w+", text) if CASE_CHANGE.search(word)]
    return plain(" ".join([text, *variants]))


def words_of(query):
    """Search words of a query (RQ-IDX-007)."""
    return re.findall(r"[^\W_]+", plain(query))


def build_cache(registry, path):
    """Builds the search database in a private file, then gives it its name: agents may run at the same time (DEC-IDX-002)."""
    path.parent.mkdir(exist_ok=True)
    draft = path.with_suffix(f".{os.getpid()}.tmp")
    draft.unlink(missing_ok=True)
    facts = [json.loads(line) for line in registry.decode("utf-8").split("\n") if line]
    with contextlib.closing(sqlite3.connect(draft)) as database, database:
        database.executescript(SCHEMA)
        database.executemany("INSERT INTO facts VALUES (?, ?)", ((fact["id"], json.dumps(fact)) for fact in facts))
        database.executemany("INSERT INTO words VALUES (?, ?, ?, ?)", (
            (fact["id"], indexed(fact["title"]), indexed(fact["text"]), indexed(fact["src"]))
            for fact in facts if fact["status"] == ACTIVE))
    try:
        os.replace(draft, path)
    except PermissionError:  # another agent built and opened the same cache first
        draft.unlink()
    for old in path.parent.glob("*.db"):
        if old != path:
            with contextlib.suppress(OSError):  # still open in another agent: a later build removes it
                old.unlink()


def open_cache(root):
    """Opens the search database that matches the registry (DEC-IDX-002)."""
    registry = (root / INDEX_FOLDER / REGISTRY_FILE).read_bytes()
    digest = hashlib.sha256(registry).hexdigest()[:16]
    path = root / INDEX_FOLDER / CACHE_FOLDER / f"facts-{digest}-{CACHE_VERSION}.db"
    if not path.exists():
        build_cache(registry, path)
    return sqlite3.connect(path)


def fetch(database, identifier):
    """Reads one fact, or nothing (RQ-IDX-007)."""
    row = database.execute("SELECT data FROM facts WHERE id = ?", (identifier,)).fetchone()
    return json.loads(row[0]) if row else None


def reliabilities(root):
    """Reliability of each source, by trigram; an assumption stands out (RQ-IDX-015, DEC-IDX-011)."""
    sources = json.loads((root / INDEX_FOLDER / SOURCES_FILE).read_text(encoding="utf-8"))
    levels = {source["tri"]: source.get("reliability", "") for source in sources}
    return {trigram: level.upper() if level == ASSUMED else level for trigram, level in levels.items()}


def find(database, words, source, kind):
    """Best facts first, of all sources or one, each with the identifiers of its copies, and whether all words were required (RQ-IDX-007)."""
    for operator in ("AND", "OR"):
        expression = f" {operator} ".join(f'"{word}"' for word in words)
        groups = {}
        for (identifier,) in database.execute(SEARCH, (expression,)):
            fact = fetch(database, identifier)
            if source in ("", identifier.split("-")[1]) and kind in ("", fact["kind"]):
                groups.setdefault((fact["title"], fact["text"]), []).append(fact)
        if groups:
            return list(groups.values()), operator == "AND"
    return [], True


def excerpt(text, words):
    """The line that holds the most search words, with what follows (RQ-IDX-007)."""
    lines = text.split("\n")
    best = max(range(len(lines)), key=lambda number: (sum(word in indexed(lines[number]) for word in words), -number))
    shown = " / ".join(lines[best:])
    return ("… " if best else "") + (shown if len(shown) <= EXCERPT_LENGTH else shown[:EXCERPT_LENGTH] + "…")


def header(fact, levels):
    """Identifier, reliability, marks, title, source and position on one line (RQ-IDX-003, RQ-IDX-009, RQ-IDX-015)."""
    level = levels.get(fact["id"].split("-")[1], "")
    marks = "".join([f" {level}" * bool(level), " RETIRED" * (fact["status"] != ACTIVE), " OCR" * fact["ocr"]])
    return f"{fact['id']}{marks} [{fact['kind']}] {fact['title']} ({fact['src']}, {fact['pos']})"


def show(database, identifiers, levels):
    """Prints whole facts; tells whether all exist (RQ-IDX-007)."""
    facts = [(identifier, fetch(database, identifier)) for identifier in identifiers]
    for identifier, fact in facts:
        print(f"{header(fact, levels)}\n{fact['text']}\n" if fact else f"{identifier}: nothing found")
    return all(fact for _, fact in facts)


def main(arguments=None):
    """Command line entry: 0 when found, 1 when nothing is found, 2 on error (RQ-IDX-007)."""
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("query", nargs="+")
    parser.add_argument("--source", default="", help="trigram of a source, listed in _index/sources.json")
    parser.add_argument("--kind", default="", help="section, row, sysex, file, text, class, method, field...")
    parser.add_argument("--limit", type=int, default=DEFAULT_LIMIT)
    parser.add_argument("--root", type=Path, default=Path(DEFAULT_ROOT))
    options = parser.parse_args(arguments)
    query = " ".join(options.query)
    try:
        levels = reliabilities(options.root)
        database = open_cache(options.root)
    except OSError as error:
        print(f"facts-search: {error}; run the facts-index skill first", file=sys.stderr)
        return EXIT_ERROR
    with contextlib.closing(database):
        identifiers = IDENTIFIER.findall(query)
        if identifiers:
            return EXIT_FOUND if show(database, identifiers, levels) else EXIT_NOTHING
        words = words_of(query)
        groups, complete = find(database, words, options.source, options.kind) if words else ([], True)
    if not groups:
        print(f"nothing found for: {query}")
        return EXIT_NOTHING
    if not complete:
        print("no fact holds all the words; facts with some of them:")
    for first, *copies in groups[:options.limit]:
        same = f"\n  same content: {', '.join(copy['id'] for copy in copies)}" if copies else ""
        print(f"{header(first, levels)}\n  {excerpt(first['text'], words)}{same}")
    if len(groups) > options.limit:
        print(f"{options.limit} of {len(groups)} results; refine the words, or use --source, --kind or --limit")
    return EXIT_FOUND


if __name__ == "__main__":
    sys.stdout.reconfigure(encoding="utf-8")
    sys.exit(main())
