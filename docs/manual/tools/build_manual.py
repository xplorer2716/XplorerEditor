#!/usr/bin/env python3
"""Makes the PDF of the user manual from its Markdown source (RQ-DOC-002, DEC-DOC-001, DEC-DOC-002).

    python -m pip install -r docs/manual/tools/requirements.txt
    python docs/manual/tools/build_manual.py --version 2026.12.30-0930 [--output Xplorer-User-Manual.pdf]

Exit code: 0 if the PDF is written, 1 with the reason otherwise.

Adapted from SuperJX, same owner and licence: tools/manual/build_manual.py.
"""
import argparse
import pathlib
import re
import shutil
import sys
import tempfile

ROOT = pathlib.Path(__file__).resolve().parents[3]
SOURCE = pathlib.PurePosixPath("docs/manual/XplorerUserManual.md")
TEMPLATE = pathlib.PurePosixPath("docs/manual/tools/manual.typ")
BODY = pathlib.PurePosixPath("docs/manual/tools/body.typ")
FONTS = pathlib.PurePosixPath("docs/manual/tools/fonts")
DEFAULT_OUTPUT = "Xplorer-User-Manual.pdf"
# Pandoc writes this name for a line; the text included by the template sees none of its definitions
LINE = "#let horizontalrule = line(length: 100%, stroke: 0.5pt + luma(190))\n\n"
# Pictures that would fill the page at their full width
WIDTHS = {"settings-application.png": "58%", "settings-plugin.png": "62%", "settings-colours.png": "58%", "settings-randomizer.png": "58%",
          "buttons-plugin.png": "56%"}
# Words of the index with what finds them in the text; each one gives the pages where it is, once for each chapter (RQ-DOC-002)
INDEX = {
    "Automation": r"\bautomat(?:e|ion)\b(?! input)", "Automation input": r"Automation input", "Backup": r"\b[Bb]ack(?:up| up)\b", "Bank": r"\bbank\b",
    "Cables": r"\bcables?\b", "CC": r"\bCC\b", "Channel": r"\bchannels?\b", "Colours": r"\bcolours?\b", "Copy a page": r"\*\*Copy Page\*\*",
    "Cubase": r"\bCubase\b", "Default patch number": r"Default patch number", "FL Studio": r"\bFL Studio\b", "Installation": r"copy `Xplorer\.vst3`",
    "Interface": r"\bMIDI interface\b", "Log": r"\bLog severity\b", "Modulation matrix": r"\bmatrix\b", "Page of the synthesizer": r"\*\*pages\*\*|sub-page",
    "Piano keyboard": r"[Pp]iano keyboard", "Plugin": r"\bplugin\b", "Port": r"\bports?\b", "Preset values": r"preset value", "Project": r"\bproject\b",
    "Randomize": r"\*\*Randomize\*\*|\*\*Free\*\*|\bRandomize \|", "Rename": r"\bRename\b", "Single patch": r"\bsingle patch(?:es)?\b",
    "Store": r"\*\*Store\*\*|\bStore\b", "Synchronize": r"\b[Ss]ynchronize\b", "Synth input": r"\*\*Synth input\*\*",
    "Synth output": r"\*\*Synth output\*\*", "SysEx": r"\bSysEx\b|\bSYSTEMX\b", "Transmit delay": r"transmit delay", "Virtual MIDI cable": r"\*\*virtual MIDI|virtual MIDI ports",
}
PICTURE = re.compile(r"!\[[^\]]*\]\(([^)\s]+)\)")
# Form of a picture whose width on GitHub is chosen; the PDF has its own widths
SIZED_PICTURE = re.compile(r'<img alt="([^"]*)" src="([^"\s]+)" width="\d+">')
CHAPTER_LINK = re.compile(r"\]\(#([^)\s]+)\)")
# What comes before the text of a line: the sign of a list, or the edge of a row
LINE_START = re.compile(r"\s*(?:[-*] +|\d+\. +|\| *|: +)?")
HEADING = re.compile(r"^#{1,6} +(.+)$", re.MULTILINE)


class ManualError(Exception):
    """Fault of the source, told to the user (RQ-DOC-002)."""


def anchor_of(heading: str) -> str:
    """Name that GitHub and Pandoc give to a heading (RQ-DOC-002)."""
    kept = re.sub(r"[^\w\s-]", "", heading.strip().lower())
    return re.sub(r"\s", "-", kept)


def with_markdown_pictures(text: str) -> str:
    """The same text whose pictures are all in Markdown, as Pandoc puts them into the PDF (RQ-DOC-002)."""
    return SIZED_PICTURE.sub(r"![\1](\2)", text)


