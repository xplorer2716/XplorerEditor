"""Inventory entry for files without readable content (RQ-IDX-001, DEC-IDX-005)."""
import hashlib
import zipfile

from .model import Draft

FILE_KIND = "file"
FILE_KEY = "file"
WHOLE_FILE = "whole file"
ARCHIVE_SUFFIX = ".zip"


def sha256(path):
    """SHA-256 of a file in hexadecimal (RQ-IDX-010)."""
    return hashlib.sha256(path.read_bytes()).hexdigest()


def file_fact(file, details=""):
    """One fact that states the existence of a file (RQ-IDX-001)."""
    text = f"{file.source.title}; {file.path.stat().st_size} bytes; sha256 {sha256(file.path)}"
    return Draft(FILE_KEY, WHOLE_FILE, FILE_KIND, file.path.name, f"{text}; {details}" if details else text)


def extract(file):
    """Inventory entry of a file, with the member names of an archive (DEC-IDX-005)."""
    if file.path.suffix.lower() == ARCHIVE_SUFFIX:
        with zipfile.ZipFile(file.path) as archive:
            return [file_fact(file, "contains " + ", ".join(sorted(archive.namelist())))]
    return [file_fact(file)]
