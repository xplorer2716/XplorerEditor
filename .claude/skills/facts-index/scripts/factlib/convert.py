"""Conversion of documents to page texts, stored under version control (RQ-IDX-004, RQ-IDX-009, DEC-IDX-005, DEC-IDX-006)."""
import io
import json
import os
import re
import subprocess
from collections import Counter
from concurrent.futures import ThreadPoolExecutor
from dataclasses import dataclass

from .inventory import sha256
from .model import INDEX_FOLDER

TEXT_FOLDER = "text"
PAGE_MARK = "=== page {} ==="
MAJOR, MINOR = 0, 1
HEADING_MARKS = ("=== # ", "=== ## ")
IMAGE_SUFFIXES = {".jpg", ".jpeg", ".png"}
HTML_SUFFIXES = {".htm", ".html"}
OCR_DPI = 300
OCR_IMAGE_SCALE = 3
OCR_WORKERS = max(1, (os.cpu_count() or 2) - 2)
MIN_TEXT_LENGTH = 50
HEADING_LENGTH = range(3, 90)
BOLD_FLAG = 16
MAJOR_HEADING = re.compile(r"(?i:SECTION \d)|\d+\.\d|[a-z]\. ?[A-Z]{4}")
NUMBERED_HEADING = re.compile(r"(?:\d{1,2}(?:\.\d\w?)?|[a-zA-Z])(?:[.)] *| +)\S*[^\W\d_]{2}")
LONE_MARKS = re.compile(r"^[•–-]\s*|\s+[–-]$")
DISPLAYED_VALUE = re.compile(r"[-+]?\d+ to |(?:ON|OFF) [-–]|.*\*{3}")
DOT_LEADER = "...."
TABLE_HEADERS = {"Number", "Parameter", "Function", "Range", "Description", "Remarks"}


@dataclass(frozen=True)
class Converted:
    """Text of a document, page by page (DEC-IDX-006)."""
    tool: str
    ocr: bool
    pages: list


def _spaces(line):
    """A line with single spaces, for comparisons (RQ-IDX-001)."""
    return " ".join(line.split())


def _letters(text):
    """Letters and digits only: the layout adds spaces and joins lone marks to a heading (RQ-IDX-001)."""
    return re.sub(r"[\W_]+", "", text)


def is_heading(text):
    """Tells a heading from a bold value, reference, table header or sentence (RQ-IDX-001)."""
    if len(text) not in HEADING_LENGTH or text in TABLE_HEADERS or DOT_LEADER in text or DISPLAYED_VALUE.match(text):
        return False
    if text.endswith(".") and text != text.upper():
        return False
    return text[0].isupper() or bool(NUMBERED_HEADING.match(text))


def _headings(page):
    """Headings of a page with their level: bold lines, or lines larger than its usual text (RQ-IDX-001)."""
    lines, sizes = [], Counter()
    for block in page.get_text("dict")["blocks"]:
        for line in block.get("lines", []):
            spans = [span for span in line["spans"] if span["text"].strip()]
            for span in spans:
                sizes[round(span["size"])] += len(span["text"])
            if spans:
                lines.append(spans)
    usual = sizes.most_common(1)[0][0] if sizes else 0
    headings = {}
    for spans in lines:
        text = _spaces("".join(span["text"] for span in spans))
        large = all(round(span["size"]) > usual + 1 for span in spans)
        if is_heading(text) and (large or all(span["flags"] & BOLD_FLAG for span in spans)):
            headings[_letters(text)] = MAJOR if large or MAJOR_HEADING.match(text) else MINOR
    return headings


def _marked(text, headings):
    """A heading line with its mark, or nothing; what stands on the right of a numbered major one is text (RQ-IDX-001)."""
    letters = _letters(text)
    if letters in headings:
        return HEADING_MARKS[headings[letters]] + LONE_MARKS.sub("", text)
    words = text.split() if NUMBERED_HEADING.match(text) else []
    for count in range(1, len(words)):
        left, right = " ".join(words[:count]), " ".join(words[count:])
        if headings.get(_letters(left)) == MAJOR and _letters(right) in headings:
            return HEADING_MARKS[MAJOR] + left + "\n" + LONE_MARKS.sub("", right)
    return ""


