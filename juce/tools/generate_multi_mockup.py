#!/usr/bin/env python3
"""Mockup of the MULTI tab, for 6 voices and 3 zones and for 12 voices and 6 zones.

Colours, font sizes and strokes come from design-tokens.yaml; only the geometry and the
sample values live here, as in generate_background_mockup.py.
[RQ-MLT-001, RQ-MLT-004..008, RQ-MLT-016, RQ-MLT-019, RQ-DSN-063]

Prerequisite: PyYAML (`pip install pyyaml`).

Usage:
    python generate_multi_mockup.py     # writes multi-mockup-xpander.svg and multi-mockup-matrix12.svg
"""
import math
import pathlib
from dataclasses import dataclass

from generate_design_tokens import resolve

HERE = pathlib.Path(__file__).resolve().parent
_T = resolve()


def _colour(name, tier="semantic"):
    """'#RRGGBB' of a colour token. [RQ-MLT-019]"""
    return "#" + _T[tier][name]["value"]


def _number(name, tier="semantic"):
    """Value of a size token. [RQ-MLT-019]"""
    return _T[tier][name]["value"]


FRAME, TITLE, CAPTION = _colour("diagramFrame"), _colour("diagramTitle"), _colour("diagramCaption")
TEXT, RECESSED, BORDER = _colour("textPrimary"), _colour("surfaceRecessed"), _colour("borderDefault")
BASE, BLACK = _colour("surfaceBase"), _colour("black", "global")
ACCENT = _colour("dialogIconAccent", "component")
PHOSPHOR, STORE = _colour("vfdPhosphor", "component"), _colour("indicatorSynthOut")
NEUTRAL, VIBRATO = _colour("blockLag"), _colour("blockLfo")
VOICES, ZONES = _colour("blockVcf"), _colour("blockMatrix")
# One hue for each zone; the voices take the same ones, two by two. [RQ-MLT-004, RQ-MLT-006]
ZONE_HUES = [_colour(n) for n in ("blockVco", "blockTrack", "blockRamp", "blockEnv", "blockVcf", "blockMatrix")]
FILL = _number("blockFillAlpha", "component")
FADE = _number("sectionBarFadeEnd", "component")
TRACK_ALPHA = _number("knobTrackAlpha", "component")
DISABLED = _number("disabledAlpha", "component")
LINE, RING, THIN = _number("strokeDiagram"), _number("strokeKnobRing"), _number("strokeBorder")
RADIUS = _number("radiusControl")
FS_TITLE, FS_BLOCK, FS_CAPTION = _number("textTitle"), _number("textLabel"), _number("textCaption")
FS_SMALL, FS_DENSE, FS_COMBO = _number("textSmall"), _number("textDense"), _number("comboTextSize")
LABEL_GAP, LEAD_STUB = _number("sectionLabelGap", "component"), _number("sectionLeadStub", "component")
KEY, KEY_GAP = _number("shortcutButtonSize", "component"), _number("shortcutButtonGap", "component")

WIDTH, CANVAS_HEIGHT, TAB_HEIGHT = 1260, 786, _number("modeTabsHeight", "component")
TAB_W, TAB_GAP, TAB_H = (_number(n, "component") for n in ("modeTabWidth", "modeTabGap", "modeTabHeight"))
TAB_MARK, MARGIN = _number("modeTabMarkHeight", "component"), _number("panelMargin", "component")
HEIGHT = CANVAS_HEIGHT + TAB_HEIGHT
RAIL = 28
LEFT, RIGHT = MARGIN, WIDTH - MARGIN
COMBO_H, BLOCK_H, KNOB = (_number(n, "component") for n in ("multiComboHeight", "multiBlockHeight", "multiKnobSize"))
GAP, GAP_NARROW = _number("multiColumnGap", "component"), _number("multiColumnGapNarrow", "component")
BAR_GAP, GRIP = _number("zoneBarGap", "component"), _number("zoneGripWidth", "component")
BLACK_W, BLACK_H = _number("zoneBlackKeyWidth", "component"), _number("zoneBlackKeyHeight", "component")
CAP_HEIGHT = 0.716
NARROW = "Roboto Condensed, Arial Narrow, Arial"  # combo font of the program, if installed
NOTES = 128
VOICES_PER_HUE = 2
TRANSPOSE_LOW, TRANSPOSE_HIGH = -36, 24
WHITE_STEPS = (0, 2, 4, 5, 7, 9, 11)
NOTE_NAMES = ("C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B")
LOWEST_OCTAVE = -2


