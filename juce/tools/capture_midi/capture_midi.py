#!/usr/bin/env python3
"""Record what the synthesizer sends, and explain it page by page (RQ-TST-010).

It opens an input only and never sends anything. Needs `mido` and `python-rtmidi`, for the ports only.

    python capture_midi.py ports
    python capture_midi.py capture --input "<port>" --output <file>.txt     (Ctrl+C to end)
    python capture_midi.py report <file>.txt <file>.md --title "<title>"
"""
import argparse
import pathlib
import sys
import time

SYSEX_START = 0xF0
OBERHEIM_ID = 0x10
DEVICE_XPANDER = 0x02
DEVICE_MATRIX_12_MULTI = 0x04  # FACT-MID-059
COMMAND_INDEX = 3
ARGUMENTS_INDEX = 4

COMMAND_DUMP = 0x01
COMMAND_STORE = 0x07
COMMAND_PAGE_EDIT = 0x0A
COMMAND_PAGE_SELECT = 0x0B
COMMAND_MODE_BUTTONS = 0x0D
COMMAND_UP_DOWN = 0x0E

# Number of bytes between the command and F7
STORE_SIZE = 1
UP_DOWN_SIZE = 1
PAGE_SELECT_SIZE = 2
MODE_BUTTONS_SIZE = 2
PAGE_EDIT_SIZE = 7
DUMP_HEADER_SIZE = 2

PROGRAM_CHANGE = 0xC0
CONTROL_CHANGE = 0xB0

# FACT-MID-082, FACT-MSR-041: pages of the multi mode of the Xpander
PAGE_NAMES = {
    89: "NAME", 96: "TRANSPOSE", 97: "PAN", 98: "CV/MIDI", 99: "ZONE", 100: "ZONE INPUT", 101: "ZONE LIMITS",
    102: "ZONE MODE", 103: "VOLUME", 104: "VIB", 105: "MISC", 106: "DETUNE",
}
# FACT-MID-078, from bit 0
MODE_BUTTONS = ["SINGLE", "MULTI"] + [f"PATCH EDIT {voice}" for voice in range(1, 7)]
# FACT-MID-075: first identifier of each row of controls
CONTROLS = ((0x18, "knob"), (0x08, "bottom button"), (0x00, "top button"))
CONTROLS_PER_ROW = 6
DUMP_TYPES = {0: "single patch", 1: "multi patch"}

POLL_SECONDS = 0.002
UNKNOWN = "unknown"


def unsigned(low, high):
    """RQ-TST-010: 8 bits sent in two bytes, bits 0 to 6 first."""
    return low | (high & 1) << 7


def signed(low, high):
    """RQ-TST-010: the same 8 bits, read as a two's complement number."""
    value = unsigned(low, high)
    return value - 256 if value > 127 else value


def page_title(page, subpage):
    """RQ-TST-010: number, name if known, and subpage."""
    name = PAGE_NAMES.get(page)
    return f"page {page}{' ' + name if name else ''}, subpage {subpage}"


def selected_page(message):
    """RQ-TST-010: (page, subpage) when the message selects a page, else None."""
    head = bytes([SYSEX_START, OBERHEIM_ID, DEVICE_XPANDER, COMMAND_PAGE_SELECT])
    if message.startswith(head) and len(message) == ARGUMENTS_INDEX + PAGE_SELECT_SIZE + 1:
        return message[ARGUMENTS_INDEX], message[ARGUMENTS_INDEX + 1]
    return None


def describe_page_edit(arguments):
    """RQ-TST-010: control, movement and value of an edit."""
    identifier = arguments[1]
    for first, name in CONTROLS:
        if first <= identifier < first + CONTROLS_PER_ROW:
            moved = signed(arguments[3], arguments[4])
            movement = f"{moved:+d}" if moved else "0"
            return f"{name} {identifier - first + 1}, moved {movement}, value {signed(arguments[5], arguments[6])}"
    return UNKNOWN


def describe_mode_buttons(arguments):
    """RQ-TST-010: names of the mode and voice buttons pressed."""
    bits = unsigned(*arguments)
    return "buttons " + ", ".join(name for bit, name in enumerate(MODE_BUTTONS) if bits >> bit & 1)


def describe_dump(device, arguments):
    """RQ-TST-010: type, program and size of a patch dump."""
    kind = DUMP_TYPES.get(arguments[0])
    if kind is None:
        return UNKNOWN
    synth = " (Matrix-12)" if device == DEVICE_MATRIX_12_MULTI else ""
    return f"{kind} dump{synth}, program {arguments[1]}, {len(arguments) - DUMP_HEADER_SIZE} data bytes"


