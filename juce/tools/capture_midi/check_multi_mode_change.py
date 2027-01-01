#!/usr/bin/env python3
"""Find what is lost after a change of mode, and measure the ranges (RQ-TST-012). Needs `mido` and `python-rtmidi`.

Multi patch 99 only, saved first, then put back. Each gesture is repeated; when the value is not in the memory, the store is
asked again, then a comparison is left, to know which step was missing.

    python check_multi_mode_change.py --input "<port>" --output "<port>" [--channel 1-16]

Without any argument, the ports are asked.
"""
import argparse
import collections
import pathlib
import platform
import sys
import time

import check_multi as ck
import check_multi_editor as ce

REPEATS = 10
MODE_DELAYS = (0.1, 0.25)  # after SINGLE, MULTI and a program change; the other messages keep 100 ms
RIGHT, STORE_LOST, COMPARING, EDIT_LOST = "right", "store lost", "comparing", "edit lost"
GESTURES = {
    "program 99, edit, store": ("program",),
    "SINGLE, MULTI, edit, store": ("single", "multi"),
    "SINGLE, MULTI, program 99, edit, store": ("single", "multi", "program"),
    "edit, SINGLE, MULTI, store": ("edit first", "single", "multi"),
}
TRANSPOSE_PAGE, LIMITS_PAGE = 96, 101


class ModeSession(ce.EditorSession):
    """RQ-TST-012: the steps, on multi patch 99 only."""

    def step(self, name, delay):
        """RQ-TST-012: one message of a gesture, with the delay given to the changes of mode."""
        if name == "edit first":
            self.put(ce.PAGE_VOLUME, 0, 0, ce.MARK)
            return
        self.link.delay = delay
        try:
            if name == "program":
                self.select(ck.TEST_PROGRAM)
            else:
                self.press(ck.BUTTON_SINGLE if name == "single" else ck.BUTTON_MULTI)
        finally:
            self.link.delay = ce.SAFE_DELAY

    def is_stored(self):
        """RQ-TST-012: the mark is in the memory."""
        return self.read()[ce.VOLUME_1] == ce.MARK

    def find_loss(self):
        """RQ-TST-012: store, then look for the step that is missing."""
        self.store()
        if self.is_stored():
            return RIGHT
        self.store()
        if self.is_stored():
            return STORE_LOST
        self.press(ck.BUTTON_MULTI)
        self.store()
        return COMPARING if self.is_stored() else EDIT_LOST

    def repeat(self, name, steps, delay):
        """RQ-TST-012: a gesture several times, always from the same patch."""
        counts = collections.Counter()
        for _ in range(REPEATS):
            self.load_base()
            for step in steps:
                self.step(step, delay)
            if "edit first" not in steps:
                self.put(ce.PAGE_VOLUME, 0, 0, ce.MARK)
            counts[self.find_loss()] += 1
        found = ", ".join(f"{loss} {count}" for loss, count in counts.most_common())
        return f"- {name}, {delay * 1000:.0f} ms after the mode: {found}"

    def check_transpose(self):
        """RQ-TST-012: lowest and highest transpose, by value and by movement (FACT-MSR-076)."""
        self.load_base()
        self.link.send(ck.sysex(ck.COMMAND_PAGE_SELECT, TRANSPOSE_PAGE, 0))
        for control, value in enumerate((-36, -37, 24, 25)):
            self.link.send(ck.make_edit(ck.FIRST_BUTTON + control, 0, value & 0xFF))
        for moved in (-10,) * 5:
            self.link.send(ck.make_edit(ck.FIRST_KNOB + 4, moved, 0))
        found = [value - 256 if value > 127 else value for value in self.stored_values()[:5]]
        return f"- Transpose by value -36, -37, +24, +25, and by movement down to the end: {found}"

    def check_limits_coupling(self):
        """RQ-TST-012: a limit that passes the other one, by value and by movement (FACT-MSR-077). Each zone is 30 to 60."""
        self.load_base()
        self.link.send(ck.sysex(ck.COMMAND_PAGE_SELECT, LIMITS_PAGE, 0), ck.make_edit(ck.FIRST_BUTTON, 0, 70),
                       ck.make_edit(ck.FIRST_BUTTON + 3, 0, 20), ck.make_edit(ck.FIRST_KNOB + 4, 40, 0))
        values = self.stored_values()
        return (f"- Zone 30 to 60, low set to 70: {values[35:37]}; high set to 20: {values[37:39]}; "
                f"low moved by +40: {values[39:41]}")

    def run(self, results, ask):
        """RQ-TST-012: the ranges, then each gesture at each delay."""
        for line in (self.check_transpose(), self.check_limits_coupling()):
            results.append(line)
            print(line, flush=True)
        for delay in MODE_DELAYS:
            for name, steps in GESTURES.items():
                results.append(self.repeat(name, steps, delay))
                print(results[-1], flush=True)


def check(link, channel):
    """RQ-TST-012: save patch 99 of each type, check, put back; return the lines of the report."""
    memory = {(kind, ck.TEST_PROGRAM): link.program(kind, ck.TEST_PROGRAM) for kind in (ck.MULTI, ck.SINGLE)}
    if None in memory.values():
        raise ck.CheckStopped("no answer to the request of patch 99: nothing was written")
    session, results = ModeSession(link, memory, channel), []
    try:
        session.run(results, None)
    except (ck.CheckStopped, OSError, KeyboardInterrupt) as error:
        results.append(f"- STOPPED: {type(error).__name__} {error}")
    finally:
        session.restore()
    back = all(link.program(*key) == dump for key, dump in memory.items())
    results.append(f"- Patch 99 of both types put back: {'yes' if back else 'NO'}")
    return results


def main():
    """RQ-TST-012: command line, real ports."""
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--input", required=True)
    parser.add_argument("--output", required=True)
    parser.add_argument("--channel", type=int, default=1, choices=range(1, 17), metavar="1-16")
    parser.add_argument("--folder", type=pathlib.Path)
    import mido
    options = parser.parse_args(sys.argv[1:] or ck.ask_arguments(mido.get_input_names(), mido.get_output_names(), input))
    folder = options.folder or pathlib.Path(time.strftime("xpander-mode-%Y%m%d-%H%M%S"))
    folder.mkdir(parents=True)
    with mido.open_input(options.input) as source, mido.open_output(options.output) as target, \
            open(folder / "messages.txt", "w", encoding="utf-8", newline="\n") as stream:
        link = ck.Link(lambda message: target.send(mido.Message.from_bytes(message)),
                       lambda: [bytes(message.bytes()) for message in source.iter_pending()],
                       log=lambda sign, seconds, message: stream.write(f"{seconds:.3f} {sign} {message.hex(' ').upper()}\n"))
        results = check(link, options.channel)
    report = "\n".join(["# Loss after a change of mode, on the Xpander", "", f"Computer: {platform.platform()}", "", *results, ""])
    (folder / "report.md").write_text(report, encoding="utf-8")
    print(results[-1], f"\nReport in {folder.resolve()}", sep="")
    return 0


if __name__ == "__main__":
    asked = len(sys.argv) == 1
    try:
        code = main()
    except (ck.CheckStopped, OSError) as error:
        code = f"STOPPED: {error}"
        print(code)
    if asked:
        input("\nPress Enter to close.")
    sys.exit(code)
