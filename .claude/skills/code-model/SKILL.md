---
name: code-model
description: Reads the structure of the C++ code with tree-sitter - types, inheritance and ownership, uses of a name with the function that holds them, mutable state shared by a process, includes. USE FOR - finding who uses a class or a function, what a class owns, what two plugin instances would share, or how SuperJX does the same thing, without reading whole files. Not for plain text or comments - use a text search.
---

# Code model

Implements RQ-QLT-020. Run the commands from the project's root.

## Installation, once

Needs Python 3.11 or later and a network connection. `<python>` is `.claude/skills/code-model/.venv/bin/python`, or
`.claude/skills/code-model/.venv/Scripts/python.exe` on Windows.

```
python -m venv .claude/skills/code-model/.venv
<python> -m pip install -r .claude/skills/code-model/requirements.txt
```

## Commands

`<python> .claude/skills/code-model/scripts/query_code.py <command> [pattern]`

| Command | Answer |
|---|---|
| `types [regex]` | Classes, structures and enumerations, with their bases |
| `relations [regex]` | `A inherits B`, `A owns B`, `A refers B` |
| `uses <name>` | Each place where the exact name is written, with its function |
| `globals [regex]` | Static or namespace variables that are not constant |
| `includes [regex]` | Headers included by each file |

To read SuperJX: add `--root ../SuperJX --folders src`.

## Limits

- Names are compared as text: two members with one name in two classes are both listed.
- Code inside a macro is not read, and a variable whose type is a macro may be missed.

## Tests

`<python> -m unittest discover .claude/skills/code-model/tests`