@dataclass
class Voice:
    """Sample settings of one voice. [RQ-MLT-004]"""
    patch: str
    source: str
    transpose: int
    pan: int
    volume: int


@dataclass
class Zone:
    """Sample settings of one zone. [RQ-MLT-006]"""
    channel: str
    mode: str
    low: int
    high: int


PANS = ("LEFT", "LF2", "LF1", "MID", "RT1", "RT2", "RIGHT", "DIR")
XPANDER = ([Voice("22 SLAPBASS", "ZONE 1", -12, 3, 55), Voice("22 SLAPBASS", "ZONE 1", 0, 3, 40),
            Voice("07 OBSTRING", "ZONE 2", 0, 1, 48), Voice("07 OBSTRING", "ZONE 2", 0, 5, 48),
            Voice("41 BRASSY", "ZONE 3", 12, 3, 60), Voice("63 SOLOSYNC", "MIDI 10", 0, 7, 33)],
           [Zone("1", "UNI-LOW", 0, 47), Zone("1", "ROTATE", 48, 127), Zone("OMNI", "REASSIGN", 72, 108)])
MATRIX_12 = ([Voice("22 SLAPBASS", "ZONE 1", -12, 3, 55), Voice("22 SLAPBASS", "ZONE 1", 0, 3, 40),
              Voice("07 OBSTRING", "ZONE 2", 0, 1, 48), Voice("07 OBSTRING", "ZONE 2", 0, 5, 48),
              Voice("41 BRASSY", "ZONE 3", 12, 3, 60), Voice("41 BRASSY", "ZONE 3", 12, 2, 60),
              Voice("18 GLASSPAD", "ZONE 4", 0, 0, 44), Voice("18 GLASSPAD", "ZONE 4", 0, 6, 44),
              Voice("90 CLAVINET", "ZONE 5", 0, 4, 52), Voice("35 TUBULAR", "ZONE 6", 24, 2, 38),
              Voice("35 TUBULAR", "ZONE 6", 24, 4, 38), Voice("63 SOLOSYNC", "MIDI 10", 0, 7, 33)],
             [Zone("1", "UNI-LOW", 0, 47), Zone("1", "ROTATE", 48, 127), Zone("OMNI", "REASSIGN", 72, 108),
              Zone("2", "RESET", 36, 84), Zone("3", "UNI-HIGH", 60, 96), Zone("16", "UNI-LAST", 84, 127)])


def note_name(note):
    """Name of a MIDI note, middle C (60) being C3 as in the piano window. [RQ-MLT-006]"""
    return f"{NOTE_NAMES[note % 12]}{note // 12 + LOWEST_OCTAVE}"


