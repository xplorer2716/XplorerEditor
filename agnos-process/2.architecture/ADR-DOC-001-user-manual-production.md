# ADR-DOC-001: User manual production

## Status
Accepted

## Context
The manual is written once (RQ-DOC-001), read as a PDF (RQ-DOC-002) and delivered by the workflows (RQ-DOC-003). SuperJX, same owner and
licence, already does this (its ADR-DOC-002); the owner asked for the same way on 2026-12-31.

## Decision

### DEC-DOC-001: Markdown source with SVG drawings
- **Statement**: The manual SHALL use `docs/manual/XplorerUserManual.md`, with its drawings in SVG beside it, as its only source.
- **Rationale**: GitHub shows it as it is. The path is unchanged: the help of the versions already installed opens it.

### DEC-DOC-002: Pandoc and Typst installed by pip
- **Statement**: The command `docs/manual/tools/build_manual.py` SHALL use Pandoc and Typst, from Python packages locked by their hashes, for the same PDF on the three systems.
- **Rationale**: Nothing else to install. Tools and font (Arimo) taken from SuperJX. None is distributed with Xplorer.

### DEC-DOC-003: Manual made by each deployment workflow
- **Statement**: Each generated workflow SHALL make the PDF before the build, and the Linux Release workflow SHALL also add it alone to the release.
- **Rationale**: The workflows do not wait for each other. A manual that cannot be made stops the run at once. One workflow only writes the lone file.

## Consequences
- **Easier**: correcting the manual; having the manual of the version used.
- **Harder**: the look of the pages is in a Typst template.
- **Constrained**: the workflows need PyPI. A change of the manual alone starts a whole build.

## Alternatives Considered
- **PDF kept in Git**: would soon differ from its source, and cannot have the right version.
- **LaTeX, or a browser that prints**: heavy installation, or pages that change with the browser.
- **Manual on the web only**: not readable without a network, and not tied to a version.

## Diagram

```mermaid
classDiagram
    class Source["XplorerUserManual.md"]
    class Pictures["SVG drawings and captures"]
    class Command["build_manual.py"] {
        version
        checks
    }
    class Template["manual.typ"]
    class Manual["Xplorer-version-User-Manual.pdf"]
    Source --> Pictures : shows
    Command --> Source : reads
    Command --> Template : lays out with
    Command --> Manual : writes
```

```mermaid
sequenceDiagram
    participant W as Workflow
    participant M as make-manual
    participant A as package-deployment
    participant R as GitHub release
    W->>M: version
    M-->>W: PDF
    W->>A: products and PDF
    A-->>W: archive
    W->>R: archive
    opt Linux Release
        W->>R: PDF alone
    end
```
