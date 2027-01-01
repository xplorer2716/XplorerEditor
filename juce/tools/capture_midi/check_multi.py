#!/usr/bin/env python3
"""Check what a real Xpander accepts in multi mode (RQ-TST-011). Needs `mido` and `python-rtmidi`.

The whole memory is saved first. Only multi patch 99 is written, then put back.

    python check_multi.py --input "<port>" --output "<port>" --folder <new folder>

Without any argument, the ports are asked, and the report goes into a new folder beside the program.
"""
import argparse
import dataclasses
import pathlib
import platform
import sys
import time

SYSEX_HEAD = bytes([0xF0, 0x10, 0x02])
SYSEX_END = bytes([0xF7])
COMMAND_REQUEST = 0x00
COMMAND_DUMP = 0x01
COMMAND_ALL_DATA = 0x02
COMMAND_STORE = 0x07
COMMAND_PAGE_EDIT = 0x0A
COMMAND_PAGE_SELECT = 0x0B
COMMAND_MODE_BUTTONS = 0x0D
COMMAND_UP_DOWN = 0x0E
PROGRAM_CHANGE = 0xC0

SINGLE, MULTI = 0, 1
BUTTON_SINGLE = 0x01
BUTTON_MULTI = 0x02
BUTTON_VOICE_1 = 0x04
KEY_TO_IDENTIFY = 0x04  # FACT-MSR-046: seen, + or - unknown
FIRST_KNOB = 0x18
FIRST_BUTTON = 0x08

DUMP_HEADER_SIZE = 6
MULTI_VALUES = 58
MEMORY_PATCHES = 200
MEMORY_BYTES = 52200  # FACT-MSR-005

PAGE_VCO_1 = 0x20

TEST_PROGRAM = 99
OTHER_PROGRAM = 98
KEY_TEST_PROGRAM = 10
VOICE_TEST_PATCH = 42
FIRST_VOICE_PATCH_INDEX = 44

DELAY_SECONDS = 0.1  # FACT-MSR-007: right from 50 ms
POLL_SECONDS = 0.005
ANSWER_SECONDS = 3.0
MEMORY_IDLE_SECONDS = 5.0


class CheckStopped(Exception):
    """RQ-TST-011: the synthesizer did not do what the protection of its memory needs."""


@dataclasses.dataclass(frozen=True)
class Edit:
    """RQ-TST-011: one value of the patch, and the control that changes it (FACT-MSR-043)."""
    name: str
    page: int
    subpage: int
    control: int  # from 0
    index: int  # place in the dump, FACT-MSR-040
    delta: int
    button: bool = False  # a switch, which only carries its value


# Valid multi patch, every value in the middle of its range where it can be
BASE = ([0] * 6 + [30] * 6 + [3] * 6 + [30, 0, 2, 30, 1, 1, 30, 30] + [5] * 6 + [5] * 3 + [30, 60] * 3 + [2] * 3
        + [10, 11, 12, 13, 14, 15] + list(b"TEST 008"))


def voice_edits(name, page, first_index, deltas):
    """RQ-TST-011: knob n for voice n."""
    return [Edit(f"{name} {n + 1}", page, 0, n, first_index + n, delta) for n, delta in enumerate(deltas)]