def _layout(page):
    """Text of a page as laid out, with its headings marked (RQ-IDX-001)."""
    headings, lines = _headings(page), []
    for line in page.get_text(sort=True).replace("\t", " ").replace("\xa0", " ").splitlines():
        lines.append(_marked(_spaces(line), headings) or line.rstrip())
    return "\n".join(lines)


def _tesseract(arguments, data=None):
    """Runs Tesseract on one thread, so that pages can run side by side (RQ-IDX-004)."""
    done = subprocess.run(["tesseract", *arguments], input=data, capture_output=True, check=True,
                          env={**os.environ, "OMP_THREAD_LIMIT": "1"})
    return done.stdout.decode("utf-8").replace("\r\n", "\n").replace("\f", "")


def _scans(file):
    """Page images of a scanned PDF, or the photograph itself enlarged: it is too small for OCR as is (RQ-IDX-009)."""
    if file.path.suffix.lower() in IMAGE_SUFFIXES:
        from PIL import Image
        with Image.open(file.path) as image:
            size = (image.width * OCR_IMAGE_SCALE, image.height * OCR_IMAGE_SCALE)
            buffer = io.BytesIO()
            image.convert("L").resize(size, Image.Resampling.LANCZOS).save(buffer, "PNG")
        return [buffer.getvalue()]

    import pymupdf
    with pymupdf.open(file.path) as document:
        return [page.get_pixmap(dpi=OCR_DPI, colorspace=pymupdf.csGRAY).tobytes("png") for page in document]


def _ocr(file):
    """Reads every page image with Tesseract (RQ-IDX-009)."""
    arguments = ["stdin", "stdout", "-l", file.source.ocr, "--dpi", str(OCR_DPI)]
    with ThreadPoolExecutor(OCR_WORKERS) as pool:
        pages = list(pool.map(lambda image: _tesseract(arguments, image), _scans(file)))
    version = _tesseract(["--version"]).split("\n")[0]
    return Converted(f"{version}, {file.source.ocr}, {OCR_DPI} dpi", True, pages)


def run(file):
    """Converts a document with the tool of its format (DEC-IDX-005)."""
    suffix = file.path.suffix.lower()
    if suffix in HTML_SUFFIXES:
        import importlib.metadata
        from markitdown import MarkItDown
        text = MarkItDown().convert(str(file.path)).text_content.replace("\r\n", "\n")
        return Converted(f"markitdown {importlib.metadata.version('markitdown')}", False, [text])

    if suffix in IMAGE_SUFFIXES:
        return _ocr(file)

    import pymupdf
    with pymupdf.open(file.path) as document:
        if any(len(page.get_text().strip()) >= MIN_TEXT_LENGTH for page in document):
            return Converted(f"PyMuPDF {pymupdf.__version__}", False, [_layout(page) for page in document])
        if not file.source.ocr:
            raise ValueError(f"{file.rel} is a scan: give its source {file.source.tri} an \"ocr\" language")
    return _ocr(file)


def _store(path, digest, converted):
    """Writes the header line, then the marked pages (DEC-IDX-006)."""
    header = json.dumps({"sha256": digest, "tool": converted.tool, "ocr": converted.ocr})
    pages = (f"{PAGE_MARK.format(number)}\n{page.strip(chr(10))}\n" for number, page in enumerate(converted.pages, 1))
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes((header + "\n" + "".join(pages)).encode("utf-8"))


def _read(path):
    """Reads a stored text as (header, pages) (DEC-IDX-006)."""
    first, *lines = path.read_text(encoding="utf-8").split("\n")
    pages = []
    for line in lines:
        if line == PAGE_MARK.format(len(pages) + 1):
            pages.append([])
        elif pages:
            pages[-1].append(line)
    return json.loads(first), pages


def pages_of(file):
    """Pages of a document as (OCR mark, lists of lines), converted only when its source changed (RQ-IDX-004)."""
    path = file.root / INDEX_FOLDER / TEXT_FOLDER / (file.rel + ".txt")
    digest = sha256(file.path)
    if not path.exists() or _read(path)[0]["sha256"] != digest:
        _store(path, digest, run(file))
    header, pages = _read(path)
    return header["ocr"], pages
