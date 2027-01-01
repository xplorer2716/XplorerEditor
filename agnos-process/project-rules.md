# Project rules

Added to the AGNOS process.

## Facts and knowledge (RQ-IDX-015)

- `agnos-process/0.facts/` holds the **facts**: source documents given as input, to rely on, within the reliability each fact carries.
- `agnos-process/4.knowledge/` holds the **knowledge** sheets, `KB-<TRI>-<subject>.md`: data inferred or deduced, **not verified**.
- No requirement, decision or code rests on a knowledge sheet alone: confirm the point first by a fact, a dump or a test on the instrument.
- A new sheet goes into `4.knowledge/`, never into `1.requirements/`.

## Source facts (FTR-IDX-001, ADR-IDX-001)

- `agnos-process/0.facts/` holds the source documents, cited by permanent identifiers `FACT-<TRI>-<NNN>`: `<TRI>` is the source. These
  identifiers are not in `process.idx.md`.
- **This repository is public**: no document enters `0.facts/` without its origin, its rights and the owner's agreement to publish it.
- Search with the `facts-search` skill before opening a file of `0.facts/`.
- Cite the facts used, in `Rationale`, `Dependencies` or a code comment, beside the requirement identifier, never instead of it.
- No requirement on a format, a message or a value rests on an `ASSUMED` fact alone: confirm it first with dumps or on the instrument.
- Check an OCR fact on its source page. Settle a contradiction by a requirement or a decision that cites all its facts.
- After a change in `0.facts/`, rebuild the index with the `facts-index` skill, never by hand.
