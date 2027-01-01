"""Choice of the extractor of each file format (RQ-IDX-001, DEC-IDX-005)."""
from . import code, documents, inventory, languages, markdown, sheet, sysex
from .convert import HTML_SUFFIXES, IMAGE_SUFFIXES

DOCUMENT_SUFFIXES = {".pdf", *documents.TEXT_SUFFIXES, *HTML_SUFFIXES, *IMAGE_SUFFIXES}
BY_SUFFIX = {
    ".md": markdown.extract,
    ".ods": sheet.extract,
    sheet.XLSX_SUFFIX: sheet.extract,
    ".syx": sysex.extract,
    **dict.fromkeys(languages.BY_SUFFIX, code.extract),
    **dict.fromkeys(DOCUMENT_SUFFIXES, documents.extract),
}


def extract(file):
    """Facts of one file; formats without an extractor get an inventory entry (DEC-IDX-005)."""
    return BY_SUFFIX.get(file.path.suffix.lower(), inventory.extract)(file)
