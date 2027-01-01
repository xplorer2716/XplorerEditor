"""Facts of text documents: sections, table rows and lines (RQ-IDX-001, RQ-IDX-003, RQ-IDX-009, DEC-IDX-005)."""
import re

from .convert import HEADING_MARKS, HTML_SUFFIXES, IMAGE_SUFFIXES, pages_of
from .inventory import extract as inventory
from .inventory import file_fact
from .model import Draft
from .texts import decode, parts, slug

SECTION_KIND = "section"
ROW_KIND = "row"
TEXT_KIND = "text"
TEXT_SUFFIXES = {".txt", ".yaml", ".inc"}
SMALL_TABLE_ROWS = 3
CONTINUED = " (continued)"
WORD = re.compile(r"[^\W_]{2,}")
TITLE_LENGTH = 70
LETTERS = re.compile(r"[^\W\d_]{3}")
OCR_HEADING = re.compile(r"(?:\d{1,2}|[a-zA-Z])[.)] ?[A-Z][^.:;,]{3,50}(?<!\d)")
HEX = "[0-9A-F]{2,3}H"
HEX_ROW = re.compile(rf"({HEX}-{HEX}|{HEX}(?=  ))\s+(?!{HEX})(\S+(?: \S+)*)  .+")
HEX_ROW_REST = re.compile(rf"{HEX} \S")
HEADING_PREFIX = re.compile("^(?:" + "|".join(HEADING_MARKS) + ")")
COLUMN_GAP = re.compile(r"\s{2,}")


def _compact(line):
    """Reduces layout spacing: two spaces separate columns (RQ-IDX-001)."""
    return COLUMN_GAP.sub("  ", line.strip())


def _heading(line, ocr):
    """Level and title of a heading line, or nothing (RQ-IDX-001)."""
    for level, mark in enumerate(HEADING_MARKS):
        if line.startswith(mark):
            return level, line[len(mark):]
    return (0, line.strip()) if ocr and OCR_HEADING.fullmatch(line.strip()) else None


def _title(major, minors, carried):
    """Title of a section from its headings (RQ-IDX-001)."""
    title = " > ".join(filter(None, [major, *minors]))
    return title + CONTINUED if title and carried else title


def _first_words(lines, number):
    """Title of a section without heading: its first line that holds a word (RQ-IDX-009)."""
    return next((line for line in lines if LETTERS.search(line)), f"page {number}")[:TITLE_LENGTH]


def _sections(pages, ocr):
    """Yields (page number, title, lines) for each section of each page (RQ-IDX-001, RQ-IDX-003).

    A title joins the major heading and the minor ones met since the last text. It goes on over the next page,
    except in OCR text, where missed headings would make it wrong (RQ-IDX-009).
    """
    major, minors = "", []
    for number, page in enumerate(pages, 1):
        if ocr:
            major, minors = "", []
        carried, body = bool(major or minors), []
        for line in page:
            heading = _heading(line, ocr)
            if heading:
                if body:
                    yield number, _title(major, minors, carried), body
                if body or carried:
                    minors, body, carried = [], [], False
                level, text = heading
                major, minors = (text, []) if level == 0 else (major, [*minors, text])
            elif WORD.search(line) or (line.strip() and not ocr):
                body.append(_compact(line))
        if body:
            yield number, _title(major, minors, carried), body


def _section_facts(pages, ocr):
    """One fact per section, or several for a long one, then one per SysEx parameter (RQ-IDX-001, RQ-IDX-009)."""
    facts = []
    for number, title, lines in _sections(pages, ocr):
        if ocr and not any(map(LETTERS.search, lines)):
            continue
        key, position = f"p{number}/{slug(title)}", f"page {number}"
        shown = title or _first_words(lines, number)
        facts += [Draft(key, position, SECTION_KIND, shown, text, ocr) for text in parts(lines)]
        if not ocr:
            facts += [Draft(f"{key}/{code}", position, ROW_KIND, f"{shown.removesuffix(CONTINUED)} > {code} {name}", text)
                      for code, name, text in _hex_rows(lines)]
    return facts


