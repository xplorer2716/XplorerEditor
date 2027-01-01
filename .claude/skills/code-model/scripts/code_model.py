"""Model of C++ sources read by tree-sitter: types, relations, uses, shared state (RQ-QLT-020).

Ported from the skills architecture-doc and facts-index of SuperJX, reduced to C++ and to any project folder.
"""
import re
import subprocess
from dataclasses import dataclass, field
from functools import cached_property
from pathlib import Path

import tree_sitter
import tree_sitter_cpp

CPP_SUFFIXES = {".cpp", ".hpp", ".h", ".inc"}
INHERITS, OWNS, REFERS = "inherits", "owns", "refers"
TYPE_NODES = {"class_specifier": "class", "struct_specifier": "struct", "enum_specifier": "enum"}
NAME_NODES = {"identifier", "field_identifier", "type_identifier", "namespace_identifier"}
DECLARATIONS = {"declaration", "field_declaration"}
DECLARED_NAMES = {"identifier", "field_identifier", "qualified_identifier", "destructor_name", "operator_name"}
CONSTANT_QUALIFIERS = {"const", "constexpr", "constinit"}
OTHER_LIBRARIES = {"juce", "std"}
# Macros of JUCE without a semicolon, which the grammar takes for the start of something else
MACROS = re.compile(rb"\bJUCE_DECLARE_\w+\s*\(\w+\)|\bJUCE_CALLTYPE\b")


@dataclass
class Type:
    """A class, a structure or an enumeration, with the types that it uses (RQ-QLT-020)."""
    name: str
    kind: str
    path: str
    line: int
    bases: list = field(default_factory=list)
    members: list = field(default_factory=list)  # (relation, name of the type)


@dataclass(frozen=True)
class Use:
    """One place where a name is written, or a variable is declared (RQ-QLT-020)."""
    name: str
    path: str
    line: int
    function: str
    text: str


def walk(node):
    """The node and all those below it, in document order (RQ-QLT-020)."""
    pending = [node]
    while pending:
        current = pending.pop()
        yield current
        pending.extend(reversed(current.children))


def text_of(node):
    """Source text of a node on one line (RQ-QLT-020)."""
    return " ".join(node.text.decode("utf-8", "replace").split())


def declared_name(node):
    """Name that a declarator gives, or an empty text (RQ-QLT-020)."""
    while node is not None and node.type not in DECLARED_NAMES:
        inner = node.child_by_field_name("declarator")
        node = inner or next((child for child in node.named_children
                              if child.type in DECLARED_NAMES or child.type.endswith("declarator")), None)
    return text_of(node) if node is not None else ""


def enclosing_function(node):
    """Name of the function that holds a node, or an empty text (RQ-QLT-020)."""
    while node is not None and node.type != "function_definition":
        node = node.parent
    return declared_name(node.child_by_field_name("declarator")) if node is not None else ""


def _is_function(declarator):
    """Tells whether a declarator declares a function (RQ-QLT-020)."""
    return any(each.type == "function_declarator" for each in walk(declarator))


def _type_names(node):
    """Names of the types of the program in a node; juce::Colour is not one (RQ-QLT-020)."""
    for each in walk(node):
        if each.type != "type_identifier":
            continue
        holder = each.parent.parent if each.parent.type == "template_type" else each.parent
        scope = holder.child_by_field_name("scope") if holder.type == "qualified_identifier" else None
        if scope is None or text_of(scope) not in OTHER_LIBRARIES:
            yield text_of(each)


def _bases(node):
    """Names of the base classes, without their namespace (RQ-QLT-020)."""
    clause = next((child for child in node.children if child.type == "base_class_clause"), None)
    kinds = ("type_identifier", "qualified_identifier")
    return [text_of(base).split("::")[-1] for base in clause.named_children if base.type in kinds] if clause else []