class Sheet:
    """SVG under construction, with the rectangle of each control for the overlap test. [RQ-MLT-016]"""

    def __init__(self):
        self.parts = []
        self.controls = []

    def add(self, markup):
        """Appends SVG. [RQ-MLT-016]"""
        self.parts.append(markup)

    def control(self, name, x, y, w, h):
        """Records the place of a control. [RQ-MLT-016]"""
        self.controls.append((name, x, y, w, h))

    def rect(self, x, y, w, h, fill="none", stroke="none", alpha=1, width=LINE, radius=RADIUS):
        """Rectangle. [RQ-MLT-016]"""
        self.add(f'<rect x="{x:.1f}" y="{y:.1f}" width="{w:.1f}" height="{h:.1f}" rx="{radius}" fill="{fill}" '
                 f'fill-opacity="{alpha}" stroke="{stroke}" stroke-width="{width}"/>')

    def line(self, x1, y1, x2, y2, colour=FRAME, width=LINE):
        """Line with round ends. [RQ-MLT-016]"""
        self.add(f'<line x1="{x1:.1f}" y1="{y1:.1f}" x2="{x2:.1f}" y2="{y2:.1f}" stroke="{colour}" '
                 f'stroke-width="{width}" stroke-linecap="round"/>')

    def text(self, x, y, content, size=FS_CAPTION, fill=CAPTION, anchor="middle", bold=False, family="Verdana, Arial"):
        """Text on its baseline. [RQ-MLT-016]"""
        self.add(f'<text x="{x:.1f}" y="{y:.1f}" font-family="{family}, sans-serif" font-size="{size}" fill="{fill}" '
                 f'text-anchor="{anchor}" font-weight="{"bold" if bold else "normal"}">{content}</text>')

    def block(self, x, y, w, label, hue):
        """Tinted block with its title, as the blocks of the SINGLE tab. [RQ-GUI-044]"""
        self.rect(x, y, w, BLOCK_H, hue, hue, FILL)
        self.text(x + w / 2, y + BLOCK_H / 2 + FS_BLOCK * CAP_HEIGHT / 2, label, FS_BLOCK, TITLE, bold=True)

    def combo(self, x, y, w, value, hue=None, arrow=True):
        """Combo box, or value field without arrow. [RQ-MLT-004, RQ-MLT-006]"""
        self.control(value, x, y, w, COMBO_H)
        self.rect(x, y, w, COMBO_H, RECESSED, hue or BORDER, width=THIN)
        if hue:
            self.rect(x, y, w, COMBO_H, hue, alpha=FILL)
        baseline = y + COMBO_H / 2 + FS_COMBO * CAP_HEIGHT / 2
        if arrow:
            self.text(x + 5, baseline, value, FS_COMBO, TEXT, "start", family=NARROW)
            cx, cy = x + w - 11, y + COMBO_H / 2
            self.add(f'<path d="M{cx - 4:.1f} {cy - 2:.1f} l4 4 l4 -4" fill="none" stroke="{TEXT}" stroke-width="{LINE}"/>')
        else:
            self.text(x + w / 2, baseline, value, FS_COMBO, TEXT, family=NARROW)

    def knob(self, cx, y, ratio, caption, value=None):
        """Ring knob with its caption and, in the mixer, its value. [RQ-MLT-004, RQ-MLT-008]"""
        self.control(caption, cx - KNOB / 2, y, KNOB, KNOB)
        radius, cy = KNOB / 2 - 3, y + KNOB / 2

        def arc(to, colour, alpha):
            start, end = math.radians(135), math.radians(135 + 270 * to)
            self.add(f'<path d="M{cx + radius * math.cos(start):.2f} {cy + radius * math.sin(start):.2f} A{radius} {radius} 0 '
                     f'{int(to > 2 / 3)} 1 {cx + radius * math.cos(end):.2f} {cy + radius * math.sin(end):.2f}" fill="none" '
                     f'stroke="{colour}" stroke-opacity="{alpha}" stroke-width="{RING}"/>')

        arc(1, TEXT, TRACK_ALPHA)
        arc(max(ratio, 0.01), ACCENT, 1)
        if value is not None:
            self.text(cx, y + KNOB + 9, value, FS_SMALL, TEXT)
            self.text(cx, y + KNOB + 21, caption, FS_DENSE)
        else:
            self.text(cx, y + KNOB + 13, caption)

    def fader(self, cx, y, h, value):
        """Vertical volume fader, 0 to 63, with its value. [RQ-MLT-004]"""
        self.control("VOLUME", cx - 12, y, 24, h)
        handle = y + h - h * value / 63
        for mark in range(5):
            level = y + h * mark / 4
            self.line(cx - 11, level, cx - 7, level, BORDER, THIN)
            self.line(cx + 7, level, cx + 11, level, BORDER, THIN)
        self.add(f'<line x1="{cx:.1f}" y1="{y:.1f}" x2="{cx:.1f}" y2="{y + h:.1f}" stroke="{TEXT}" stroke-opacity="{TRACK_ALPHA}" stroke-width="{RING}"/>')
        self.line(cx, handle, cx, y + h, ACCENT, RING)
        self.rect(cx - 11, handle - 5, 22, 10, RECESSED, ACCENT)
        self.text(cx, y + h + 14, value, FS_SMALL, TEXT)
        self.text(cx, y + h + 26, "VOLUME", FS_DENSE)

    def section(self, x, baseline, label, width, hue):
        """Section bar under its section, label inside the bar. [RQ-GUI-062]"""
        height = FS_TITLE * CAP_HEIGHT
        top = baseline - height
        label_w = len(label) * FS_TITLE * 0.79
        start = x + LEAD_STUB + 2 * LABEL_GAP + label_w
        self.rect(x, top, LEAD_STUB, height, hue, radius=0)
        self.text(x + LEAD_STUB + LABEL_GAP, baseline, label, FS_TITLE, hue, "start", True)
        name = f"bar{len(self.parts)}"
        self.add(f'<linearGradient id="{name}"><stop offset="0" stop-color="{hue}"/><stop offset="1" stop-color="{hue}" stop-opacity="{FADE}"/></linearGradient>')
        self.rect(start, top, x + width - start, height, f"url(#{name})", radius=0)