EDITS = (
    voice_edits("VOLUME", 103, 6, (1, -1, 2, -2, 10, -10))
    + voice_edits("PAN", 97, 12, (1, -1, 2, -2, 3, -3))
    + voice_edits("TRANSPOSE", 96, 0, (1, -1, 2, -2, 12, -12))
    + voice_edits("CV/MIDI", 98, 26, (1, -1, 2, -2, 10, -5))
    + [Edit("VIB speed", 104, 0, 0, 18, 3), Edit("VIB wave", 104, 0, 1, 20, 1), Edit("VIB amplitude", 104, 0, 5, 21, -3),
       Edit("VIB lag", 104, 1, 0, 19, 1, button=True), Edit("VIB speed source", 104, 1, 1, 22, 1),
       Edit("VIB speed amount", 104, 1, 2, 24, 4), Edit("VIB amplitude source", 104, 1, 4, 23, -1),
       Edit("VIB amplitude amount", 104, 1, 5, 25, -4)]
    + [Edit(f"ZONE INPUT {n + 1}", 100, 0, 2 * n, 32 + n, delta) for n, delta in enumerate((1, -1, 11))]
    + [Edit(f"ZONE LIMIT {n + 1}", 101, 0, n, 35 + n, delta) for n, delta in enumerate((1, -1, 2, -2, 5, -5))]
    + [Edit(f"ZONE MODE {n + 1}", 102, 0, 2 * n, 41 + n, delta) for n, delta in enumerate((1, -1, 3))]
    + [Edit("NAME character 1", 89, 0, 2, 50, 1)]
)


def sysex(*data):
    """RQ-TST-011: message to the Xpander."""
    return SYSEX_HEAD + bytes(data) + SYSEX_END


def two_bytes(value):
    """RQ-TST-011: 8 bits in two bytes, bits 0 to 6 first."""
    return value & 0x7F, value >> 7 & 1


def make_dump(kind, program, values):
    """RQ-TST-011: patch dump."""
    return sysex(COMMAND_DUMP, kind, program, *(byte for value in values for byte in two_bytes(value)))


def values_of(dump):
    """RQ-TST-011: values of a patch dump."""
    data = dump[DUMP_HEADER_SIZE:-1]
    return [low | (high & 1) << 7 for low, high in zip(data[::2], data[1::2])]


def make_edit(control, moved, value):
    """RQ-TST-011: edit on the current page."""
    return sysex(COMMAND_PAGE_EDIT, 0, control, 0, *two_bytes(moved), *two_bytes(value))


def by_movement(edit):
    """RQ-TST-011: as a knob of the panel, its movement only."""
    return make_edit(FIRST_KNOB + edit.control, edit.delta, 0)


def by_button_value(edit):
    """RQ-TST-011: as a button under the display, the value itself."""
    return make_edit(FIRST_BUTTON + edit.control, 0, BASE[edit.index] + edit.delta)


def by_knob_value(edit):
    """RQ-TST-011: a knob that carries the value without movement, documented by FACT-MID-075."""
    return make_edit(FIRST_KNOB + edit.control, 0, BASE[edit.index] + edit.delta)


WAYS = (("knob, movement", by_movement), ("button, value", by_button_value), ("knob, value", by_knob_value))


def is_dump(message, kind=None, program=None):
    """RQ-TST-011: true for a patch dump, of this patch if given."""
    return (message.startswith(SYSEX_HEAD + bytes([COMMAND_DUMP])) and len(message) > DUMP_HEADER_SIZE
            and kind in (None, message[4]) and program in (None, message[5]))


