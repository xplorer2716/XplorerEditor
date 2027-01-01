# ADR-IDX-001: Fact index structure

## Status
Accepted

## Context
The owner gathers documents of many formats to prepare the edition of multi patches (FTR-IDX-001). SuperJX, same owner and licence, has an engine
for this (its ADR-IDX-001, DEC-IDX-001 to 009, kept here with their numbers). Xplorer differs by its public repository, its instrument, and
sources that are not validated.

## Decision

### DEC-IDX-001: JSON Lines registry for facts
- **Statement**: The generator SHALL use one versioned file, `agnos-process/0.facts/_index/facts.jsonl`, for storing the facts and remembering their identifiers.
- **Rationale**: Readable differences, byte comparison (RQ-IDX-002, RQ-IDX-010).

### DEC-IDX-002: SQLite FTS5 cache for search
- **Statement**: The search SHALL use an unversioned SQLite database, rebuilt when the registry changes, for ranked queries.
- **Rationale**: In the standard library of Python: nothing to install (RQ-IDX-011).

### DEC-IDX-003: Source-based trigram for fact identifiers
- **Statement**: The generator SHALL use the trigram declared in `_index/sources.json` for building identifiers and refusing undeclared files.
- **Rationale**: The source is known without judgement (RQ-IDX-008).

### DEC-IDX-004: Structural key for identifier matching
- **Statement**: The generator SHALL use the source path and the place in it (page and heading, row, symbol) for finding the earlier identifier of a fact.
- **Rationale**: A corrected text keeps its identifier (RQ-IDX-002).

### DEC-IDX-005: Dedicated extractor for each format
- **Statement**: The generator SHALL use one extractor per format for obtaining facts: PyMuPDF, Tesseract, markitdown, odfpy, openpyxl, tree-sitter, an Oberheim decoder, or an inventory entry.
- **Rationale**: A format is added without changing the others.

### DEC-IDX-006: Page-based text files for conversions
- **Statement**: The generator SHALL use versioned text files under `_index/text/`, tagged with the hash of their source, for keeping the conversions.
- **Rationale**: They give the pages, and can be corrected (RQ-IDX-004).

### DEC-IDX-007: Project skills for index access
- **Statement**: The project SHALL expose the skills `facts-index` and `facts-search` for use by every agent.
- **Rationale**: Loaded on demand, shared by the repository, as `code-model`.

### DEC-IDX-008: Line-based splitter for Markdown
- **Statement**: The generator SHALL use its own line-based splitter for obtaining the sections and the table rows of Markdown files.
- **Rationale**: No library is needed (RQ-IDX-012).

### DEC-IDX-009: One language profile per programming language
- **Statement**: The code extractor SHALL use one profile, grammar and declaration nodes, for each programming language.
- **Rationale**: The walk, the comments and the lines are the same for all (RQ-IDX-005).

### DEC-IDX-010: Publication mark on declared sources
- **Statement**: The generator SHALL use the fields `origin`, `rights` and `public` of `_index/sources.json` for refusing a source that cannot be published.
- **Rationale**: One place to declare and to check, before any conversion (RQ-IDX-013, RQ-IDX-014).

### DEC-IDX-011: Reliability level on declared sources
- **Statement**: The search SHALL use the field `reliability` of `_index/sources.json` for showing how far each fact is proven.
- **Rationale**: The level belongs to the way the information was obtained; what is measured goes into a source of its own (RQ-IDX-015).

### DEC-IDX-012: Local mark on declared sources
- **Statement**: The generator SHALL use the field `local` of `_index/sources.json` for leaving the files of a source out of the index.
- **Rationale**: The document stays declared with its rights, and its text cannot reach the repository through the index (RQ-IDX-017).

## Consequences
- **Easier**: finding, citing and comparing what the documents say, and knowing what is proven.
- **Harder**: each document must be declared, with its rights.
- **Constrained**: the index reports contradictions and does not settle them: a requirement or a decision does. Repeated titles are numbered in order, so a text inserted before them can move an identifier.
- `FACT` is not an AGNOS artifact type: see `agnos-process/project-rules.md`.

## Alternatives Considered
- **Private repository for the documents**: accepts any manual; refused by the owner, 2027-01-01, for the simplicity of one repository.
- **Text search in the documents**: no identifier to cite, and no PDF nor scan.

## Diagram

```mermaid
classDiagram
    class Source { tri, title, paths, origin, rights, public, reliability }
    class SourceFile
    class Extractor
    class Fact { id, status, src, key, pos, kind, title, text, ocr }
    Source "1" --> "*" SourceFile : covers
    Extractor --> SourceFile : reads
    Extractor --> Fact : drafts
```

```mermaid
sequenceDiagram
    participant O as Owner
    participant G as build_facts.py
    participant R as facts.jsonl
    participant S as search_facts.py
    O->>G: documents and sources.json
    G->>G: refuses what is undeclared or not publishable
    G->>R: facts, identifiers kept
    O->>S: words or identifiers
    S->>R: rebuilds its cache if changed
    S-->>O: facts with position and reliability
```