def _members(body):
    """Data members: owned by value or smart pointer, or only referred to (RQ-QLT-020)."""
    for item in body.named_children:
        declarators = item.children_by_field_name("declarator")
        if item.type != "field_declaration" or not declarators or any(map(_is_function, declarators)):
            continue
        declared = item.child_by_field_name("type")
        if "std::function" in text_of(declared):
            continue
        refers = any(each.type in ("reference_declarator", "pointer_declarator") for each in declarators)
        for name in _type_names(declared):
            yield (REFERS if refers else OWNS), name


def _is_shared_state(node):
    """Tells whether a declaration makes a variable that outlives its scope and can change (RQ-QLT-020)."""
    words = {text_of(child) for child in node.children if child.type in ("storage_class_specifier", "type_qualifier")}
    if words & CONSTANT_QUALIFIERS or "extern" in words:
        return False
    at_namespace = node.type == "declaration" and node.parent.type in ("translation_unit", "declaration_list")
    return "static" in words or "thread_local" in words or at_namespace


class CodeBase:
    """The C++ files that Git knows in some folders of a project (RQ-QLT-020)."""

    def __init__(self, root, folders):
        self.root = Path(root)
        self.folders = list(folders)

    def paths(self):
        """Files that Git tracks or could add, so never a build folder (RQ-QLT-020)."""
        command = ["git", "-C", str(self.root), "ls-files", "--cached", "--others", "--exclude-standard", "-z", "--"]
        listed = subprocess.run(command + self.folders, check=True, capture_output=True, encoding="utf-8").stdout
        found = {path for path in listed.split("\0") if Path(path).suffix in CPP_SUFFIXES}
        return sorted(path for path in found if (self.root / path).is_file())

    @cached_property
    def trees(self):
        """Syntax tree of each file, macros blanked without moving anything (RQ-QLT-020)."""
        parser = tree_sitter.Parser(tree_sitter.Language(tree_sitter_cpp.language()))
        return {path: parser.parse(MACROS.sub(lambda found: b" " * len(found.group()),
                                              (self.root / path).read_bytes()))
                for path in self.paths()}

    def _nodes(self):
        """Every (path, node) of the program (RQ-QLT-020)."""
        for path, tree in self.trees.items():
            for node in walk(tree.root_node):
                yield path, node

    def types(self):
        """Types defined in the program (RQ-QLT-020)."""
        for path, node in self._nodes():
            name, body = (node.child_by_field_name(each) for each in ("name", "body"))
            if node.type in TYPE_NODES and name is not None and body is not None:
                yield Type(text_of(name), TYPE_NODES[node.type], path, node.start_point.row + 1,
                           _bases(node), list(_members(body)))

    def relations(self):
        """Relations between types of the program, as (from, relation, to), sorted (RQ-QLT-020)."""
        types = list(self.types())
        known = {each.name for each in types}
        return sorted({(each.name, relation, other) for each in types
                       for relation, other in [(INHERITS, base) for base in each.bases] + each.members
                       if other in known and other != each.name})

    def uses(self, name):
        """Places where a name is written in the code, comments left out (RQ-QLT-020)."""
        return [self._use(name, path, node) for path, node in self._nodes()
                if node.type in NAME_NODES and node.text == name.encode()]

    def mutable_globals(self):
        """Variables that all the instances in one process would share (RQ-QLT-020)."""
        found = []
        for path, node in self._nodes():
            declarators = node.children_by_field_name("declarator") if node.type in DECLARATIONS else []
            if declarators and _is_shared_state(node):
                found += [self._use(declared_name(each), path, each) for each in declarators if not _is_function(each)]
        return found

    def includes(self):
        """Headers included by each file; those of a library keep their angle brackets (RQ-QLT-020)."""
        found = {}
        for path, node in self._nodes():
            if node.type == "preproc_include":
                found.setdefault(path, []).append(text_of(node.child_by_field_name("path")).strip('"'))
        return found

    def _use(self, name, path, node):
        """Place of a node with the line that holds it (RQ-QLT-020)."""
        row = node.start_point.row
        line = self.trees[path].root_node.text.split(b"\n")[row].decode("utf-8", "replace").strip()
        return Use(name, path, row + 1, enclosing_function(node), line)