class Link:
    """RQ-TST-011: messages sent with a delay, answers awaited, both given to the log."""

    def __init__(self, send, poll, sleep=time.sleep, clock=time.monotonic, log=lambda sign, seconds, message: None):
        self._send, self._poll, self._sleep, self._clock, self._log = send, poll, sleep, clock, log
        self._start = clock()
        self.delay = DELAY_SECONDS  # changed by check_multi_editor.py

    def send(self, *messages):
        """RQ-TST-011: send, then leave time to the synthesizer."""
        for message in messages:
            self._log(">", self._clock() - self._start, message)
            self._send(message)
            self._sleep(self.delay)

    def receive(self):
        """RQ-TST-011: messages received since the last call."""
        messages = self._poll()
        for message in messages:
            self._log("<", self._clock() - self._start, message)
        return messages

    def program(self, kind, number):
        """RQ-TST-011: dump of a stored patch, asked alone; None without an answer."""
        self.receive()
        self.send(sysex(COMMAND_REQUEST, kind, number))
        deadline = self._clock() + ANSWER_SECONDS
        while self._clock() < deadline:
            for message in self.receive():
                if is_dump(message, kind, number):
                    return message
            self._sleep(POLL_SECONDS)
        return None

    def memory(self):
        """RQ-TST-011: every patch of the memory, by type and number; stops when nothing comes any more.
        Always from the same page: two values of the dump of single patch 00 depend on the page shown (FACT-MSR-071)."""
        self.receive()
        self.send(sysex(COMMAND_PAGE_SELECT, PAGE_VCO_1, 0), sysex(COMMAND_ALL_DATA, 0))
        patches = {}
        deadline = self._clock() + MEMORY_IDLE_SECONDS
        while self._clock() < deadline and len(patches) < MEMORY_PATCHES:
            for message in self.receive():
                if is_dump(message):
                    patches[message[4], message[5]] = message
                    deadline = self._clock() + MEMORY_IDLE_SECONDS
            self._sleep(POLL_SECONDS)
        return patches


