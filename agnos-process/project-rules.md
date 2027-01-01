# Project rules

Added to the AGNOS process.

## Facts and knowledge (RQ-IDX-015)

- `agnos-process/0.facts/` holds the **facts**: source documents given as input, to rely on, within the reliability each fact carries.
- `agnos-process/4.knowledge/` holds the **knowledge** sheets, `KB-<TRI>-<subject>.md`: data inferred or deduced, **not verified**.
- No requirement, decision or code rests on a knowledge sheet alone: confirm the point first by a fact, a dump or a test on the instrument.
- A new sheet goes into `4.knowledge/`, never into `1.requirements/`.
- **References go one way**: a sheet may cite facts, process artifacts and code; no fact, requirement, decision or plan cites a sheet.

## Knowledge wiki (RQ-IDX-016)

Three layers: the sources (`0.facts/`, never rewritten), the wiki (`4.knowledge/`, kept up to date by the agent), these rules.

- **Page**: one subject, `KB-<TRI>-<subject>.md`, with a header `type` (`overview`, `entity`, `concept`, `procedure`, `analysis`), `synth`
  (`Xpander`, `Matrix-12`, `both`, `none`), `sources`, `updated`. Link the other pages with relative Markdown links; cite the facts.
- **Never give a result of the Xpander as valid for the Matrix-12**: no Matrix-12 is available to check it.
- **Ingest** (new fact, capture or answer of the owner): update every page it touches, correct what it contradicts, then `index.md` and `log.md`.
- **Query**: read `index.md` first, then the pages. An answer worth keeping becomes a page.
- **Check**, at the end of a session that changed the wiki: contradictions, points proven since, pages without link, dead links.
- `index.md`: one line per page. `log.md`: added to, never rewritten, `## [<date>] <ingest|query|check|structure> | <subject>`.

## Source facts (FTR-IDX-001, ADR-IDX-001)

- `agnos-process/0.facts/` holds the source documents, cited by permanent identifiers `FACT-<TRI>-<NNN>`: `<TRI>` is the source. These
  identifiers are not in `process.idx.md`.
- **This repository is public**: no document enters `0.facts/` without its origin, its rights and the owner's agreement to publish it. Otherwise,
  declare it `local` in sources.json and add it to .gitignore: it stays on the computer, outside Git and the index (RQ-IDX-017).
- Search with the `facts-search` skill before opening a file of `0.facts/`.
- Cite the facts used, in `Rationale`, `Dependencies` or a code comment, beside the requirement identifier, never instead of it.
- No requirement on a format, a message or a value rests on an `ASSUMED` fact alone: confirm it first with dumps or on the instrument.
- **Measured means tried**: a `measured` fact names its trial. A value taken from a manual stays `documented`; a cause not produced then removed is told as unknown.
- Check an OCR fact on its source page. Settle a contradiction by a requirement or a decision that cites all its facts.
- After a change in `0.facts/`, rebuild the index with the `facts-index` skill, never by hand.
