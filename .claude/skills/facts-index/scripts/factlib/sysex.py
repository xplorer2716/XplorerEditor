"""Content of Oberheim Xpander and Matrix-12 `.syx` files (RQ-IDX-006, DEC-IDX-005)."""
from itertools import groupby

from .model import Draft

START, END = 0xF0, 0xF7
OBERHEIM = 0x10
COMMAND_INDEX = 3
DUMP_HEADER_LENGTH = 6
SHOWN_BYTES = 7
DUMP = 0x01
SINGLE = 0
DUMP_TYPES = {SINGLE: "single", 1: "multi"}
COMMANDS = {
    0x00: "dump request", 0x02: "all data dump request", 0x04: "copy", 0x07: "store", 0x0A: "parameter edit", 0x0B: "page select",
}
NAME_LENGTH = 8
SYSEX_KIND = "sysex"
KEY = "sysex"


def _messages(data):
    """Splits a file into its system exclusive messages (RQ-IDX-006)."""
    position = 0
    while (start := data.find(START, position)) >= 0:
        end = data.find(END, start)
        position = len(data) if end < 0 else end + 1
        yield data[start:position]


def _is_dump(message):
    """Tells a dump of a single or multi patch (RQ-IDX-006)."""
    return (len(message) > DUMP_HEADER_LENGTH and message[1] == OBERHEIM and message[COMMAND_INDEX] == DUMP
            and message[COMMAND_INDEX + 1] in DUMP_TYPES)


def _content(message):
    """Data of a dump: each byte comes as its 7 low bits, then its high bit (RQ-IDX-006)."""
    raw = message[DUMP_HEADER_LENGTH:].rstrip(bytes([END]))
    return bytes(low | (high & 1) << 7 for low, high in zip(raw[::2], raw[1::2]))


def _describe(message):
    """Fields of one message; the data of a multi patch are not interpreted (RQ-IDX-006)."""
    if _is_dump(message):
        kind, program = DUMP_TYPES[message[COMMAND_INDEX + 1]], message[COMMAND_INDEX + 2]
        return f"{kind} patch dump, device {message[2]:02X}H, program {program}, {len(_content(message))} data bytes"
    if len(message) > COMMAND_INDEX and message[1] == OBERHEIM and message[COMMAND_INDEX] in COMMANDS:
        return f"{COMMANDS[message[COMMAND_INDEX]]} {message[COMMAND_INDEX + 1:-1].hex(' ')}".strip()
    return "unknown message " + message[:SHOWN_BYTES].hex(" ")


def _name(message):
    """Name at the end of a single patch, else nothing (RQ-IDX-006)."""
    if not _is_dump(message) or message[COMMAND_INDEX + 1] != SINGLE:
        return ""
    return " ".join("".join(chr(byte) if 0x20 <= byte < 0x7F else " " for byte in _content(message)[-NAME_LENGTH:]).split())


def extract(file):
    """One fact for the whole patch file (RQ-IDX-006)."""
    data = file.path.read_bytes()
    messages = list(_messages(data))
    names = [name for name in map(_name, messages) if name]
    groups = [(text, len(list(same))) for text, same in groupby(map(_describe, messages))]
    parts = [text if count == 1 else f"{count} x {text}" for text, count in groups]
    text = f"{file.path.name}; {len(data)} bytes; {len(messages)} messages: " + "; ".join(parts)
    return [Draft(KEY, f"bytes 0-{len(data) - 1}", SYSEX_KIND, ", ".join(names) or file.path.name, text)]