class Session:
    """RQ-TST-011: the steps, on multi patch 99 only."""

    def __init__(self, link, memory, channel):
        self.link, self.memory, self.channel = link, memory, channel

    def select(self, number):
        """RQ-TST-011: program change, a multi patch or the single patch of the selected voice (FACT-MSR-044)."""
        self.link.send(bytes([PROGRAM_CHANGE | self.channel - 1, number]))

    def press(self, bits):
        """RQ-TST-011: mode or voice button."""
        self.link.send(sysex(COMMAND_MODE_BUTTONS, *two_bytes(bits)))

    def enter_multi(self):
        """RQ-TST-011: multi mode whatever the mode before. MULTI alone, already in this mode, would compare the patch with
        the stored one, and the Xpander then refuses to store or to change patch (FACT-OWM-087, FACT-OWM-216)."""
        self.press(BUTTON_SINGLE)
        self.press(BUTTON_MULTI)

    def load_base(self):
        """RQ-TST-011: write the base into multi patch 99, then play it."""
        self.link.send(make_dump(MULTI, TEST_PROGRAM, BASE))
        self.enter_multi()
        self.select(OTHER_PROGRAM)
        self.select(TEST_PROGRAM)

    def read(self):
        """RQ-TST-011: values of multi patch 99 in the memory."""
        dump = self.link.program(MULTI, TEST_PROGRAM)
        if dump is None:
            raise CheckStopped("no answer to the request of multi patch 99")
        return values_of(dump)

    def store(self):
        """RQ-TST-011: store, no voice being selected, then check that no single patch was written instead (FACT-MSR-045)."""
        self.link.send(sysex(COMMAND_STORE, TEST_PROGRAM))
        if self.link.program(SINGLE, TEST_PROGRAM) != self.memory[SINGLE, TEST_PROGRAM]:
            raise CheckStopped("single patch 99 is not the saved one after a store")

    def check_way(self, name, make_message):
        """RQ-TST-011: every edit in one way; a result for each, and for what should not have changed."""
        self.load_base()
        page = None
        for edit in EDITS:
            if (edit.page, edit.subpage) != page:
                page = (edit.page, edit.subpage)
                self.link.send(sysex(COMMAND_PAGE_SELECT, *page))
            self.link.send(make_edit(edit.control, 0, BASE[edit.index] + edit.delta) if edit.button
                           else make_message(edit))
        not_stored = self.read()
        self.store()
        values = self.read()
        lines = []
        for edit in EDITS:
            base, wanted, found = BASE[edit.index], (BASE[edit.index] + edit.delta) & 0xFF, values[edit.index]
            verdict = "right" if found == wanted else "ignored" if found == base else "WRONG"
            lines.append(f"- {name}, {edit.name}: {verdict} (from {base}, wanted {wanted}, found {found})")
        edited = {edit.index for edit in EDITS}
        others = [(i, BASE[i], found) for i, found in enumerate(values) if i not in edited and found != BASE[i]]
        lines.append(f"- {name}, other values changed (place, before, after): {others or 'none'}")
        return lines, not_stored != BASE

    def check_voice(self):
        """RQ-TST-011: single patch of voice 1 by PATCH EDIT then program change."""
        self.load_base()
        self.press(BUTTON_VOICE_1)
        self.select(VOICE_TEST_PATCH)
        self.press(BUTTON_MULTI)  # leaves the voice: does not compare
        self.store()
        found = self.read()[FIRST_VOICE_PATCH_INDEX]
        verdict = "right" if found == VOICE_TEST_PATCH else f"wrong, {found} instead of {VOICE_TEST_PATCH}"
        return f"- Single patch of a voice by program change: {verdict}"

    def check_key(self, ask):
        """RQ-TST-011: number shown after one of the two keys, read by the owner."""
        self.enter_multi()
        self.select(KEY_TEST_PROGRAM)
        self.link.send(sysex(COMMAND_UP_DOWN, KEY_TO_IDENTIFY))
        shown = ask(f"Number of the multi patch shown by the Xpander now (it was {KEY_TEST_PROGRAM}): ").strip()
        return f"- 0E {KEY_TO_IDENTIFY:02X} from program {KEY_TEST_PROGRAM} gives: {shown or 'not read'}"

    def run(self, results, ask):
        """RQ-TST-011: all the steps, in order."""
        request = self.link.program(MULTI, TEST_PROGRAM) == self.memory[MULTI, TEST_PROGRAM]
        results.append(f"- Request of one multi patch: {'right' if request else 'WRONG or no answer'}")
        if not request:
            raise CheckStopped("one multi patch cannot be read, so nothing is written")
        self.load_base()
        stored = self.read() == BASE
        results.append(f"- Multi dump stored as sent, without a store: {'right' if stored else 'WRONG'}")
        if not stored:
            raise CheckStopped("the dump is not stored as sent")
        for name, make_message in WAYS:
            lines, seen = self.check_way(name, make_message)
            results.append(f"- Edits not stored in the patch requested: {'yes' if seen else 'no'} ({name})")
            results += lines
        results.append(self.check_voice())
        results.append(self.check_key(ask))

    def restore(self):
        """RQ-TST-011: put multi patch 99 back, and single patch 99 if it changed."""
        self.link.send(self.memory[MULTI, TEST_PROGRAM])
        if self.link.program(SINGLE, TEST_PROGRAM) not in (None, self.memory[SINGLE, TEST_PROGRAM]):
            self.link.send(self.memory[SINGLE, TEST_PROGRAM])

    def repair(self, found):
        """RQ-TST-012: patches that differ from the saved ones, each read again alone to be sure, then put back.
        Return what was changed, as text; a patch that was only badly received is not written."""
        lines = []
        for key in sorted(self.memory):
            if found.get(key) == self.memory[key]:
                continue
            again = self.link.program(*key)
            if again is None or again == self.memory[key]:
                lines.append(f"{patch_name(key)} badly received, not changed")
                continue
            saved, changed = values_of(self.memory[key]), values_of(again)
            places = [(i, a, b) for i, (a, b) in enumerate(zip(saved, changed)) if a != b]
            self.link.send(self.memory[key])
            state = "put back" if self.link.program(*key) == self.memory[key] else "NOT PUT BACK"
            lines.append(f"{patch_name(key)} CHANGED (place, before, after): {places}, {state}")
        return lines


def patch_name(key):
    """RQ-TST-011: S00 to S99, M00 to M99."""
    return f"{'M' if key[0] == MULTI else 'S'}{key[1]:02d}"