def describe_sysex(message):
    """RQ-TST-010: meaning of an Oberheim message, "unknown" rather than a guess."""
    if len(message) <= ARGUMENTS_INDEX or message[1] != OBERHEIM_ID:
        return UNKNOWN
    device, command, arguments = message[2], message[COMMAND_INDEX], message[ARGUMENTS_INDEX:-1]
    if command == COMMAND_DUMP and device in (DEVICE_XPANDER, DEVICE_MATRIX_12_MULTI) \
            and len(arguments) >= DUMP_HEADER_SIZE:
        return describe_dump(device, arguments)
    if device != DEVICE_XPANDER:
        return UNKNOWN
    page = selected_page(message)
    if page is not None:
        return page_title(*page)
    shape = (command, len(arguments))
    if shape == (COMMAND_PAGE_EDIT, PAGE_EDIT_SIZE):
        return describe_page_edit(arguments)
    if shape == (COMMAND_MODE_BUTTONS, MODE_BUTTONS_SIZE):
        return describe_mode_buttons(arguments)
    if shape == (COMMAND_STORE, STORE_SIZE):
        return f"store in program {arguments[0]}"
    if shape == (COMMAND_UP_DOWN, UP_DOWN_SIZE):
        return f"+/- key, value {arguments[0]:02X}H"
    return UNKNOWN


def describe(message):
    """RQ-TST-010: meaning of any message."""
    if message[0] == SYSEX_START:
        return describe_sysex(message)
    status, channel = message[0] & 0xF0, (message[0] & 0x0F) + 1
    if status == PROGRAM_CHANGE:
        return f"program change {message[1]}, channel {channel}"
    if status == CONTROL_CHANGE:
        return f"controller {message[1]}, value {message[2]}, channel {channel}"
    return UNKNOWN


def write_entry(stream, seconds, message):
    """RQ-TST-010: one line per message, written at once so that nothing is lost when the capture is stopped."""
    stream.write(f"{seconds:.3f} {message.hex(' ').upper()}\n")
    stream.flush()


def read_entries(lines):
    """RQ-TST-010: (seconds, bytes) of each line; comments and blank lines are skipped."""
    entries = []
    for line in lines:
        if line.strip() and not line.startswith("#"):
            seconds, _, text = line.strip().partition(" ")
            entries.append((float(seconds), bytes.fromhex(text)))
    return entries


def make_report(entries, title):
    """RQ-TST-010: Markdown, one section for each visit of a page, with a title of its own."""
    lines = [f"# {title}", "", "Time in seconds, bytes, meaning."]
    visits = {}
    section = None
    for seconds, message in entries:
        page = selected_page(message)
        heading = None
        if page is not None:
            visits[page] = visits.get(page, 0) + 1
            name = page_title(*page)
            heading = name[0].upper() + name[1:] + (f", visit {visits[page]}" if visits[page] > 1 else "")
        elif section is None:
            heading = "Before any page"
        if heading is not None:
            if section is not None:
                lines.append("```")
            section = heading
            lines += ["", f"## {heading}", "```"]
        lines.append(f"{seconds:9.3f}  {message.hex(' ').upper()}  {describe(message)}")
    if section is not None:
        lines.append("```")
    return "\n".join(lines) + "\n"


def record(messages, stream, clock):
    """RQ-TST-010: write each message as it comes, with its time from the start; return their number."""
    start = clock()
    count = 0
    for message in messages:
        seconds = clock() - start
        write_entry(stream, seconds, message)
        print(f"{seconds:9.3f}  {describe(message)}", flush=True)
        count += 1
    return count


def received(port):
    """RQ-TST-010: bytes of the messages of an input, until Ctrl+C."""
    try:
        while True:
            for message in port.iter_pending():
                yield bytes(message.bytes())
            time.sleep(POLL_SECONDS)
    except KeyboardInterrupt:
        return


def capture(input_name, output):
    """RQ-TST-010: record an input into a new file."""
    import mido
    with mido.open_input(input_name) as port, open(output, "x", encoding="utf-8", newline="\n") as stream:
        stream.write(f"# input: {input_name}\n# started: {time.strftime('%Y-%m-%d %H:%M:%S')}\n")
        print("Recording. Ctrl+C to end.", flush=True)
        count = record(received(port), stream, time.monotonic)
    print(f"{count} messages in {output}")


def main(arguments=None):
    """RQ-TST-010: command line."""
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    commands = parser.add_subparsers(dest="command", required=True)
    commands.add_parser("ports", help="list the MIDI inputs")
    capture_parser = commands.add_parser("capture", help="record an input")
    capture_parser.add_argument("--input", required=True)
    capture_parser.add_argument("--output", required=True)
    report_parser = commands.add_parser("report", help="explain a recording")
    report_parser.add_argument("log", type=pathlib.Path)
    report_parser.add_argument("report", type=pathlib.Path)
    report_parser.add_argument("--title", required=True)
    options = parser.parse_args(arguments)
    if options.command == "ports":
        import mido
        print("\n".join(mido.get_input_names()))
    elif options.command == "capture":
        capture(options.input, options.output)
    else:
        entries = read_entries(options.log.read_text(encoding="utf-8").splitlines())
        options.report.write_bytes(make_report(entries, options.title).encode("utf-8"))
    return 0


if __name__ == "__main__":
    sys.exit(main())
