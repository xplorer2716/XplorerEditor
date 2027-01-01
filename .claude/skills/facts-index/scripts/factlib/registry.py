"""Fact registry: permanent identifiers and deterministic writing (RQ-IDX-002, RQ-IDX-010, DEC-IDX-001, DEC-IDX-004)."""
import json
from collections import Counter

ACTIVE = "active"
RETIRED = "retired"
CONTENT_FIELDS = ("pos", "kind", "title", "text", "ocr")


def load(path):
    """Reads the earlier facts, or none on the first run (RQ-IDX-002)."""
    if not path.exists():
        return []
    return [json.loads(line) for line in path.read_text(encoding="utf-8").split("\n") if line]


def number(fact):
    """Sequence number of a fact identifier (RQ-IDX-002)."""
    return int(fact["id"].rsplit("-", 1)[1])


def trigram(fact):
    """Source trigram of a fact identifier (DEC-IDX-003)."""
    return fact["id"].split("-")[1]


def with_unique_keys(drafts):
    """Adds an occurrence number to repeated keys of one file (DEC-IDX-004)."""
    seen = Counter()
    for draft in drafts:
        seen[draft.key] += 1
        yield draft.key if seen[draft.key] == 1 else f"{draft.key}~{seen[draft.key]}", draft


def merge(earlier, extracted):
    """Matches extracted drafts with earlier facts, retires the missing ones (RQ-IDX-002).

    `extracted` is an ordered list of (SourceFile, drafts). Returns the facts and the change counts.
    """
    known = {(trigram(fact), fact["src"], fact["key"]): fact for fact in earlier}
    last = Counter()
    for fact in earlier:
        last[trigram(fact)] = max(last[trigram(fact)], number(fact))
    facts, counts = {}, Counter()
    for file, drafts in extracted:
        tri = file.source.tri
        for key, draft in with_unique_keys(drafts):
            old = known.get((tri, file.rel, key))
            if old is None:
                last[tri] += 1
            fact = {
                "id": old["id"] if old else f"FACT-{tri}-{last[tri]:03d}",
                "status": ACTIVE, "src": file.rel, "key": key,
                **{field: getattr(draft, field) for field in CONTENT_FIELDS},
            }
            counts["new" if old is None else "unchanged" if old == fact else "changed"] += 1
            facts[fact["id"]] = fact
    for old in earlier:
        if old["id"] not in facts:
            counts["newly retired"] += old["status"] == ACTIVE
            facts[old["id"]] = {**old, "status": RETIRED}
    return sorted(facts.values(), key=lambda fact: (trigram(fact), number(fact))), counts


def save(path, facts):
    """Writes one line per fact, only when the bytes differ; tells whether it wrote (RQ-IDX-010)."""
    data = "".join(json.dumps(fact, ensure_ascii=False) + "\n" for fact in facts).encode("utf-8")
    if path.exists() and path.read_bytes() == data:
        return False
    path.write_bytes(data)
    return True
