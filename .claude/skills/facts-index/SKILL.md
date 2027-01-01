---
name: facts-index
description: Rebuilds the index of the project's source documents (agnos-process/0.facts), where every piece of information has a permanent FACT-XXX-NNN identifier, its place and its reliability. USE FOR - a document to add, change or remove in agnos-process/0.facts (manual, PDF, scan, web page, spreadsheet, code, .syx dump, measures on the instrument); the facts-search skill reporting that there is no index; improving an extractor. Not for searching - use facts-search.
---

# Fact index

Implements FTR-IDX-001 (ADR-IDX-001). Ported from SuperJX. Never edit `facts.jsonl` by hand.

## This repository is public

**A document put in `0.facts/` is published at the next push.** Before copying one, ask the owner for its origin and its rights. A manual of a
manufacturer, or any file of the private repository `OberheimXpanderKnowledgeBase`, is not publishable without the owner's explicit
agreement. Never write `"public": true` without it: declare the document `local` instead. The generator checks the declaration, not the truth of it, and does not stop a commit.

## Procedure

Run from the project's root. `<python>` is `.claude/skills/facts-index/.venv/Scripts/python` on Windows, `.claude/skills/facts-index/.venv/bin/python` elsewhere.

1. If the environment does not exist, create it:
   ```
   python -m venv .claude/skills/facts-index/.venv
   <python> -m pip install -r .claude/skills/facts-index/requirements.txt
   ```
2. Copy the document into a folder of `agnos-process/0.facts/`, then declare it in `_index/sources.json`:

   | Field | Value |
   |---|---|
   | `tri` | Unused trigram, 3 capitals |
   | `title`, `paths` | Name, and patterns of its files; the first source that matches owns a file |
   | `origin` | Address and version, or the person who gave it |
   | `rights` | Licence, holder or permission |
   | `public` | `true` only if it may be published |
   | `local` | Optional. `true`, with `public` at `false`, for a document never published: add it to `.gitignore` too; no fact comes from it (RQ-IDX-017) |
   | `reliability` | `assumed` not checked; `documented` official or reworked document; `dumps` confirmed by real dumps; `measured` tried on the instrument |
   | `ocr` | Optional. Tesseract language (`eng`, `fra`) for a scan or a photograph |
   | `rows` | Optional. `true` when each line of the document is a table row |

3. Run `<python> .claude/skills/facts-index/scripts/build_facts.py`.
   - Exit code `0`: it prints the numbers of new, changed, unchanged and newly retired facts.
   - Exit code `1`: nothing is written in the index; the message names the files or the sources refused.
4. For each changed or retired fact, search its identifier in the project and check what cites it.
5. Commit the document, `sources.json`, `facts.jsonl` and `_index/text/` together.

Tesseract must be on the `PATH` only to convert a new or changed scan.

## Findings of our own

What is learned from dumps or on the instrument goes into a Markdown file, one titled section for each finding, with the way it was obtained. One
source for each level: never put a measure and an assumption in the same one.

## Rules of the identifiers

- An identifier belongs to a source file and a place in it. A corrected text keeps it.
- Renaming a file or a heading retires its facts and creates new ones.
- A reading error of a scan is corrected in `_index/text/`, then the generator is run: the text is kept as long as its source is unchanged.

## Files

| Path | Role |
|---|---|
| `agnos-process/0.facts/_index/sources.json` | Declared sources, edited by hand |
| `agnos-process/0.facts/_index/facts.jsonl` | The facts, one per line, versioned |
| `agnos-process/0.facts/_index/text/` | Text of converted documents, versioned |
| `agnos-process/0.facts/_index/cache/` | Search database, rebuilt by `facts-search`, not versioned |
| `scripts/factlib/extractors.py` | Extractor of each file format: add a new format here |
| `tests/` | Run each file with `<python>` after any change |
