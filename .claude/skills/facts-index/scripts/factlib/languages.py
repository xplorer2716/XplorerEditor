"""Language profiles: how each programming language declares its symbols (RQ-IDX-005, DEC-IDX-009)."""
from collections.abc import Callable
from dataclasses import dataclass

ENUM_MEMBER = "enum member"


@dataclass(frozen=True)
class Symbol:
    """What a syntax node declares. Without names, it only holds other declarations (DEC-IDX-009)."""
    kind: str = ""
    names: tuple = ()
    members: object = None
    is_type: bool = False
    last: object = None


@dataclass(frozen=True)
class Profile:
    """Grammar module of a language, separator of its qualified names, and its reading of a node (DEC-IDX-009)."""
    grammar: str
    separator: str
    symbol_of: Callable


def _text(node):
    """Source text of a node on one line (RQ-IDX-005)."""
    return " ".join(node.text.decode("utf-8").split())


# --- C# ---------------------------------------------------------------------------------------------------------------

CS_TYPES = {
    "class_declaration": "class", "struct_declaration": "struct", "interface_declaration": "interface",
    "record_declaration": "record", "enum_declaration": "enum", "delegate_declaration": "delegate",
}
CS_MEMBERS = {
    "method_declaration": "method", "constructor_declaration": "constructor", "destructor_declaration": "destructor",
    "property_declaration": "property", "event_declaration": "event", "enum_member_declaration": ENUM_MEMBER,
}
CS_FIELDS = {"field_declaration": "field", "event_field_declaration": "event"}


def _csharp_symbol(node):
    """Reads a C# node; a field can declare several names (RQ-IDX-005)."""
    if node.type in CS_FIELDS:
        variables = next(child for child in node.named_children if child.type == "variable_declaration")
        names = tuple(_text(child.child_by_field_name("name")) for child in variables.named_children
                      if child.type == "variable_declarator")
        return Symbol(CS_FIELDS[node.type], names)
    if node.type in CS_MEMBERS:
        return Symbol(CS_MEMBERS[node.type], (_text(node.child_by_field_name("name")),))
    if node.type in CS_TYPES:
        body = node.child_by_field_name("body")
        return Symbol(CS_TYPES[node.type], (_text(node.child_by_field_name("name")),), body, True)
    return Symbol(members=node)


# --- C++ --------------------------------------------------------------------------------------------------------------

CPP_TYPES = {"class_specifier": "class", "struct_specifier": "struct", "union_specifier": "union", "enum_specifier": "enum"}
CPP_CONTAINERS = {"namespace_definition", "declaration_list", "linkage_specification", "preproc_if", "preproc_ifdef",
                  "preproc_else", "preproc_elif", "ERROR"}
CPP_NAMES = {"identifier", "field_identifier", "type_identifier", "qualified_identifier", "destructor_name", "operator_name",
             "operator_cast", "template_function"}
CPP_TEST_MACROS = {"SCENARIO", "TEST_CASE", "SCENARIO_METHOD", "TEST_CASE_METHOD"}


def _declarator(node):
    """Name of a declarator, and whether it is a function (RQ-IDX-005)."""
    is_function = False
    while node is not None and node.type not in CPP_NAMES:
        is_function = is_function or node.type == "function_declarator"
        inner = node.child_by_field_name("declarator")
        node = inner or next((child for child in node.named_children
                              if child.type in CPP_NAMES or child.type.endswith("declarator")), None)
    if node is None:
        return "", False
    return _text(node).split("(")[0] if node.type == "operator_cast" else _text(node), is_function or node.type == "operator_cast"


def _cpp_test(node):
    """A test macro call with the block that follows it, titled by its description (RQ-IDX-005)."""
    call = node.named_children[0] if node.named_children else None
    if call is None or call.type != "call_expression" or _text(call.child_by_field_name("function")) not in CPP_TEST_MACROS:
        return Symbol()
    texts = [child for child in call.child_by_field_name("arguments").named_children
             if child.type in ("string_literal", "concatenated_string")]
    strings = texts[0].named_children if texts and texts[0].type == "concatenated_string" else texts[:1]
    title = "".join(string.text.decode("utf-8").strip('"') for string in strings)
    block = node.next_named_sibling
    last = block if block is not None and block.type == "compound_statement" else node
    return Symbol("test", (title,), last=last) if title else Symbol()


def _cpp_symbol(node):
    """Reads a C++ node; code inside a function body is left out (RQ-IDX-005)."""
    if node.type == "template_declaration":
        return _cpp_symbol(node.named_children[-1])
    if node.type in CPP_TYPES:
        name, body = node.child_by_field_name("name"), node.child_by_field_name("body")
        return Symbol(CPP_TYPES[node.type], (_text(name),), body, True) if name is not None and body is not None else Symbol()
    if node.type in ("declaration", "field_declaration"):
        inner = node.child_by_field_name("type")
        if inner is not None and inner.type in CPP_TYPES and inner.child_by_field_name("body") is not None:
            return _cpp_symbol(inner)
        found = [_declarator(child) for child in node.children_by_field_name("declarator")]
        names = tuple(name for name, _ in found if name)
        plain = "field" if node.type == "field_declaration" else "variable"
        return Symbol("declaration" if any(is_function for _, is_function in found) else plain, names)
    if node.type == "function_definition":
        name, _ = _declarator(node.child_by_field_name("declarator"))
        return Symbol("function", (name,)) if name else Symbol()
    if node.type == "alias_declaration":
        return Symbol("alias", (_text(node.child_by_field_name("name")),))
    if node.type == "enumerator":
        return Symbol(ENUM_MEMBER, (_text(node.child_by_field_name("name")),))
    if node.type == "expression_statement":
        return _cpp_test(node)
    return Symbol(members=node if node.type in CPP_CONTAINERS else None)


# --- Python -----------------------------------------------------------------------------------------------------------

PY_TYPE, PY_FUNCTION = "class_definition", "function_definition"


def _python_symbol(node):
    """Reads a Python node; the names of a function body are left out (RQ-IDX-005)."""
    if node.type == "decorated_definition":
        return _python_symbol(node.child_by_field_name("definition"))
    if node.type == PY_TYPE:
        return Symbol("class", (_text(node.child_by_field_name("name")),), node.child_by_field_name("body"), True)
    if node.type == PY_FUNCTION:
        return Symbol("function", (_text(node.child_by_field_name("name")),))
    if node.type == "expression_statement" and node.named_children[0].type == "assignment":
        left = node.named_children[0].child_by_field_name("left")
        names = [left] if left.type == "identifier" else left.named_children if left.type == "pattern_list" else []
        return Symbol("variable", tuple(_text(name) for name in names if name.type == "identifier"))
    return Symbol()


CSHARP = Profile("tree_sitter_c_sharp", ".", _csharp_symbol)
CPP = Profile("tree_sitter_cpp", "::", _cpp_symbol)
PYTHON = Profile("tree_sitter_python", ".", _python_symbol)
BY_SUFFIX = {".cs": CSHARP, ".py": PYTHON, ".cpp": CPP, ".hpp": CPP, ".h": CPP}
