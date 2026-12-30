"""Command line of the code-model skill (RQ-QLT-020). See SKILL.md."""
import argparse
import re
import sys
from pathlib import Path

from code_model import CodeBase

PROJECT = Path(__file__).resolve().parents[4]
DEFAULT_FOLDERS = ["juce/app", "juce/controller", "juce/framework", "juce/midi", "juce/model", "juce/settings"]


def _place(use):
    """One line for a place in the code (RQ-QLT-020)."""
    return f"{use.path}:{use.line} [{use.function or '-'}] {use.text}"


def report(code, command, pattern):
    """Lines that answer a command (RQ-QLT-020)."""
    if command == "types":
        return [f"{each.path}:{each.line} {each.kind} {each.name}" + (f" : {', '.join(each.bases)}" if each.bases else "")
                for each in code.types() if re.search(pattern, each.name)]
    if command == "relations":
        return [" ".join(each) for each in code.relations() if re.search(pattern, each[0]) or re.search(pattern, each[2])]
    if command == "uses":
        return [_place(each) for each in code.uses(pattern)]
    if command == "globals":
        return [_place(each) for each in code.mutable_globals() if re.search(pattern, each.name)]
    return [f"{path}: {', '.join(headers)}" for path, headers in code.includes().items() if re.search(pattern, path)]


def main():
    """Reads the arguments and prints the answer (RQ-QLT-020)."""
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("command", choices=["types", "relations", "uses", "globals", "includes"])
    parser.add_argument("pattern", nargs="?", default="", help="exact name for uses, else a regular expression")
    parser.add_argument("--root", default=PROJECT, help="other project to read, such as ../SuperJX")
    parser.add_argument("--folders", nargs="+", default=DEFAULT_FOLDERS)
    arguments = parser.parse_args()
    if arguments.command == "uses" and not arguments.pattern:
        parser.error("uses needs a name")
    sys.stdout.reconfigure(encoding="utf-8")
    print("\n".join(report(CodeBase(arguments.root, arguments.folders), arguments.command, arguments.pattern)))


if __name__ == "__main__":
    main()
