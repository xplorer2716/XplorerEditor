"""Text helpers shared by the document extractors (RQ-IDX-001, DEC-IDX-004)."""
import re

PART_LENGTH = 1800
SLUG_LENGTH = 60


def slug(title):
    """Stable form of a title for a fact key (DEC-IDX-004)."""
    return re.sub(r"\W+", "-", title.lower()).strip("-")[:SLUG_LENGTH]


def parts(lines):
    """Groups lines into texts of limited length, cut between lines (RQ-IDX-001)."""
    part, length = [], 0
    for line in lines:
        if part and length + len(line) > PART_LENGTH:
            yield "\n".join(part)
            part, length = [], 0
        part.append(line)
        length += len(line) + 1
    if part:
        yield "\n".join(part)


def decode(data):
    """Text of a file in UTF-8, or else in the Windows code page, with plain line ends (RQ-IDX-010)."""
    try:
        text = data.decode("utf-8-sig")
    except UnicodeDecodeError:
        text = data.decode("cp1252", errors="replace")
    return text.replace("\r\n", "\n")