def _hex_rows(lines):
    """Code, name and text of each parameter of a SysEx table, following value lines included (RQ-IDX-001)."""
    rows, is_open = [], False
    for line in lines:
        match = HEX_ROW.fullmatch(line)
        if match:
            rows.append([*match.groups(), line])
        elif is_open and HEX_ROW_REST.match(line):
            rows[-1][2] += "\n" + line
        is_open = bool(match) or (is_open and bool(HEX_ROW_REST.match(line)))
    return rows


def _line_facts(pages, ocr):
    """One fact per table line of a page, preceded by the header lines (RQ-IDX-001)."""
    facts = []
    for number, page in enumerate(pages, 1):
        header = []
        for line in filter(str.strip, (HEADING_PREFIX.sub("", line) for line in page)):
            cells = COLUMN_GAP.split(line.strip())
            if len(cells) > 1 and cells[1][0].isdigit():
                text = "\n".join([*header, _compact(line)])
                facts.append(Draft(f"p{number}/{slug(cells[0])}", f"page {number}", ROW_KIND, cells[0], text, ocr))
            elif not facts:
                header.append(_compact(line))
    return facts


def _markdown_tables(lines):
    """Splits Markdown into (is table, first line, lines) blocks (RQ-IDX-001)."""
    block, table = [], False
    for line in lines:
        if block and line.startswith("|") != table:
            yield table, block
            block = []
        table = line.startswith("|")
        block.append(line)
    if block:
        yield table, block


def _html_facts(pages):
    """One fact per table row, small tables kept whole, and one per text between tables (RQ-IDX-001, RQ-IDX-003)."""
    facts, tables, texts = [], 0, 0
    for is_table, block in _markdown_tables([line for page in pages for line in page]):
        if not is_table:
            text = "\n".join(line.strip() for line in block if line.strip())
            if text:
                texts += 1
                facts.append(Draft(f"text{texts}", f"text {texts}", TEXT_KIND, text.split("\n")[0], text))
            continue
        tables += 1
        rows = [[cell.strip(" *") for cell in line.replace("\\*", "*").strip("|").split("|")] for line in block]
        rows = [(number, row) for number, row in enumerate(rows, 1) if any(cell.strip("- ") for cell in row)]
        if len(rows) <= SMALL_TABLE_ROWS:
            text = "\n".join(" | ".join(filter(None, row)) for _, row in rows)
            facts.append(Draft(f"t{tables}", f"table {tables}", TEXT_KIND, text.split("\n")[-1], text))
            continue
        group = ""
        for number, (first, *others) in rows:
            group = first or group
            values = list(filter(None, others))
            title = " ".join(filter(None, [group, *values[:1]]))
            facts.append(Draft(f"t{tables}/{slug(title)}", f"table {tables} row {number}", ROW_KIND, title,
                               " | ".join(filter(None, [group, *values]))))
    return facts


def _plain_facts(file):
    """Content of a text file with its line ranges (RQ-IDX-003)."""
    facts, first = [], 1
    for part in parts(decode(file.path.read_bytes()).rstrip().split("\n")):
        last = first + part.count("\n")
        facts.append(Draft(f"part{len(facts) + 1}", f"lines {first}-{last}", TEXT_KIND, file.path.name, part))
        first = last + 1
    return facts


def extract(file):
    """One fact for the file, then those of its content (RQ-IDX-001)."""
    suffix = file.path.suffix.lower()
    if suffix in TEXT_SUFFIXES:
        return [file_fact(file), *_plain_facts(file)]
    if suffix in IMAGE_SUFFIXES and not file.source.ocr:
        return inventory(file)
    ocr, pages = pages_of(file)
    if suffix in HTML_SUFFIXES:
        content = _html_facts(pages)
    elif file.source.rows:
        content = _line_facts(pages, ocr)
    else:
        content = _section_facts(pages, ocr)
    return [file_fact(file, f"{len(pages)} pages"), *content]
