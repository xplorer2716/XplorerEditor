"""Sections, table rows and identified list items of Markdown files (RQ-IDX-012, DEC-IDX-008)."""
import re

from .inventory import file_fact
from .model import Draft
from .texts import decode, parts, slug

SECTION_KIND = "section"
ITEM_KIND = "item"
FENCE = re.compile(r"\s*(`{3,}[^`]*$|~~~)")
TITLE = re.compile(r"(#{1,6})\s+(.+?)\s*#*$")
ITEM = re.compile(r"[-*] \**([A-Z]{2,5}-[A-Z]{3}-\d{3})\b")
SHOWN_TITLES = 2
ROW_KIND = "row"
SMALL_TABLE_ROWS = 3
TITLE_CELLS = 3
TITLE_LENGTH = 70
RULE = re.compile(r"\|[\s|:-]+\|?\s*$")
MARKUP = re.compile(r"<br\s*/?>|\*\*|`")


def _blocks(lines):
    """Yields (titles, item identifier or nothing, first line number, lines) for each section and item (RQ-IDX-012)."""
    titles, item, first, block, fenced = [], "", 1, [], False
    for number, line in enumerate(lines, 1):
        fence = FENCE.match(line)
        title = None if fenced or fence else TITLE.match(line)
        start = None if fenced or fence else ITEM.match(line)
        if fence:
            fenced = not fenced
        if title or start:
            yield [text for _, text in titles], item, first, block
            item, first, block = "", number + 1, []
        if title:
            level = len(title[1])
            titles = [(depth, text) for depth, text in titles if depth < level] + [(level, title[2])]
        else:
            if start:
                item, first = start[1], number
            block.append(line)
    yield [text for _, text in titles], item, first, block


def _located_parts(first, lines):
    """Texts of a block with their line ranges, blank lines around left out (RQ-IDX-003)."""
    while lines and not lines[0].strip():
        first, lines = first + 1, lines[1:]
    while lines and not lines[-1].strip():
        lines = lines[:-1]
    for text in parts(lines):
        last = first + text.count("\n")
        yield f"lines {first}-{last}", text
        first = last + 1


def _tables(first, lines):
    """Yields each table of a block as (line number, line) rows, code left out (RQ-IDX-012)."""
    table, fenced = [], False
    for number, line in enumerate([*lines, ""], first):
        if FENCE.match(line):
            fenced = not fenced
        if line.lstrip().startswith("|") and not fenced:
            table.append((number, line))
        elif table:
            yield table
            table = []


def _cells(line):
    """Cell texts of a table row, without markup (RQ-IDX-012)."""
    return [" ".join(MARKUP.sub(" ", cell).split()) for cell in line.strip().strip("|").split("|")]


def _rows(first, lines, key, shown):
    """One fact per data row of each long table, each value with its column name (RQ-IDX-012)."""
    for table in _tables(first, lines):
        if len(table) < SMALL_TABLE_ROWS + 3 or not RULE.match(table[1][1].strip()):
            continue
        names = _cells(table[0][1])
        for number, line in table[2:]:
            cells = _cells(line)
            title = " ".join(filter(None, cells[:TITLE_CELLS]))[:TITLE_LENGTH]
            text = "; ".join(f"{name}={cell}" for name, cell in zip(names, cells) if cell)
            if text:
                yield Draft(f"{key}/row-{slug(cells[0])}", f"line {number}", ROW_KIND, f"{shown} > {title}", text)


def extract(file):
    """One fact for the file, then one per section, per identified item and per row of a long table (RQ-IDX-012)."""
    facts = [file_fact(file)]
    for titles, item, first, lines in _blocks(decode(file.path.read_bytes()).split("\n")):
        shown = " > ".join([*titles[-SHOWN_TITLES:], *filter(None, [item])]) or file.path.name
        key = item or "/".join(map(slug, titles[-SHOWN_TITLES:]))
        facts += [Draft(key, position, ITEM_KIND if item else SECTION_KIND, shown, text)
                  for position, text in _located_parts(first, lines)]
        facts += _rows(first, lines, key, shown)
    return facts
