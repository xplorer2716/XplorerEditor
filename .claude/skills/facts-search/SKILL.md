---
name: facts-search
description: Searches the index of the project's source documents (agnos-process/0.facts - MIDI and SysEx specification of the Oberheim Xpander and Matrix-12, data structures of the single and multi patches, and what was added since) by keyword or FACT identifier. USE FOR - any question on Xpander or Matrix-12 parameters, pages, SysEx messages, dumps, single or multi patches, zones, vibrato; checking what a FACT-XXX-NNN cited in an artifact or in code says, and how far it is proven; finding the fact to cite. Use it before opening any file of agnos-process/0.facts.
---

# Fact search

Implements RQ-IDX-007 and RQ-IDX-015 (ADR-IDX-001). Any Python 3 runs it, with nothing to install. Run it from the project's root:

```
python .claude/skills/facts-search/scripts/search_facts.py page select
python .claude/skills/facts-search/scripts/search_facts.py FACT-MID-118 FACT-XSH-089
```

- **Keywords**: 10 best facts, with identifier, reliability, kind, title, source, position and excerpt. All words are required; when
  no fact holds them all, the output says so and gives facts with some of them. `LFO 2`, `LFO-2` and `LFO2` are the same.
- **Identifiers**: whole text of each fact.
- `--source MID`: one source; the trigrams are in `agnos-process/0.facts/_index/sources.json`.
- `--kind row`: one kind: `section`, `row` (table line), `sysex` (patch), `text`, `file`, `comment`, `item`, or a code symbol (`struct`, `field`...).
- `--limit 30`: more results.
- Exit code: `0` found, `1` nothing found, `2` no index (run the `facts-index` skill).

## Using a fact

- **Look at its reliability first**: `ASSUMED` is a lead to check, never a base for code. Then `documented`, `dumps` (confirmed by real
  dumps), `measured` (tried on the instrument).
- **Cite its identifier** in requirements, decisions, tasks and code comments that rest on it.
- **`OCR` mark**: the text comes from a scan and may be wrong. Read the page before using a value.
- **`RETIRED` mark**: the source no longer holds this fact. Do not cite it; search for its replacement.
- **Two sources that disagree**: the index reports both. Settle it in a requirement or a decision that cites both.
- A long section is split: ask for the next identifier to read on.
