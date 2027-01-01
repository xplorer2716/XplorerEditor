"""Symbols and long comments of program code, found with tree-sitter (RQ-IDX-005, DEC-IDX-005, DEC-IDX-009)."""
import importlib
import re
import textwrap

from .inventory import file_fact
from .languages import BY_SUFFIX
from .model import Draft
from .texts import decode, parts, slug

COMMENT_NODES = {"comment", "documentation_comment"}
TEXT_LIMIT = 2000
COMMENT_KIND = "comment"
LONG_COMMENT_LINES = 8
TITLE_LENGTH = 70
WORD = re.compile(r"[^\W\d_]{2}")
CUT_MARK = "\n[cut: read the source lines]"


def _last_row(node):
    """Last row that holds text of the node (RQ-IDX-003)."""
    return node.end_point.row - (node.end_point.column == 0 and node.end_point.row > node.start_point.row)


def _first_row(node):
    """First row of a declaration, comments just above it included (RQ-IDX-005)."""
    row, previous = node.start_point.row, node.prev_sibling
    while previous is not None and previous.type in COMMENT_NODES and _last_row(previous) == row - 1:
        before = previous.prev_sibling
        if before is not None and before.type not in COMMENT_NODES and _last_row(before) == previous.start_point.row:
            break
        row, previous = previous.start_point.row, before
    return row


def _declarations(profile, node, scope=()):
    """Every (node, symbol, qualified name) in document order (RQ-IDX-005)."""
    for child in node.named_children:
        symbol = profile.symbol_of(child)
        for name in symbol.names:
            yield child, symbol, profile.separator.join((*scope, name))
        if symbol.members is not None:
            yield from _declarations(profile, symbol.members, (*scope, *symbol.names) if symbol.is_type else scope)


def _source(lines, node, symbol, first, last):
    """Source text of a declaration; a type stops before its members (RQ-IDX-005)."""
    if symbol.is_type and symbol.members is not None and symbol.members.start_point.row > node.start_point.row:
        last = symbol.members.start_point.row - 1
    text = textwrap.dedent("\n".join(lines[first:last + 1])).strip()
    return text if len(text) <= TEXT_LIMIT else text[:TEXT_LIMIT] + CUT_MARK


def _comments(node):
    """Every comment of the tree, in document order (RQ-IDX-005)."""
    for child in node.children:
        if child.type in COMMENT_NODES:
            yield child
        else:
            yield from _comments(child)


def _comment_blocks(root):
    """First and last rows of each long run of comments that follow each other (RQ-IDX-005)."""
    runs = []
    for node in _comments(root):
        first, last = node.start_point.row, _last_row(node)
        if runs and first <= runs[-1][1] + 1:
            runs[-1][1] = last
        else:
            runs.append([first, last])
    return [(first, last) for first, last in runs if last - first + 1 >= LONG_COMMENT_LINES]


def _comment_facts(lines, root):
    """Facts of the long comments, which can hold code put aside (RQ-IDX-005)."""
    for first, last in _comment_blocks(root):
        for text in parts(lines[first:last + 1]):
            end = first + text.count("\n")
            title = next((line for line in text.split("\n") if WORD.search(line)), text.split("\n")[0]).strip("/*! \t#=-")[:TITLE_LENGTH]
            yield Draft(f"comment/{slug(title)}", f"lines {first + 1}-{end + 1}", COMMENT_KIND, title, text)
            first = end + 1


def extract(file):
    """One fact for the file, then one per declared symbol and per long comment (RQ-IDX-005)."""
    import tree_sitter

    profile = BY_SUFFIX[file.path.suffix.lower()]
    source = decode(file.path.read_bytes())
    lines = source.split("\n")
    parser = tree_sitter.Parser(tree_sitter.Language(importlib.import_module(profile.grammar).language()))
    tree = parser.parse(source.encode("utf-8"))
    facts = [file_fact(file)]
    for node, symbol, name in _declarations(profile, tree.root_node):
        first, last = _first_row(node), _last_row(symbol.last or node)
        facts.append(Draft(name, f"lines {first + 1}-{last + 1}", symbol.kind, name, _source(lines, node, symbol, first, last)))
    return [*facts, *_comment_facts(lines, tree.root_node)]