def pictures_of(text: str, folder: pathlib.PurePosixPath, root: pathlib.Path) -> list[pathlib.PurePosixPath]:
    """Pictures shown by the source, from the root of the project; refuses one that does not exist (RQ-DOC-002)."""
    pictures = []
    for name in PICTURE.findall(text):
        path = (root / folder / name).resolve()
        if not path.is_file() or not path.is_relative_to(root.resolve()):
            raise ManualError(f"missing picture: {name}")
        pictures.append(pathlib.PurePosixPath(path.relative_to(root.resolve()).as_posix()))
    return pictures


def check_links(text: str) -> None:
    """Refuses a link to a chapter that does not exist (RQ-DOC-002)."""
    anchors = {anchor_of(heading) for heading in HEADING.findall(text)}
    for target in CHAPTER_LINK.findall(text):
        if target not in anchors:
            raise ManualError(f"link to a missing chapter: #{target}")


def with_root_pictures(text: str, folder: pathlib.PurePosixPath, root: pathlib.Path) -> str:
    """The same text, whose pictures are named from the root, as Typst reads them (DEC-DOC-002)."""
    pictures = iter(pictures_of(text, folder, root))

    def renamed(found: re.Match) -> str:
        path = next(pictures)
        width = f"{{width={WIDTHS[path.name]}}}" if path.name in WIDTHS else ""
        return found.group(0).replace(f"({found.group(1)})", f"(/{path})") + width

    return PICTURE.sub(renamed, text)


def mark_of(word: str) -> str:
    """Mark that Typst finds for the index, without any text (RQ-DOC-002)."""
    return f'`#metadata("{word}")<entry>`{{=typst}}'


def with_index_marks(text: str) -> str:
    """The same text with a mark for Typst at the first place of each word of the index in each chapter (RQ-DOC-002).

    The mark is just before the word, to be on its page. That of a word of a title is at the start of the next line, since a title is
    also in the table of contents. The pictures and the blocks of code have none."""
    lines = []
    marked: set[str] = set()
    from_title: list[str] = []
    is_code = False
    for line in text.split("\n"):
        found = [word for word, pattern in INDEX.items() if re.search(pattern, line)]
        if line.startswith("```"):
            is_code = not is_code
        elif line.startswith("#"):
            marked, from_title = set(), found
        elif not is_code and line.strip() and not line.startswith(("!", "<!--", "---", "|--")):
            places = {word: re.search(INDEX[word], line).start() for word in found if word not in marked and word not in from_title}
            places.update({word: LINE_START.match(line).end() for word in from_title})
            for word, place in sorted(places.items(), key=lambda each: each[1], reverse=True):
                line = line[:place] + mark_of(word) + line[place:]
            marked.update(places)
            from_title = []
        lines.append(line)
    return "\n".join(lines)


def without_title(text: str) -> str:
    """The same text without its first title, which the cover shows (RQ-DOC-002)."""
    return re.sub(r"^# .+$", "", text, count=1, flags=re.MULTILINE)


def build(version: str, output: pathlib.Path, root: pathlib.Path = ROOT) -> None:
    """Writes the PDF (RQ-DOC-002). The project itself is not changed: Typst works in a copy of what it reads."""
    import pypandoc
    import typst

    text = with_markdown_pictures((root / SOURCE).read_text(encoding="utf-8"))
    check_links(text)
    pictures = pictures_of(text, SOURCE.parent, root)
    body = pypandoc.convert_text(with_index_marks(with_root_pictures(without_title(text), SOURCE.parent, root)), "typst", format="markdown-smart",
                                 extra_args=["--wrap=none", "--shift-heading-level-by=-1"])
    with tempfile.TemporaryDirectory() as name:
        work = pathlib.Path(name)
        for path in {TEMPLATE, *pictures}:
            (work / path).parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(root / path, work / path)
        (work / BODY).write_text(LINE + body, encoding="utf-8", newline="\n")
        output.parent.mkdir(parents=True, exist_ok=True)
        typst.compile(str(work / TEMPLATE), output=str(output), root=str(work), font_paths=[str(root / FONTS)],
                      ignore_system_fonts=True, sys_inputs={"version": version})


def main() -> int:
    """Reads the arguments of the command (RQ-DOC-002)."""
    parser = argparse.ArgumentParser(description="Makes the PDF of the user manual")
    parser.add_argument("--version", required=True, help="version shown on the cover")
    parser.add_argument("--output", type=pathlib.Path, default=pathlib.Path(DEFAULT_OUTPUT))
    arguments = parser.parse_args()
    try:
        build(arguments.version, arguments.output)
    except Exception as error:  # Pandoc and Typst have their own kinds of errors
        print(f"error: {error}", file=sys.stderr)
        return 1
    print(arguments.output)
    return 0


if __name__ == "__main__":
    sys.exit(main())
