# FTR-IDX-001: Source fact index

## Overview
A deterministic index of the documents of `agnos-process/0.facts/`. Agents query it instead of reading the documents again, and cite its
identifiers (`FACT-<TRI>-<NNN>`, `<TRI>` being the source) in process artifacts and code. First use: preparing the edition of multi patches.
Model: the index of SuperJX, same owner and licence; the requirements 001 to 012 keep its numbers.

## Stakeholders
- **Owner**: owner of the project
- **Consumers**: AI agents working on the project

---

## Functional Requirements

### RQ-IDX-001: Fact extraction from source documents
- **Category**: Functional
- **EARS Type**: Event-driven
- **Statement**: WHEN the generator runs, the fact index SHALL hold at least one fact for each file of `agnos-process/0.facts/`, split by section, page, table row, code symbol or patch according to the file format.
- **Formats read**: Markdown, text, PDF, scan, photograph, web page, spreadsheet (ODS, XLSX), code (C++, C#, Python), `.syx`. Any other file has one fact that states its existence.
- **Rationale**: The documents come from many places; an agent must reach one piece of information without loading a whole document.
- **Priority**: Must
- **Acceptance Criteria**: Given a file of each format, When the generator runs, Then each one has facts with its content And a file of an unknown format has one fact.
- **Dependencies**: None

### RQ-IDX-002: Permanent fact identifier assignment
- **Category**: Functional
- **EARS Type**: Ubiquitous
- **Statement**: The fact index SHALL give each fact a unique identifier `FACT-<TRI>-<NNN>` that is never renumbered nor given to another fact.
- **Rationale**: Identifiers are cited, so they must stay valid when documents change.
- **Priority**: Must
- **Acceptance Criteria**: Given an index, When a file is added, Then every earlier fact keeps its identifier And given a removed file, When the generator runs, Then its facts are retired and their numbers are not used again.
- **Dependencies**: RQ-IDX-001

### RQ-IDX-003: Source location of each fact
- **Category**: Functional
- **EARS Type**: Ubiquitous
- **Statement**: The fact index SHALL record for each fact its source file and its position in that file (page, row, line range or byte range).
- **Rationale**: A fact must be checkable against the document.
- **Priority**: Must
- **Acceptance Criteria**: Given any fact, When it is displayed, Then its source file and its position are shown.
- **Dependencies**: RQ-IDX-001

### RQ-IDX-004: Version control of intermediate text
- **Category**: Functional
- **EARS Type**: Event-driven
- **Statement**: WHEN a source needs a conversion, the generator SHALL store the converted text in a version-controlled file and reuse it as long as the source file is unchanged.
- **Correction**: a reading error is corrected in this stored text; the identifiers stay.
- **Rationale**: The index can be rebuilt without the conversion tools, and a scan is corrected once.
- **Priority**: Must
- **Acceptance Criteria**: Given a stored text, When the generator runs again, Then no conversion runs And given a corrected stored text, When it runs, Then the fact has the correction and the same identifier.
- **Dependencies**: RQ-IDX-001

### RQ-IDX-005: Code symbol extraction
- **Category**: Functional
- **EARS Type**: Event-driven
- **Statement**: WHEN a source file is program code, the generator SHALL create one fact for each declared type, function, field, constant and enumeration value, and facts for each long comment block.
- **Long comment block**: 8 lines or more. It can hold code put aside.
- **Rationale**: The only known structure of a multi patch is in the comments of `XpanderSysEx.h`; the extractor of SuperJX leaves comments out.
- **Priority**: Must
- **Acceptance Criteria**: Given `XpanderSysEx.h`, When the generator runs, Then a fact holds `struct multiXpPatch` with its lines.
- **Dependencies**: RQ-IDX-001

### RQ-IDX-006: Patch file decoding
- **Category**: Functional
- **EARS Type**: Event-driven
- **Statement**: WHEN a source file is a `.syx` file, the generator SHALL create one fact holding its size, the command of each message, and, for each dump, its type (single or multi), its program number and its data size, with the name of a single patch.
- **Multi patch**: its bytes are not interpreted, since their format is not proven.
- **Rationale**: Real patches are compared with what the documents say.
- **Priority**: Should
- **Acceptance Criteria**: Given the default patch of the program, When extracted, Then its fact holds "single patch dump", its program and "OBERHEIM" And given a message of another maker, Then its first bytes are shown.
- **Dependencies**: RQ-IDX-001

### RQ-IDX-007: Fact search by identifier or keyword
- **Category**: Functional
- **EARS Type**: Event-driven
- **Statement**: WHEN an agent gives an identifier or keywords, the search SHALL return the matching facts, ranked by relevance, limited to 10 by default, with the identifier, source, position and excerpt of each.
- **Rationale**: Short answers preserve the agent's context.
- **Priority**: Must
- **Acceptance Criteria**: Given the index, When "page select" is searched, Then the section of the MIDI specification is in the results And given an identifier, Then the whole text of its fact is given.
- **Dependencies**: RQ-IDX-002, RQ-IDX-003

### RQ-IDX-008: Undeclared source rejection
- **Category**: Functional
- **EARS Type**: Unwanted-behavior
- **Statement**: IF a file of `agnos-process/0.facts/` belongs to no declared source, THEN the generator SHALL list it, write nothing and end with a non-zero exit code.
- **Rationale**: A document left out silently would be taken as absent information.
- **Priority**: Must
- **Acceptance Criteria**: Given a file outside every source, When the generator runs, Then its path is on the error stream and the index is unchanged.
- **Dependencies**: RQ-IDX-001

### RQ-IDX-009: Low-confidence marking of OCR facts
- **Category**: Functional
- **EARS Type**: Event-driven
- **Statement**: WHEN a fact comes from OCR text, the fact index SHALL mark it as OCR and the search SHALL show that mark.
- **Rationale**: Such a text can be wrong.
- **Priority**: Must
- **Acceptance Criteria**: Given a scanned page, When its fact is displayed, Then the mark is shown.
- **Dependencies**: RQ-IDX-001, RQ-IDX-007

### RQ-IDX-012: Markdown section separation
- **Category**: Functional
- **EARS Type**: Event-driven
- **Statement**: WHEN a source file is a Markdown document, the generator SHALL create one fact per titled section, and one per data row of each table of more than 3 rows, each with its lines.
- **Rationale**: The page number table of the MIDI specification has 65 rows, each one needed alone.
- **Priority**: Must
- **Acceptance Criteria**: Given the page number table, When the generator runs, Then the row of LFO 2 is one fact with `49` and `31H` And a line starting with `#` in a code block opens no section.
- **Dependencies**: RQ-IDX-001, RQ-IDX-003

### RQ-IDX-013: Origin of each source
- **Category**: Functional
- **EARS Type**: Ubiquitous
- **Statement**: Each declared source SHALL give its origin (address, version or person) and its rights (licence, holder or permission).
- **Rationale**: A copy must be updatable, and the right to publish it must be known.
- **Priority**: Must
- **Acceptance Criteria**: Given a source without origin or rights, When the generator runs, Then it is named and nothing is written.
- **Dependencies**: RQ-IDX-008

### RQ-IDX-014: Refusal of unpublishable documents
- **Category**: Functional
- **EARS Type**: Unwanted-behavior
- **Statement**: IF a source is neither declared publishable nor local (RQ-IDX-017), THEN the generator SHALL name it, write nothing and end with a non-zero exit code.
- **Limit**: the generator does not stop a file from being committed: it is run before the commit.
- **Rationale**: The repository is public (owner, 2027-01-01), and `OberheimXpanderKnowledgeBase` is private.
- **Priority**: Must
- **Acceptance Criteria**: Given a source that is not local and whose `public` mark is false or absent, When the generator runs, Then neither index nor converted text is written.
- **Dependencies**: RQ-IDX-013

### RQ-IDX-015: Reliability of each source
- **Category**: Functional
- **EARS Type**: Ubiquitous
- **Statement**: Each declared source SHALL give its reliability, among `assumed`, `documented`, `dumps` and `measured`, and the search SHALL show it with each fact.
- **Levels**: `assumed`: not checked; `documented`: official or reworked document; `dumps`: confirmed by real dumps; `measured`: tried on the instrument.
- **Rationale**: The structure of the multi patches is not validated (owner, 2027-01-01); sources will disagree.
- **Priority**: Must
- **Acceptance Criteria**: Given a fact of `XpanderSysEx.h`, When it is displayed, Then `ASSUMED` is shown And given an unknown level, When the generator runs, Then nothing is written.
- **Dependencies**: RQ-IDX-007, RQ-IDX-013

### RQ-IDX-017: Local sources outside the index
- **Category**: Functional
- **EARS Type**: State-driven
- **Statement**: WHILE a source is declared local, the generator SHALL accept its files and take nothing from them into the index or the converted texts.
- **Detail**: these files are also listed in `.gitignore`, by hand. A source both local and publishable is refused.
- **Rationale**: Documents of others, useful to look at, that are not to be published (owner, 2027-01-01).
- **Priority**: Must
- **Acceptance Criteria**:
  - Given a local source, When the generator runs, Then it succeeds and no fact cites its files.
  - Given a source both local and publishable, When the generator runs, Then it is named and nothing is written.
- **Dependencies**: RQ-IDX-008, RQ-IDX-013, RQ-IDX-014

### RQ-IDX-016: Knowledge wiki structure
- **Category**: Functional
- **EARS Type**: Ubiquitous
- **Statement**: The folder `agnos-process/4.knowledge/` SHALL hold a wiki of linked pages, one subject each, with a catalogue (`index.md`) and a dated journal (`log.md`), separate from the facts of `0.facts/`.
- **Rationale**: Asked by the owner on 2027-01-01, after the "LLM wiki" pattern of Karpathy: raw sources, wiki kept up to date by the agent, schema of its rules. Here: `0.facts/`, `4.knowledge/`, `project-rules.md`.
- **Priority**: Should
- **Acceptance Criteria**: Given the wiki, When its pages are read, Then each one is in `index.md`, gives its type, its sources and its date, And every link leads to a file, And no fact, requirement, decision or plan cites a page.
- **Dependencies**: RQ-IDX-015

---

## Non-Functional Requirements

### RQ-IDX-010: Index generation reproducibility
- **Category**: Non-Functional
- **NFR Type**: Reliability
- **EARS Type**: Ubiquitous
- **Statement**: The generator SHALL produce a byte-identical index from identical sources, intermediate texts and previous index.
- **Metric**: 0 differing bytes
- **Measurement Method**: Run the generator twice and compare the files
- **Priority**: Must
- **Acceptance Criteria**: Given an up-to-date index, When the generator runs again, Then the index file is unchanged.
- **Dependencies**: RQ-IDX-002

### RQ-IDX-011: Fact search response time
- **Category**: Non-Functional
- **NFR Type**: Performance
- **EARS Type**: Ubiquitous
- **Statement**: The search SHALL answer a query in less than 1 second, process start included, with Python alone.
- **Metric**: Less than 1 s for each of 20 queries, search cache built
- **Measurement Method**: Timed run of 20 queries from the command line
- **Priority**: Should
- **Acceptance Criteria**: Given a built cache, When 20 queries run one after the other, Then each ends in less than 1 second.
- **Dependencies**: RQ-IDX-007