def hue_of(source):
    """Hue of the source box of a voice: its zone, neutral for CV and MIDI. [RQ-MLT-004]"""
    return ZONE_HUES[int(source.split()[1]) - 1] if source.startswith("ZONE") else NEUTRAL


def voice_hue(index):
    """Hue of a voice column: one for two voices, in the order of the zones. [RQ-MLT-004]"""
    return ZONE_HUES[index // VOICES_PER_HUE]


def draw_panel(sheet):
    """Metal plate and wood rails, as in the SINGLE tab. [RQ-MLT-019]"""
    plate = [_colour(n) for n in ("panelPlateTop", "panelPlateHi", "panelPlateMid", "panelPlateBot")]
    wood = [_colour(f"panelWood{n}") for n in range(5)]
    stops = "".join(f'<stop offset="{o}" stop-color="{c}"/>' for o, c in zip((0, .25, .6, 1), plate))
    grain = "".join(f'<stop offset="{o}" stop-color="{c}"/>' for o, c in zip((0, .25, .55, .85, 1), wood))
    sheet.add(f'<defs><linearGradient id="metal" x1="0" y1="0" x2="0" y2="1">{stops}</linearGradient>'
              f'<linearGradient id="wood">{grain}</linearGradient></defs>')
    sheet.rect(0, 0, WIDTH, CANVAS_HEIGHT, "url(#metal)", radius=0)
    for x in (0, WIDTH - RAIL):
        sheet.rect(x, 0, RAIL, CANVAS_HEIGHT, "url(#wood)", radius=0)


def draw_display(sheet):
    """Display and shortcut buttons, at their place of the SINGLE tab. [RQ-GUI-020, RQ-GUI-021]"""
    x, y, w, h = 946, 18, 275, 92
    sheet.control("DISPLAY", x, y, w, h)
    sheet.rect(x, y, w, h, _colour("panelPlateBot"), BORDER, width=THIN)
    sheet.rect(x + 4, y + 6, w - 8, h - 12, BLACK)
    for row, content in enumerate(("* M01 SPLIT 3  *", "VOICE3 VOLUME:48")):
        sheet.add(f'<text x="{x + 12}" y="{y + 22 + row * 16}" font-family="Consolas, monospace" font-style="italic" font-size="{FS_TITLE}" '
                  f'fill="{PHOSPHOR}" letter-spacing="3.5" xml:space="preserve">{content}</text>')
    icons = ("M17 8 L9 13.5 L17 19 Z", "M10 8 L18 13.5 L10 19 Z", "M7 13.5 H18 M14 9 L18.5 13.5 L14 18 M21 8 V19",
             "M7 7 H20 V20 H7 Z M11 11 h.1 M16 11 h.1 M11 16 h.1 M16 16 h.1", "M6 19 V8 H12 L14 10 H20 V12 M6 19 L9 12 H22 L19 19 Z",
             "M7 7 H18 L20 9 V20 H7 Z M10 7 V12 H16 V7 M10 20 V15 H17 V20", "M7 7 H18 L20 9 V20 H7 Z M10 7 V12 H16 V7 M10 20 V15 H17 V20",
             "M13.5 6 a7.5 7.5 0 1 0 .1 0 M9.5 14 h.1 M11 10.5 h.1 M13.5 9.5 h.1 M16 10.5 h.1 M17.5 14 h.1")
    unused = (3, 4, 5)  # random, open and save: out of the first version
    for i, icon in enumerate(icons):
        bx = 959 + i * (KEY + KEY_GAP)
        sheet.control(f"BUTTON {i + 1}", bx, 133, KEY, KEY)
        sheet.add(f'<g opacity="{DISABLED if i in unused else 1}">')
        sheet.rect(bx, 133, KEY, KEY, RECESSED, FRAME, width=THIN)
        sheet.add(f'<path transform="translate({bx},133)" d="{icon}" fill="none" stroke="{STORE if i == 6 else FRAME}" '
                  f'stroke-width="{LINE}" stroke-linecap="round" stroke-linejoin="round"/></g>')


def draw_vibrato(sheet):
    """Vibrato shared by all the voices. [RQ-MLT-008]"""
    top, knobs = 16, 62
    sheet.line(470, top + BLOCK_H / 2, 520, top + BLOCK_H / 2)
    sheet.line(840, top + BLOCK_H / 2, 862, top + BLOCK_H / 2)
    for cx in (82, 244, 565, 771):
        sheet.line(cx, top + BLOCK_H, cx, knobs + 1)
    for cx in (164, 339, 437, 667):  # down to the lists [RQ-GUI-071]
        sheet.line(cx, top + BLOCK_H, cx, knobs + 4)
    sheet.block(LEFT, top, 422, "VIBRATO LFO", VIBRATO)
    sheet.block(520, top, 320, "AMPLITUDE", VIBRATO)
    sheet.text(868, top + 11, "TO ALL", FS_SMALL, TITLE, "start", True)
    sheet.text(868, top + 24, "VOICES", FS_SMALL, TITLE, "start", True)
    sheet.knob(82, knobs, 41 / 63, "SPEED")
    sheet.combo(126, knobs + 4, 76, "LEV2")
    sheet.text(164, knobs + KNOB + 13, "SPEED BY")
    sheet.knob(244, knobs, 20 / 63, "AMOUNT")
    sheet.combo(286, knobs + 4, 106, "TRIANGLE")
    sheet.text(339, knobs + KNOB + 13, "WAVE")
    sheet.knob(565, knobs, 42 / 63, "AMPLITUDE")
    sheet.combo(627, knobs + 4, 80, "PED2")
    sheet.text(667, knobs + KNOB + 13, "AMPL. BY")
    sheet.knob(771, knobs, 30 / 63, "AMOUNT")
    sheet.combo(409, knobs + 4, 56, "ON")
    sheet.text(437, knobs + KNOB + 13, "LAG")
    sheet.section(LEFT, 160, "VIBRATO", 878, VIBRATO)


def draw_mixer(sheet, voices):
    """One column for each voice, as wide as their number allows. [RQ-MLT-004, RQ-MLT-016]"""
    top, gap = 186, GAP if len(voices) <= 6 else GAP_NARROW
    width = (RIGHT - LEFT - gap * (len(voices) - 1)) / len(voices)
    wide = width > 150
    for i, voice in enumerate(voices):
        x, hue = LEFT + i * (width + gap), voice_hue(i)
        sheet.rect(x, top, width, 262, "none", hue, width=THIN)
        sheet.block(x, top, width, f"VOICE {i + 1}", hue)
        inset = 8 if wide else 4
        if wide:
            sheet.combo(x + inset, top + 34, width - 2 * inset, voice.patch)
            sheet.combo(x + inset, top + 61, width - 2 * inset, voice.source, hue_of(voice.source))
        else:  # number and name do not fit on one line: 67 px measured, 57 free
            number, name = voice.patch.split(maxsplit=1)
            sheet.add(f"<g><title>{voice.patch}</title>")  # tooltip [RQ-MLT-005]
            sheet.text(x + width / 2, top + 41, name, FS_COMBO, TEXT, family=NARROW)
            sheet.add("</g>")
            sheet.combo(x + inset, top + 47, width - 2 * inset, number)
            sheet.combo(x + inset, top + 73, width - 2 * inset, voice.source, hue_of(voice.source))
        transpose = ((voice.transpose - TRANSPOSE_LOW) / (TRANSPOSE_HIGH - TRANSPOSE_LOW), "TRANSPOSE" if wide else "TRANSP.", f"{voice.transpose:+d}" if voice.transpose else "0")
        pan = (voice.pan / (len(PANS) - 1), "PAN", PANS[voice.pan])
        if wide:
            sheet.knob(x + width * 0.3, top + 96, *transpose)
            sheet.knob(x + width * 0.3, top + 176, *pan)
            sheet.fader(x + width * 0.74, top + 98, 128, voice.volume)
        else:
            sheet.knob(x + width * 0.27, top + 98, *transpose)
            sheet.knob(x + width * 0.73, top + 98, *pan)
            sheet.fader(x + width / 2, top + 160, 70, voice.volume)
    sheet.section(LEFT, 470, "VOICES", RIGHT - LEFT, VOICES)


def key_edges(note, white_width):
    """Left and right edge of a key, from the left of the keyboard. [RQ-MLT-007]"""
    octave, step = divmod(note, 12)
    if step in WHITE_STEPS:
        left = (octave * 7 + WHITE_STEPS.index(step)) * white_width
        return left, left + white_width
    centre = (octave * 7 + sum(1 for s in WHITE_STEPS if s < step)) * white_width
    return centre - white_width * BLACK_W / 2, centre + white_width * BLACK_W / 2


def draw_zones(sheet, zones):
    """Settings of the zones, then their ranges above a keyboard. [RQ-MLT-006, RQ-MLT-007, RQ-MLT-016]"""
    top, gap = 488, GAP if len(zones) <= 3 else GAP_NARROW
    width = (RIGHT - LEFT - gap * (len(zones) - 1)) / len(zones)
    wide = width > 300
    for i, zone in enumerate(zones):
        x, hue = LEFT + i * (width + gap), ZONE_HUES[i]
        low, high = (f"{n}  {note_name(n)}" for n in (zone.low, zone.high))
        fields = [("INPUT", zone.channel, 74, True), ("MODE", zone.mode, 104, True), ("LOW", low, 74, False), ("HIGH", high, 74, False)]
        if wide:
            places = [(8, 32), (92, 32), (206, 32), (290, 32)]
        else:
            places, fields = [(4, 32), (width - 102, 32), (4, 70), (width - 84, 70)], [
                (c, v, {"INPUT": 74, "MODE": 98}.get(c, 80), a) for c, v, _, a in fields]
        sheet.rect(x, top, width, 72 if wide else 108, "none", hue, width=THIN)
        sheet.block(x, top, width, f"ZONE {i + 1}", hue)
        for (dx, dy), (caption, value, w, arrow) in zip(places, fields):
            sheet.combo(x + dx, top + dy, w, value, arrow=arrow)
            sheet.text(x + dx + w / 2, top + dy + COMBO_H + 11, caption, FS_DENSE)
    bar_top = top + (82 if wide else 116)
    bar_step = _number("zoneBarHeight" if wide else "zoneBarHeightNarrow", "component") + BAR_GAP
    keys_top = bar_top + bar_step * len(zones) + BAR_GAP
    keys_h = 752 - keys_top
    white_width = (RIGHT - LEFT) / sum(1 for n in range(NOTES) if n % 12 in WHITE_STEPS)
    for i, zone in enumerate(zones):
        y, h = bar_top + i * bar_step, bar_step - BAR_GAP
        left, right = LEFT + key_edges(zone.low, white_width)[0], LEFT + key_edges(zone.high, white_width)[1]
        sheet.control(f"RANGE {i + 1}", left, y, right - left, h)
        sheet.rect(LEFT, y, RIGHT - LEFT, h, BASE, alpha=FILL)
        sheet.rect(left, y, right - left, h, ZONE_HUES[i], ZONE_HUES[i], FILL * 2, THIN)
        for edge in (left, right - GRIP):
            sheet.rect(edge, y, GRIP, h, TITLE, radius=1)
        size = FS_SMALL if wide else FS_DENSE
        sheet.text((left + right) / 2, y + h / 2 + size * CAP_HEIGHT / 2, f"ZONE {i + 1}" if wide else i + 1, size, TEXT, bold=True)
    sheet.control("KEYBOARD", LEFT, keys_top, RIGHT - LEFT, keys_h)
    for note in sorted(range(NOTES), key=lambda n: n % 12 not in WHITE_STEPS):
        left, right = key_edges(note, white_width)
        is_white = note % 12 in WHITE_STEPS
        sheet.rect(LEFT + left, keys_top, right - left, keys_h if is_white else keys_h * BLACK_H, FRAME if is_white else BASE, BASE, width=THIN, radius=1)
        if note % 12 == 0:
            sheet.text(LEFT + (left + right) / 2, keys_top + keys_h - 4, note_name(note), FS_DENSE, BASE)
    sheet.section(LEFT, 774, "ZONES", RIGHT - LEFT, ZONES)


def draw_tabs(sheet):
    """Tabs of the two modes, under the panel. [RQ-MLT-001]"""
    sheet.rect(0, CANVAS_HEIGHT, WIDTH, TAB_HEIGHT, BASE, radius=0)
    for i, label in enumerate(("SINGLE", "MULTI")):
        x, selected = LEFT + i * (TAB_W + TAB_GAP), label == "MULTI"
        sheet.control(label, x, CANVAS_HEIGHT, TAB_W, TAB_H)
        sheet.rect(x, CANVAS_HEIGHT - RADIUS, TAB_W, TAB_H + RADIUS, _colour("panelPlateBot") if selected else RECESSED, "none" if selected else BORDER, width=THIN)
        if selected:
            sheet.rect(x, CANVAS_HEIGHT + TAB_H - TAB_MARK, TAB_W, TAB_MARK, ACCENT, radius=0)
        sheet.text(x + TAB_W / 2, CANVAS_HEIGHT + 15, label, FS_BLOCK, TITLE if selected else CAPTION, bold=selected)


def draw(voices, zones):
    """Whole tab for these voices and zones. [RQ-MLT-016]"""
    sheet = Sheet()
    draw_panel(sheet)
    draw_display(sheet)
    draw_vibrato(sheet)
    draw_mixer(sheet, voices)
    draw_zones(sheet, zones)
    draw_tabs(sheet)
    return sheet


def to_svg(sheet):
    """Complete SVG document. [RQ-MLT-016]"""
    return (f'<svg xmlns="http://www.w3.org/2000/svg" width="{WIDTH}" height="{HEIGHT}" viewBox="0 0 {WIDTH} {HEIGHT}">\n'
            + "\n".join(sheet.parts) + "\n</svg>\n")


if __name__ == "__main__":
    for file_name, sample in (("multi-mockup-xpander.svg", XPANDER), ("multi-mockup-matrix12.svg", MATRIX_12)):
        (HERE / file_name).write_text(to_svg(draw(*sample)), encoding="utf-8", newline="\n")
        print(f"written: {file_name}")