def check(link, save, ask, channel=1, session_class=Session):
    """RQ-TST-011, RQ-TST-012: save, check, put back, compare; return the lines of the report."""
    memory = link.memory()
    size = sum(len(message) for message in memory.values())
    if len(memory) != MEMORY_PATCHES or size != MEMORY_BYTES:
        raise CheckStopped(f"memory not complete: {len(memory)} patches, {size} bytes. Nothing was written")
    save(b"".join(memory[key] for key in sorted(memory)))
    session = session_class(link, memory, channel)
    results = []
    try:
        session.run(results, ask)
    except (CheckStopped, OSError, KeyboardInterrupt) as error:
        results.append(f"- STOPPED: {type(error).__name__} {error}")
    finally:
        session.restore()
    different = session.repair(link.memory())
    results.append("- Memory at the end: " + ("; ".join(different) or "equal to the saved one"))
    return results


def choose(title, names, ask):
    """RQ-TST-012: one of the ports, by its number."""
    print(f"\n{title}:")
    for number, name in enumerate(names, 1):
        print(f"  {number}. {name}")
    while True:
        answer = ask("Number: ").strip()
        if answer.isdigit() and 1 <= int(answer) <= len(names):
            return names[int(answer) - 1]


def ask_arguments(inputs, outputs, ask):
    """RQ-TST-012: command line made from the answers, for a computer without Python."""
    if not inputs or not outputs:
        raise CheckStopped("no MIDI port on this computer")
    source = choose("MIDI input, where the Xpander sends", inputs, ask)
    target = choose("MIDI output, to the Xpander", outputs, ask)
    channel = ask("MIDI channel of the Xpander, 1 to 16 (Enter for 1): ").strip() or "1"
    beside = pathlib.Path(sys.executable if getattr(sys, "frozen", False) else __file__).resolve().parent
    folder = beside / time.strftime("xpander-check-%Y%m%d-%H%M%S")
    return ["--input", source, "--output", target, "--channel", channel, "--folder", str(folder)]


def main(session_class=Session, description=__doc__, title="Check of the multi mode messages accepted by the Xpander"):
    """RQ-TST-011, RQ-TST-012: command line, real ports."""
    parser = argparse.ArgumentParser(description=description, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--input", required=True)
    parser.add_argument("--output", required=True)
    parser.add_argument("--folder", required=True, type=pathlib.Path)
    parser.add_argument("--channel", type=int, default=1, choices=range(1, 17), metavar="1-16")
    import mido
    arguments = sys.argv[1:] or ask_arguments(mido.get_input_names(), mido.get_output_names(), input)
    options = parser.parse_args(arguments)

    for name, known in ((options.input, mido.get_input_names()), (options.output, mido.get_output_names())):
        if name not in known:
            parser.error(f"unknown port \"{name}\". Ports: {', '.join(known)}")
    options.folder.mkdir(parents=True, exist_ok=True)
    if any(options.folder.iterdir()):
        parser.error(f"{options.folder} is not empty")
    with mido.open_input(options.input) as source, mido.open_output(options.output) as target, \
            open(options.folder / "messages.txt", "w", encoding="utf-8", newline="\n") as stream:

        def log(sign, seconds, message):
            """RQ-TST-011: one line per message, both ways."""
            stream.write(f"{seconds:.3f} {sign} {message.hex(' ').upper()}\n")
            stream.flush()

        link = Link(lambda message: target.send(mido.Message.from_bytes(message)),
                    lambda: [bytes(message.bytes()) for message in source.iter_pending()], log=log)
        print("Saving the whole memory, then checking, then saving again. Do not touch the Xpander.", flush=True)
        try:
            results = check(link, (options.folder / "memory-before.syx").write_bytes, input, options.channel, session_class)
        except CheckStopped as error:
            print(f"STOPPED: {error}")
            return 1
    report = "\n".join([f"# {title}", "", f"Computer: {platform.platform()}", "", *results, ""])
    (options.folder / "report.md").write_text(report, encoding="utf-8")
    print(report)
    return 0


if __name__ == "__main__":
    sys.exit(main())
