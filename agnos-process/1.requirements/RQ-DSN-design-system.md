# FTR-DSN-001: XplorerEditor (JUCE) Design System

**Instantiates**: `docs/design-system-template.md` (generic, framework-agnostic
template — read it first; this document follows its section numbering 0–10 +
Appendix and fills it in for this project).

Scope: cross-cutting presentation layer for the JUCE reimplementation
(`juce/app/src/`) — colour, typography, spacing, geometry, motion and
interaction-state tokens shared by every visual component. Presentation only:
defines *how things look and react*, never *what they do* (functional
behaviour stays owned by RQ-GUI/RQ-CTL).

**Status**: Draft — token *structure* and *proposed* values below; final
palette/scale sign-off and the component migration itself belong to a
follow-up ADR-JUC-* and implementation plan (RQ-DSN-090).

---

## 0. Agent Operating Rules

Adopted as-is from `docs/design-system-template.md` §0: the token-resolution
order (component → semantic → global → propose new → ask), the four hard
grep-checkable rules, and the "stop and ask" escalation for a genuinely new
global value. No project-specific change to this section — it is the
standing contract for **every** future JUCE UI change in this repository,
not just the initial migration.

### RQ-DSN-001: Visual values resolved through existing tokens

Any code change to `juce/app/src/*` that introduces or
modifies a colour, font size, corner radius, stroke width, spacing value or
animation duration shall resolve the value through an existing token
(component → semantic → global, in that order) before writing a literal,
per the template §0 procedure; a genuinely new value shall be proposed as a
token addition to this document in the same change, never inlined with a
follow-up-later intent.

### RQ-DSN-002: No raw visual literal outside the token module

IF a change would introduce a raw colour/size/duration
literal outside the token module (§7.1) for a tokenised category, THEN the
change shall be rejected/reworked before merge — this is a Definition-of-
Done gate for every Tier M/L task touching visual presentation code
(extends the existing "no duplicated literals" rule to non-literal-but-
untokenised single-use values too).

## 1. Purpose & Principles

- **Hardware-faithful reproduction.** The UI reproduces the Oberheim
  Xpander/Matrix-12 front-panel block-diagram layout and control feel
  (RQ-GUI-001, RQ-GUI-037) — visual choices are checked against the
  reference screenshot/bitmap first, invented only where the reference is
  silent (e.g. hover feedback, which hardware has no equivalent of).
- **Vector crispness at any scale.** The window is freely resizable
  (RQ-GUI-005); every visual token and rendering path must stay crisp under
  non-integer scale factors — this is *why* the background moved from a
  bitmap to vector primitives (ADR-JUC-013) and why raster icon assets are
  flagged as a scaling risk (§2.5).
- **Information density for an expert user.** 226 parameters, 49 knobs and a
  20-row modulation matrix fit on one screen (RQ-GUI-001); tokens favour
  compact, legible defaults over generous whitespace.
- **No added latency for real-time feedback.** Parameter changes reach the
  synth in real time (RQ-NFR-001); no animation/transition may sit between a
  user's input and its visible or transmitted effect (§2.6 codifies this as
  an explicit non-animation zone).

## 2. Foundations — Design Tokens

### 2.0 Global tier (raw values — curated, closed set)

| Token | Value | Source (as found, pre-tokenisation) |
|---|---|---|
| `colour.slate.900` | `#181C22` (24,28,34) | `XplorerLookAndFeel.cpp:48`, `SettingsDialog.cpp:599,674`, `ProgressWindow.cpp:32` |
| `colour.slate.800` | `#1E242C` (30,36,44) | `XplorerLookAndFeel.cpp:8,10`, `ModMatrixPanel.cpp:22`, `SettingsDialog.cpp:44` |
| `colour.slate.700` | `#282E36` (40,46,54) | `XplorerLookAndFeel.cpp:32` (knob track) |
| `colour.slate.600` | `#323A44` (50,58,68) | `SettingsDialog.cpp:44` (selected row) |
| `colour.slate.500` | `#3C424A` (60,66,74) | `SettingsDialog.cpp:56` (border) |
| `colour.slate.400` | `#36363E` (54,54,62) | `MainComponent.cpp:472` (LED off-fill) |
| `colour.slate.350` | `#2C2C34` (44,44,52) | `MainComponent.cpp:473` (LED border) |
| `colour.metal.top` | `#45464F` | `ADR-JUC-013` plate gradient, top |
| `colour.metal.mid` | `#37373F` | `ADR-JUC-013` plate gradient, mid |
| `colour.blue.underline` | `#243876` | `ADR-JUC-013` section-title bar |
| `colour.diagram.frame` | `#B7BDD0` | `ADR-JUC-013` block frames |
| `colour.indicator.green` | `#90FF90` (144,255,144) | `MainComponent.cpp:470` (automation LED) |
| `colour.indicator.blue` | `#5CABFF` (92,171,255) | `MainComponent.cpp:470` (synth-in LED) |
| `colour.indicator.red` | `#FF4020` (255,64,32) | `MainComponent.cpp:471` (synth-out LED) |
| `colour.white` | `#FFFFFF` | `juce::Colours::white`, all text today |

#### RQ-DSN-003: Raw colour values only in the global palette

The global palette shall be the only tier in which a raw
RGB/hex value appears; semantic and component tokens shall reference a
global entry, never a literal (template §0 rule 3).

### 2.1 Colour — semantic tier

| Semantic token | Aliases | Role |
|---|---|---|
| `colour.surface.base` | `slate.900` | App/dialog background, deepest layer |
| `colour.surface.recessed` | `slate.800` | Inputs, lists, popups, dropdown backgrounds |
| `colour.surface.selected` | `slate.600` | Selected list/table row |
| `colour.control.track` | `slate.700` | Unlit track of a valued/progress-style control |
| `colour.border.default` | `slate.500` | Dialog/list borders |
| `colour.indicator.off.fill` | `slate.400` | Inactive indicator fill |
| `colour.indicator.off.border` | `slate.350` | Inactive indicator border |
| `colour.indicator.automation` | `indicator.green` | MIDI automation-source activity |
| `colour.indicator.synthIn` | `indicator.blue` | Synth-input activity |
| `colour.indicator.synthOut` | `indicator.red` | Synth-output activity |
| `colour.text.primary` | `white` | Default text on any surface above |
| `colour.accent.default` | *(user-configurable, RQ-SET-003; default TBD by owner)* | Knob LED ring, checked toggle, modulation-matrix highlight |

#### RQ-DSN-004: Single runtime source for the accent colour

`colour.accent.default` shall remain the single runtime
source of truth already established by `XplorerLookAndFeel::ledColour()`
(ADR-JUC-011): the settings-provided user override and the token default
resolve through that one accessor; every consumer of the accent colour shall
read the accessor, never cache or hard-code a copy.
- *Amended 2026-08-03 (owner decision, session GUI).* The
  **modulation-matrix highlight is no longer a consumer of the accent
  colour**: RQ-GUI-052 rebuilds it on the functional-block identity family
  (§2.1b) instead, so the highlight now brightens the block hue the combo
  already carries. The single-accessor rule itself is unchanged and still
  binds every remaining consumer (knob LED ring, checked toggle, keyboard
  focus ring). The example is corrected here rather than left standing,
  because a stale example in a rule this widely cited is read as the rule.

#### RQ-DSN-005: Component colours as named transformations

Component-tier colour tokens (§2 three-tier model) may
apply a documented, named transformation of a semantic token — brighten by
the shared hover factor (§2.6), or a fixed alpha (e.g. the tick-box border
today uses `ledColour.withAlpha(0.6F)`, `XplorerLookAndFeel.cpp:50`) — but
shall not introduce a second independent colour value for what is
conceptually the same semantic role at a different opacity/brightness.

#### RQ-DSN-006: Theming through the semantic tier only

Theming: the current build ships one theme (dark). If a
light/alternate theme is ever added, each semantic token gains one value
per theme; component tokens are unaffected (they alias the semantic tier,
never a raw value), so no component code changes.

### 2.1b Colour — functional-block identity family

Each functional block of the signal path carries its own hue so the panel reads
as grouped areas instead of one uniform monochrome diagram.

**Palette v2 (owner-selected 2026-07-26, "option B")** — supersedes the initial
owner-supplied v1 values. Derived analytically rather than picked by eye: the
seven chromatic blocks sit at **uniform OKLCh lightness L = 0.67 and chroma
C = 0.100**, which is what makes them read as one coherent family (no block
"shouts" louder than another); their hues are spaced to maximise the minimum
**CIEDE2000 (ΔE₀₀)** separation. LAG stays deliberately achromatic (utility
block, same L). MODULATION MATRIX is a **deliberate exception** to the uniform
ramp — it is the modulation layer, not a signal-path stage, and the signature
function of the Matrix-12, so it takes the historical Oberheim blue family at a
raised chroma (L 0.62, C 0.175, hue 273°); VCO is nudged to hue 238° to keep the
two blues apart.

| Global token | v2 value | v1 (superseded) | Block |
|---|---|---|---|
| `colour.block.vco` | `#549ECB` | `#5C84B8` | VCO1 / VCO2 / FM group |
| `colour.block.lag` | `#8F969D` | `#7A828A` | LAG |
| `colour.block.track` | `#B19047` | `#B79B5B` | TRACK / tracking generator |
| `colour.block.vcf` | `#7AA364` | `#5F9273` | VCF / VCA |
| `colour.block.env` | `#C88160` | `#C27A52` | Envelope generator |
| `colour.block.lfo` | `#A087C9` | `#7C73B8` | LFO |
| `colour.block.ramp` | `#37A9A3` | `#5E9DA7` | RAMP |
| `colour.block.matrix` | `#6579EE` | `#A66565` | Modulation matrix |

Measured against the panel plate `#393941`: minimum pairwise ΔE₀₀ **15.2**
(v1: 12.2), median **33.9** (v1: 28.4); every block reaches at least **3.0:1**
contrast (v1 left four blocks below 3:1 — MATRIX 2.54, LFO 2.72, LAG 2.94,
VCO 2.97). *Known limits, accepted:* the palette does not reach WCAG AA **text**
contrast (4.5:1) for the section labels — doing so would require a markedly
brighter, more garish panel than the owner wants; and under deuteranopia /
protanopia some pairs fall below ΔE₀₀ 5, mitigated by the fixed physical
position of each block (same positional-redundancy argument as RQ-DSN-051).

#### RQ-DSN-092: Block-identity colour family

The design system SHALL declare a **block-identity colour
family**: one global raw entry per functional block (table above) and one
semantic role per block (`colour.block.<name>`), so every consumer resolves a
block's hue from a single token and never from a literal. The family is a
peer of the existing surface/indicator/diagram roles, not a replacement:
`colour.diagram.frame` remains the neutral default for anything that does
**not** belong to an identified block. **Dependencies:** RQ-DSN-002,
RQ-DSN-003, RQ-DSN-060, ADR-JUC-014.
- **Acceptance (Gherkin):** *Given* `design-tokens.yaml`, *When* the token
  generator runs, *Then* eight block globals and their eight semantic roles
  resolve, and `--check` reports the generated header in sync.

#### RQ-DSN-093: Block-identity scope guard: colour only

**Scope guard (colour only).** The block-identity family
SHALL affect **colour only**: no block geometry, no connector-line routing,
no control shape, size or position changes with it. It SHALL apply to (a)
block frame strokes, (b) block fills, (c) section-header label text, (d) the
section-header underline bar — replacing the single blue gradient bar shared
by every section today. It SHALL NOT apply to control widgets (knobs, check
boxes, radios, combo boxes: the accent/LED rule RQ-DSN-004 keeps owning
those), parameter captions, or panel material. Elements not covered by a
block keep their existing neutral token. **Dependencies:** RQ-DSN-092,
RQ-DSN-004, ADR-JUC-013, ADR-JUC-014.
- **Acceptance (Gherkin):** *Given* the block-colour change, *When* the mockup
  or panel is regenerated, *Then* every block frame, section label and section
  bar shows its block hue, **and** every knob, check box, radio, combo box,
  caption, signal line and plate/rail pixel is unchanged from before the
  change.

#### RQ-DSN-094: Block fill and frame relief

**Block fill and frame relief.** A labelled block SHALL be
**filled** with its identity hue at `component.blockFillAlpha` (0.18) over the
panel plate, and its frame SHALL carry a **relief gradient**: the pure block
hue on the top edge fading to `blockColour.darker(component.blockFrameRelief)`
(0.2) on the bottom edge, so the block reads as a slightly raised plate rather
than a flat outline. Both values are measured from the owner-supplied
modernisation mockup (fill `#443326` over plate `#242528` for block `#C27A52`;
frame top `#8D4E1C` vs bottom `#75421C`, ratio 0.84) and are expressed as
named transformations of the block token per RQ-DSN-005 — never as a second
raw colour. **Control sub-panels** (the ENV/RAMP trigger frames and the FM
DESTINATION frame — containers whose content is widgets, not a block label)
SHALL stay **neutral and unfilled** (`colour.diagram.frame`), as in the same
mockup, so they do not compete with the blocks they sit under.
**Dependencies:** RQ-DSN-092, RQ-DSN-093, RQ-DSN-005, ADR-JUC-014.
- **Acceptance (Gherkin):** *Given* a labelled block, *When* rendered, *Then*
  its interior shows its hue at 18% over the plate and its frame is brighter
  on the top edge than on the bottom edge. *Given* a control sub-panel,
  *When* rendered, *Then* it has no fill and a neutral frame.

#### RQ-DSN-095: User-themeable block-identity colours

**The block-identity colours SHALL be user-themeable.** The
values of §2.1b are the **defaults**, not fixed constants: the application
SHALL resolve every block colour through a **single runtime accessor** whose
value is the user's override when one is set and the design-system default
otherwise. No consumer (vector painter, page-family selector buttons, or any
future one) shall cache a copy or read the compile-time token directly —
the same single-source-of-truth rule already established for the knob LED
colour (RQ-DSN-004, ADR-JUC-011). Changing a block colour SHALL therefore take
effect everywhere at once, with no restart and no stale copy.
**Dependencies:** RQ-DSN-004, RQ-DSN-092, RQ-DSN-093, RQ-SET-007, RQ-GUI-046;
ADR-JUC-011, ADR-JUC-014, ADR-JUC-018, ADR-JUC-019.
- **Acceptance (Gherkin):** *Given* no user override, *When* the panel is
  painted, *Then* every block uses its §2.1b default. *Given* a user override
  for one block, *When* the panel is painted, *Then* that block's frame, fill,
  section label, section bar **and** its page-family selector buttons all use
  the override, and the other blocks are unaffected. *Given* an override is
  changed, *When* it is applied, *Then* no component still shows the previous
  colour (no cached copy).

#### RQ-DSN-096: Embedded combo-box typeface

**The combo-box typeface SHALL be embedded, not resolved from
the host system.** Combo-box label text is the one place where the design
system makes a *dimensional* promise — that every value of every list fits its
control at the fixed size of RQ-GUI-047 — and that promise can only hold if
the glyph metrics are known. JUCE otherwise falls back to the platform default
sans-serif (Liberation Sans here, Segoe UI on Windows, SF on macOS), whose
advance widths differ, so a layout verified on one platform can truncate on
another. The application SHALL therefore ship a typeface as a binary asset and
use it for combo-box text, making the widths deterministic on every platform.
- The embedded face is **Roboto Condensed Regular** (Apache 2.0, compatible
  with this project's AGPLv3 *(was GPLv3 — RQ-BLD-006, ADR-ABT-002)*), owner-selected: condensed metrics let every
  label fit the reference geometry unchanged, which no system face allowed.
  Its licence text SHALL ship alongside the font file.
- Scope is **combo boxes only** (owner decision). Every other piece of text —
  block titles, captions, check-box labels, dialogs — keeps the host font.
  Widening the scope would restyle the whole application for no dimensional
  benefit, since no other control makes a fit promise.
- The typeface SHALL be attached **explicitly** to each `juce::Font` that uses
  it. Registering it as the LookAndFeel's default sans-serif is forbidden: on
  the pinned JUCE version that path mis-maps glyph indices and renders text as
  unrelated characters (observed with two independent, valid font files).
**Dependencies:** RQ-GUI-047, RQ-GUI-048, RQ-DSN-010, RQ-DSN-011; ADR-JUC-014.
<!-- RQ-DSN-097 follows; it is the VFD counterpart of this rule — a component
     whose entire appearance is numeric must own a token group. -->

#### RQ-DSN-097: VFD token group

**The VFD appearance SHALL be defined by a design-system token
group, not by literals in the renderer.** Once the display is drawn vectorially
(RQ-GUI-033, ADR-JUC-023) its whole appearance is a set of numbers — segment
geometry, italic shear, stroke weight, glow radii and amplitudes, unlit level,
phosphor hue. Those numbers are exactly what the design system exists to own:
they are visual decisions, they were derived from a reference, and they will be
tuned. The token group SHALL live in `design-tokens.yaml` alongside every other
visual value and be consumed through the generated `DesignTokens.hpp`
(ADR-JUC-014, ADR-JUC-015); the renderer SHALL hold **no raw visual literal**.
- Geometry tokens SHALL be expressed in **cell-normalised units**, not pixels,
  so the same values drive any rendering scale (RQ-GUI-033 requires rendering
  at the physical pixel scale, which is not known at authoring time).
- Values derived by fitting against the inherited sprite sheet SHALL carry a
  `note` recording that provenance, per the design-system rule that a deviation
  from a reference is documented in the source of truth rather than inlined.
- The glow radii SHALL be authored as fractions of the cell, so that scaling the
  render scales the halo with it; a glow whose radius is fixed in device pixels
  would shrink visually as the window grows and is non-conformant.
**Dependencies:** RQ-GUI-033, RQ-DSN-010, RQ-DSN-011, RQ-DSN-061; ADR-JUC-014,
ADR-JUC-015, ADR-JUC-023.
- **Acceptance (Gherkin):** *Given* the VFD renderer source, *When* it is read,
  *Then* every colour, length, radius and ratio it uses resolves to a token and
  no numeric visual literal appears. *Given* a geometry token, *When* it is
  read, *Then* its value is a fraction of the glyph cell, not a pixel count.
  *Given* the render scale is doubled, *When* the panel is painted, *Then* the
  glow radius in device pixels doubles with it.

#### RQ-DSN-098: VFD bezel token group

**The VFD bezel SHALL have its own token group.** The bezel
introduced by RQ-GUI-050 is a second, independent set of visual decisions
around the same component: band gradient stops, the margin between bezel
and glass, and the alphas of its inner shadow, top-edge shadow
and bottom-edge highlight. They are visual values, so they belong in
`design-tokens.yaml` like every other (ADR-JUC-014, ADR-JUC-015).
- The **vertical and lateral margins SHALL be separate tokens**, not one
  shared value. The mockup showed the bezel crowding the modulation matrix on
  its right while having room above; a single margin cannot express that, and
  collapsing them would force the design to accept whichever side looks worse.
- The bezel's relief SHALL be the **inverse** of the raised-plate treatment
  (RQ-DSN-094: bright top, dark bottom). That is not decoration — it is what
  distinguishes a recess from a bump under light from above, and the two must
  not accidentally converge on the same values.
- These tokens are **chosen, not measured**: unlike the RQ-DSN-097 group there
  is no reference artwork to fit against, since the .NET display had no bezel.
  Their `note` SHALL say so, so a later reader does not go looking for a
  baseline that never existed.
**Dependencies:** RQ-GUI-050, RQ-DSN-010, RQ-DSN-011, RQ-DSN-094, RQ-DSN-097;
ADR-JUC-014, ADR-JUC-015, ADR-JUC-024.
- **Acceptance (Gherkin):** *Given* the bezel renderer, *When* it is read,
  *Then* every colour, margin and alpha resolves to a token. *Given*
  the token group, *When* the margins are read, *Then* the vertical and
  lateral ones are distinct entries. *Given* any bezel token, *When* its note
  is read, *Then* it records that the value is a design choice rather than a
  measurement.

#### RQ-DSN-099: Stroke role of the background diagram

**The background diagram SHALL have one stroke role, distinct
from the control-widget stroke role.** Until now a single token
(`semantic.strokeLine`, 2.0px) served two unrelated consumers: every stroke of
the vector diagram (block frames, signal lines, sub-panel frames) **and**
several control-widget strokes (combo-box arrow, focus rings, page-family
selector outline). They coincided in value, not in meaning — so retuning the
diagram's weight for RQ-GUI-051 would silently have retuned the widgets too.
The two SHALL be separate roles:
- `semantic.strokeDiagram` — every stroke of the background diagram, **one
  single width for all of them**. A block frame, a signal line and a neutral
  sub-panel frame SHALL NOT differ in weight: the diagram is one drawing, and
  an intermediate draft that gave block frames their own width made the lines
  connecting them read as the heavier element (owner review, 2026-08-03).
- `semantic.strokeLine` — the control-widget strokes only. Its value is
  unchanged, so no widget moves as a result of this split.
  - *Amended 2026-08-04 (session GFX).* The "focus rings" listed above among
    this role's consumers are gone: they had already moved to their own
    `strokeFocusRing` role (ADR-JUC-028, DEC-JUC-083), and RQ-GUI-054 has now
    removed the indicator and that role altogether. `strokeLine`'s value and
    its remaining consumers are untouched.
- The diagram stroke SHALL stay **thicker than `strokeBorder`** (the
  button/tick-box frame), so a functional block still reads as stronger than a
  widget drawn on top of it — the ordering, not just the values, is the design
  decision, and it is what a regression test can hold.
**Dependencies:** RQ-GUI-051, RQ-GUI-037, RQ-GUI-044, RQ-DSN-005, RQ-DSN-021,
RQ-DSN-094; ADR-JUC-013, ADR-JUC-014, ADR-JUC-015, ADR-JUC-027.
- **Acceptance (Gherkin):** *Given* `design-tokens.yaml`, *When* the generator
  runs, *Then* `strokeDiagram` and `strokeLine` both resolve and `--check`
  reports the generated header in sync. *Given* the background painter, *When*
  it is read, *Then* every stroke width it uses resolves to `strokeDiagram`
  and none to `strokeLine`. *Given* the two roles, *When* their values are
  compared with `strokeBorder`, *Then* `strokeBorder` < `strokeDiagram` <
  `strokeLine`.

#### RQ-DSN-100: Block identity on controls that reference a block

**The block-identity family SHALL extend to controls that
*reference* a block, not only to the panel areas that *are* one.** RQ-DSN-092
introduced the eight hues for the background diagram; RQ-GUI-045 already
applies them to the page-family selector buttons, and RQ-GUI-052 now applies
them to the modulation-matrix combo boxes. This requirement states the shared
rule so the third consumer does not invent a fourth convention:
- A control that references a functional block SHALL use **background = block
  hue at `component.blockFillAlpha`, frame = block hue at full saturation** —
  the same fill/frame relationship RQ-DSN-094 defines for the blocks
  themselves. No new alpha and no new colour value are introduced for this.
- A control whose referenced value has **no** functional block SHALL keep its
  default appearance unchanged. The neutral case is a real state, not an
  oversight to be papered over with a placeholder hue.
- A **selection or cross-reference highlight** on such a control SHALL be
  expressed by changing the **frame** (width and/or brightness), never by
  replacing the background — the background is already carrying the block
  identity, and overwriting it destroys information at the moment the user
  is most interested in it. Where a highlight needs to be unmistakable on an
  already-tinted control, it SHALL combine **`semantic.strokeDiagram`** (the
  block-frame width, RQ-DSN-099) with **`motion.hoverBrighten`** (RQ-DSN-023)
  rather than introduce a highlight-specific width or colour.
- Every consumer SHALL resolve the hue through the single runtime palette
  accessor of RQ-DSN-095 — no compile-time token read, no cached copy — so
  user re-theming reaches all of them at once.
**Dependencies:** RQ-GUI-045, RQ-GUI-052, RQ-DSN-023, RQ-DSN-092, RQ-DSN-094,
RQ-DSN-095, RQ-DSN-099; ADR-JUC-014, ADR-JUC-018, ADR-JUC-020, ADR-JUC-028.
- **Acceptance (Gherkin):** *Given* any block-referencing control, *When* it is
  rendered, *Then* its fill alpha is `blockFillAlpha` and its frame is the pure
  block hue, matching the block's own treatment. *Given* such a control whose
  value has no block, *When* it is rendered, *Then* it is
  indistinguishable from the same control before the block family existed.
  *Given* a highlighted block-referencing control, *When* it is compared with
  its resting state, *Then* only its frame differs. *Given* a user palette
  change, *When* any consumer repaints, *Then* it shows the new hue without a
  restart.
- **Acceptance (Gherkin):** *Given* a build on any supported platform, *When*
  a combo box renders, *Then* it uses the embedded face and its label widths
  match the values the layout was verified against. *Given* the repository,
  *When* the font asset is present, *Then* its licence text is present beside
  it. *Given* any non-combo text, *When* it renders, *Then* it uses the host
  font, unchanged.

#### RQ-DSN-102: Piano key-mapping label tokens

**The piano-window key-mapping labels SHALL have their own
token pair.** RQ-GUI-075 prints, on each computer-keyboard-mapped piano key,
the character that triggers it. That introduces two visual values the design
system does not currently name, and both SHALL be tokens (ADR-JUC-014,
ADR-JUC-015 — declared in `juce/tools/design-tokens.yaml`, never as a literal
in `PianoWindow`):
- `pianoKeyLabelOnWhite` / `pianoKeyLabelOnBlack` — the label's colour,
  per key colour. Originally a single `pianoKeyLabel` mid grey (owner
  request, 2026-08-17: "dans une couleur de type gris moyen"); **split
  2026-08-18** on owner report that the mid grey read as too low-contrast
  on a white key — exactly the escape hatch this requirement reserved
  below. `pianoKeyLabelOnWhite` is a darker grey for contrast against the
  light key. `pianoKeyLabelOnBlack` first kept the original mid grey, then
  was itself reported unreadable against the near-black key the same day
  and moved to **pure white** — the same value the white keys' own
  surface uses — for maximum contrast on its opposite.
- `pianoKeyLabelSize` — the label's text size.
- **Display text is upper-case; the matched character is not.** Owner
  request, 2026-08-18. The character `KeyPress` matches against stays
  exactly what `KeyboardLayoutQuery` resolved (RQ-GUI-074) — only the
  glyph drawn on the key is upper-cased, purely a rendering choice with no
  token of its own (it is a transform of `pianoKeyLabelSize`'s glyph, not a
  new value).
- **Two colours, not one.** *(Superseded by the split above.)* A single mid
  grey was specified first, precisely so a second token would only be
  added "if that proves false on screen, and then with a rationale note
  recording why the single value failed" — the split above is that note.
- **Fitting is a rule, not a value.** The label SHALL be clamped to the key it
  sits on, so a narrow black key cannot overflow its neighbour. The clamp is
  derived from the rendered key width at paint time — it is NOT a second size
  token, and `pianoKeyLabelSize` remains the design decision it clamps.

**Dependencies:** RQ-GUI-074, RQ-GUI-075; RQ-DSN-020, ADR-JUC-014, ADR-JUC-015.

#### RQ-DSN-101: Section-separator header token group

**The section-separator header SHALL have its own geometry
token group.** RQ-GUI-062 turns the section header from "label above a rule"
into "one rule interrupted by its label", which introduces three geometry
values the design system did not name. All three SHALL be tokens, consumed by
the painter **and** by the mockup generator (RQ-DSN-063, ADR-JUC-013), so the
prototype and the shipped panel cannot diverge on one:
- `sectionBarHeight` — the label's **baseline offset below the rule's top
  edge**. This value already existed as a bare constant in the painter and a
  literal in the generator; RQ-GUI-062 makes it load-bearing (it positions the
  text, not only the rule), which is what earns it a token. *It is no longer
  the rule's thickness* — see the next clause.
- `sectionLabelGap` — the blank plate on **each** side of the label,
  separating it from the lead-in stub before it and the run after it.
- `sectionLeadStub` — the length of the lead-in stub. One fixed length for
  every section, so all eight rules start at their section's x.
- **The rule's thickness is deliberately NOT a token.** It is the cap height of
  the section typeface, and it SHALL be *measured from that typeface at paint
  time* rather than stored: a stored number is a second source of truth that a
  font or size change silently invalidates, and the failure mode is a rule that
  no longer matches its label. This is the same reasoning that keeps combo-box
  label widths measured rather than tabulated (RQ-DSN-096). A published-metric
  ratio MAY stand in where no font engine is available — the SVG mockup — and
  that substitution SHALL be noted at the site.
**Dependencies:** RQ-GUI-062, RQ-GUI-037, RQ-GUI-044; RQ-DSN-021, RQ-DSN-060,
RQ-DSN-061, RQ-DSN-063, RQ-DSN-092, RQ-DSN-096; ADR-JUC-013, ADR-JUC-014,
ADR-JUC-015, ADR-JUC-034.
- **Acceptance (Gherkin):** *Given* `design-tokens.yaml`, *When* the generator
  runs, *Then* `sectionBarHeight`, `sectionLabelGap` and `sectionLeadStub` all
  resolve in both the `global` and `component` tiers and `--check` reports the
  generated header in sync. *Given* the painter and the mockup generator,
  *When* both are read, *Then* each of the three values is read from the token
  module and appears as a literal in neither. *Given* the painter, *When* it is
  searched for a stored rule thickness, *Then* there is none and the thickness
  comes from a font measurement. *Given* the section text size is changed in
  the tokens, *When* the panel repaints, *Then* the rule thickness follows it
  with no other edit.

### 2.2 Typography

Nine distinct, independently-chosen sizes exist today, all in
`BackgroundRenderer.cpp` (`FS_SECTION` 15, `FS_VCO` 16, `FS_MIX` 14,
`FS_BLOCK` 13.5, `FS_VCA` 13, `FS_PWM` 12.5, `FS_CAPTION` 12, `FS_WAVE` 11.5,
`FS_OUT` 11, `FS_SMALL` 9), plus two more decided independently in
`XplorerLookAndFeel.cpp` (combo box `BASE_SIZE` 16 / `MIN_SIZE` 9; toggle
caption `min(12, height-3)`). `FS_CAPTION` (12) and the toggle caption size
(12) coincide by accident, not by shared reference — exactly the drift
pattern RQ-DSN exists to close.

**Proposed semantic type scale** (consolidation candidates flagged, not
silently merged — owner confirms before migration):

| Semantic token | Size | Maps from |
|---|---|---|
| `text.display` | 16 | `FS_VCO`, combo `BASE_SIZE` |
| `text.title` | 15 | `FS_SECTION` |
| `text.subtitle` | 14 | `FS_MIX` |
| `text.label` | 13 | `FS_BLOCK` (13.5→13, −0.5) *and* `FS_VCA` (13) — **consolidation candidate** |
| `text.body` | 12.5 | `FS_PWM` |
| `text.caption` | 12 | `FS_CAPTION`, toggle caption |
| `text.small` | 11 | `FS_WAVE` (11.5→11, −0.5 — **consolidation candidate**), `FS_OUT` |
| `text.dense` (floor) | 9 | `FS_SMALL`, combo `MIN_SIZE` |

#### RQ-DSN-010: Typography scale exposed by semantic role

The typography module shall expose the scale above by
semantic role; the two consolidation candidates (`FS_BLOCK`/`FS_VCA` →
`text.label`; `FS_WAVE`/`FS_OUT` → distinct sizes kept separate, `text.
small`=11 and a new `text.smaller`=11.5 only if the owner rejects merging
them) shall be confirmed one way or the other by the owner before the
BackgroundRenderer migration task, not silently decided by this document.

#### RQ-DSN-011: Bounds of dynamic-fit text sizing

Dynamic-fit sizing (combo-box shrink-to-fit, RQ-GUI-032/047)
shall clamp between `text.display` (ceiling) and `text.dense` (floor)
instead of the locally-declared `BASE_SIZE`/`MIN_SIZE`. *(Amended for
RQ-GUI-047, issue #12 follow-up: the fitting algorithm now computes one
shared size from the full combo-box inventory, not a per-instance fit —
the clamp bounds themselves are unchanged.)*

### 2.3 Spacing & Layout Grid

#### RQ-DSN-020: Single canvas scaling model

The logical-canvas uniform-scale model already specified
by RQ-GUI-005 is the project's canvas/DPI scaling model; RQ-DSN does not
redefine it, only requires every new screen/dialog to use the same model
rather than an independent scaling scheme.

- **Base spacing unit and scale** *(resolved TASK-JUC-098, 2026-07)*: audited
  every hand-authored layout call in `SettingsDialog.cpp` and
  `ProgressWindow.cpp` (the only two files with ad hoc per-control
  positioning; `PageFamilyBlock`/`MainComponent` use control-table coordinates
  mechanically extracted from the .NET reference, out of scope). Every
  recurring gap/margin literal already divided evenly into a **4px base
  unit** — no pixel changed, purely a naming/tokenization pass
  (value-preserving, same as the colour/typography migration). Scale:
  `space2` (hairline), `space4`, `space6`, `space8`, `space12`, `space24`,
  named via `semantic.layout*` roles (`layoutHairline/FieldGap/SectionGap/
  ButtonGap/Margin`). Two content-driven sizes (`dialogRowHeight`=28,
  `dialogLabelWidth`=150) stay outside the spacing scale — they size to
  content/comfort, not a grid step. Owner-approved base unit and scale.
- **Canvas section rhythm** *(added RQ-CLR-001..002 / ADR-CLR-001, 2026-08-10)*:
  the audit above deliberately left the main-canvas layout out of scope, because
  `BackgroundRenderer`/control-table coordinates were mechanically derived from
  the .NET reference and were not ours to retune. That premise no longer holds —
  `GeneratedControlTable.inc` is now an autonomous hand-maintained source — so
  the section separator's vertical rhythm enters the token set as
  `sectionGapAbove` = 16 and `sectionGapBelowMin` = 20, both on the 4px base
  unit. Absolute element positions in the two layout files remain literals; only
  these two *relations* are tokens. This is the exception that narrows
  `DEC-JUC-014-C`.

### 2.4 Geometry

| Semantic token | Value | Source |
|---|---|---|
| `radius.control` | 2.0 | `XplorerLookAndFeel.cpp` tick box outer, `BackgroundRenderer.cpp CORNER` |
| `radius.controlInner` | 1.5 | `XplorerLookAndFeel.cpp:55` tick box fill |
| `stroke.default` | 2.0 | `BackgroundRenderer.cpp LINE_WIDTH` |
| `stroke.knobRing` | 2.4 | `XplorerLookAndFeel.cpp` knob track/value arc |
| `stroke.border` | 1.0 | tick box border, dialog list border |

#### RQ-DSN-021: Shared radius and stroke tokens

`radius.control`/`radius.controlInner` and
`stroke.default`/`stroke.knobRing` are already near-identical across the
vector background and the native controls drawn over it (2.0 vs. 2.0;
distinct 2.4 for the knob ring only because a thicker stroke reads better
at the knob's arc radius) — the geometry module shall expose both as named
tokens so this alignment is asserted, not coincidental, and any future
change to one is a deliberate decision about the other.

### 2.5 Iconography & Imagery

#### RQ-DSN-022: Raster shortcut icons flagged as a scaling risk

Shortcut buttons use existing GIF raster assets
(RQ-GUI-031); per this project's crispness principle (§1), raster icon
assets are a scaling risk at non-integer window scale, the same problem
the background bitmap had before ADR-JUC-013. Not a blocker for this
document, but flagged as a candidate for a future vector re-authoring pass
— recorded here so it is not silently forgotten, not to prescribe a
decision on its own.

### 2.6 Motion & Timing

| Token | Value | Source |
|---|---|---|
| `motion.hoverBrighten` | 0.4 | `XplorerLookAndFeel.cpp:40` `_ledColour.brighter(0.4F)` |
| `motion.indicatorHold` | ≈100 ms | `ADR-JUC-008` MIDI-activity LED retriggerable hold |
| `motion.popupFade` | *(JUCE default, not yet an explicit token)* | `setPopupDisplayEnabled` (RQ-GUI-034) |

#### RQ-DSN-023: Shared hover-brighten factor

`motion.hoverBrighten` shall be the shared factor for
*every* hover-brighten rule (§3), not only the knob's — when toggle
buttons/combo boxes/list rows gain a hover state (RQ-DSN-031), they use
this same token, so "how much brighter on hover" reads as one product
decision everywhere.

#### RQ-DSN-024: No motion token delays a control edit

Per the real-time principle (§1), no token in this
section shall be applied between a user's control edit and that edit
reaching the model/controller/synth (RQ-NFR-001) — motion tokens style
*feedback* (hover, transient popups, LED holds), never gate or delay the
underlying parameter change.

## 3. Component Interaction States

| State | Trigger | Visual rule | Currently implemented by |
|---|---|---|---|
| Idle/default | no interaction | base component tokens | all |
| Hover | pointer over, not pressed | brighten `colour.accent.default` (or the relevant token) by `motion.hoverBrighten` | **knob only** (ADR-JUC-009) |
| Active/pressed | pointer down/dragging | same rule as Hover (JUCE's `isMouseOverOrDragging(true)` already covers both) | knob only |
| Focused | keyboard focus | **none — deliberately not styled** (RQ-GUI-054, ADR-JUC-029): a focused control is indistinguishable from an idle one. Defined by RQ-GUI-042/RQ-DSN-033, implemented as an accent ring, then **withdrawn 2026-08-04** (owner decision, session GFX) — it competed graphically with the block-identity frames of RQ-GUI-045/RQ-GUI-052. Focus*ability* is unchanged; only its rendering is gone | none, by design |
| Disabled | control inactive | **not yet defined** — no shared opacity/desaturation rule exists | none |
| Selected | represents chosen option | background = `colour.surface.selected` | `SettingsDialog` list rows only |

### RQ-DSN-030: Interaction states declared per control type

Every interactive control type in the catalogue (§4)
shall declare which of the states above it implements; a control with no
entry for Hover/Disabled/Focused is not assumed exempt — it is an open gap
to close, tracked per-component in §4's table.
- *Amended 2026-08-04 (owner decision, session GFX).* **Focused is the one
  exception, and it is a closed decision rather than an open gap:** RQ-GUI-054
  forbids any focus rendering, so a control with no Focused entry is conformant
  and SHALL NOT be treated as unfinished. Hover and Disabled keep the rule
  above unchanged. Without this exception the "not assumed exempt" clause would
  re-open, on every future control, a gap the owner has deliberately closed.

### RQ-DSN-031: One hover rule across control types

WHEN toggle buttons, combo boxes and `SettingsDialog` list
rows gain a hover state (currently absent — only the rotary knob has one),
they shall use the same `colour.accent.default` + `motion.hoverBrighten`
rule as the knob, so hover feedback reads as one consistent affordance
across every control type, not a per-component invention.

### RQ-DSN-032: Shared disabled rule

A shared Disabled rule shall be defined (proposed:
`colour.text.disabled` = `text.primary` at a fixed reduced opacity, e.g.
50% — value to be confirmed by the owner, not asserted here) and applied
to every control that can be disabled; no control-specific disabled
treatment shall be introduced independently.

### RQ-DSN-033: Keyboard-focus visual rule (withdrawn)

*(**WITHDRAWN 2026-08-04** — owner decision, session GFX;
superseded by RQ-GUI-054, architecture ADR-JUC-029. The rule below was defined,
implemented and twice reworked; **it is no longer in force.** The design system
now specifies **no** focus treatment — see §3's Focused row. Kept as the
historical record.)* — A keyboard-focus visual rule shall be defined before any
keyboard-navigable dialog is built or extended — this is a genuine
accessibility gap in the current build (no component shows focus), not
merely a consistency nice-to-have (§6).
- *Amended 2026-08-03 (owner decision, session GUI).* The focus ring SHALL be
  **additive**: it is drawn **beside** the control's own border — outside it
  where there is room, immediately inside it otherwise — and SHALL NOT be
  drawn over that border. As first implemented it shared the border's
  geometry at a greater width, so it *replaced* the border. That was
  invisible while every border was a neutral grey carrying no information,
  and became a defect the moment borders started carrying block identity
  (RQ-GUI-045 selector buttons, RQ-GUI-052 matrix combos): focusing a control
  erased the very information the user was navigating by.
- The ring's width SHALL be its **own** semantic role (`strokeFocusRing`),
  not a width borrowed from another role. Borrowing is what let a change of
  intent elsewhere silently retune the focus indicator, and a single role is
  what keeps this rule *single and shared* across every control that draws
  one — check box, radio, combo box, page-family selector.
- Where the ring sits inside a border, its position SHALL be derived from
  that border's width by **one shared rule**, not restated per control: the
  border width varies at run time on some controls (a matrix combo's frame
  thickens while highlighted), so no fixed inset value can serve, and a
  per-site calculation is the same duplication a token would have been.
**Dependencies:** RQ-GUI-042, RQ-GUI-045, RQ-GUI-052, RQ-DSN-099, RQ-DSN-100;
ADR-JUC-017, ADR-JUC-028.
- **Acceptance (Gherkin):** *Given* a focused control that also has its own
  border, *When* it is rendered, *Then* both the border and the focus ring are
  visible and distinguishable. *Given* two different focusable control types,
  *When* both are focused, *Then* their rings share one width. *Given* the
  renderer sources, *When* they are read, *Then* the focus-ring inset is
  computed in exactly one place.
- *Withdrawal note (2026-08-04, session GFX).* Both amendments above were made
  to stop the ring hiding the borders it sat on; they succeeded, and the ring
  was still judged a graphic conflict — on a matrix combo it is a fourth frame
  meaning beside block identity, cross-reference highlight and the control's own
  border. `semantic.strokeFocusRing`, introduced here, has no consumer left and
  is removed from the token source of truth (RQ-DSN-063) by RQ-GUI-054, as is
  the shared `focusRingInside()` rule. The accessibility premise is partly —
  **not fully** — answered by the VFD's last-action readout (RQ-GUI-020): it
  reports the last *action*, not the current focus *position*, so a user merely
  tabbing has no cue. That residual gap is accepted knowingly (ADR-JUC-029,
  DEC-JUC-088).

## 4. Component Catalogue

*Focused is **not** an open gap in the tables below: RQ-GUI-054 removed the focus
indicator entirely, so "Focused" appearing under "States missing" means
"deliberately not styled", not "still to do" (RQ-DSN-030 as amended). The Hover
and Disabled entries are a separate matter: they predate ADR-JUC-017, which
implemented both, and are stale for that reason alone — out of scope here.*

### RotaryKnob (`BoundKnob` + `XplorerLookAndFeel::drawRotarySlider`)
| Field | Value |
|---|---|
| Anatomy | ring track, value arc (no centre pointer, no filled body — ADR-JUC-009) |
| States implemented | Idle, Hover/Active (brighten) |
| States missing | Disabled, Focused |
| Tokens used | `colour.control.track` (track), `colour.accent.default` (arc), `stroke.knobRing`, `motion.hoverBrighten` |
| Behaviour owner | RQ-GUI-030, RQ-GUI-031, RQ-GUI-034; ADR-JUC-009 |

### ToggleButton / TickBox (`XplorerLookAndFeel::drawTickBox`/`drawToggleButton`)
| Field | Value |
|---|---|
| Anatomy | square tick box (fill + border), caption label |
| States implemented | Idle (checked/unchecked) |
| States missing | Hover, Disabled, Focused |
| Tokens used | `colour.surface.base` (fill), `colour.accent.default` @ 60% alpha (border), `colour.accent.default` (checked fill), `radius.control`/`radius.controlInner`, `text.caption` |
| Behaviour owner | RQ-GUI-032 |

### ComboBox
| Field | Value |
|---|---|
| Anatomy | background, popup list, per-item label (dynamically sized) |
| States implemented | Idle |
| States missing | Hover, Disabled, Focused |
| Tokens used | `colour.surface.recessed` (background + popup), `colour.text.primary`, `text.display`…`text.dense` (dynamic fit) |
| Behaviour owner | RQ-GUI-032 |

### SettingsDialog list row
| Field | Value |
|---|---|
| Anatomy | row background, border |
| States implemented | Idle, Selected |
| States missing | Hover, Focused |
| Tokens used | `colour.surface.recessed` (default), `colour.surface.selected`, `colour.border.default` |
| Behaviour owner | RQ-GUI-025 |

### MIDI Activity LED panel (`MainComponent`)
| Field | Value |
|---|---|
| Anatomy | 3 square LEDs (fill + border), off/lit states per source |
| States implemented | Idle/off, Lit (event-triggered, `motion.indicatorHold`) |
| Tokens used | `colour.indicator.{automation,synthIn,synthOut}`, `colour.indicator.off.fill`, `colour.indicator.off.border` |
| Behaviour owner | RQ-GUI-022; ADR-JUC-008 |

### Modulation-matrix hover highlight (`ModMatrixPanel`)
| Field | Value |
|---|---|
| Anatomy | row background highlight |
| States implemented | Hover (of a related knob/selector, not of the row itself) |
| Tokens used | `colour.accent.default` (single source, ADR-JUC-011), `colour.surface.recessed` (base) |
| Behaviour owner | RQ-GUI-018; ADR-JUC-010, ADR-JUC-011 |

### Vector background (`BackgroundRenderer`)
| Field | Value |
|---|---|
| Anatomy | metal plate + gradient, wood rails, block diagram (frames, lines, stubs, captions), section-title bars |
| States implemented | static (no interaction) |
| Tokens used | `colour.metal.{top,mid}`, `colour.diagram.frame`, `colour.blue.underline`, `stroke.default`, `radius.control`, full typography scale (§2.2) |
| Behaviour owner | RQ-GUI-037; ADR-JUC-013 |

#### RQ-DSN-040: Missing component states tracked as open gaps

Every component listed above with a "States missing"
row is an open, tracked gap; closing it is a Tier M task per component
(new visual behaviour, contained to one file) once this requirements
document and its follow-up ADR are accepted — not implied or silently
batched into this document.

## 5. Layout Patterns

- **Fixed-diagram-anchor pattern**: the vector background's stub ticks are
  positioned from the same `ControlTable` knob-centre coordinates the
  controls themselves use (ADR-JUC-013) — single source of truth for
  alignment. Any future panel that overlays graphics on live controls shall
  follow this pattern (derive positions from one shared table) rather than
  hand-measuring two independent coordinate sets.
- **Shared page-family block pattern**: ENV/LFO/RAMP/TRACK areas are one
  control block rebound to the selected instance (RQ-GUI-010/011) — a
  layout pattern to reuse for any future "one block, many instances"
  screen, instead of duplicating the block per instance.
- **Uniform logical-canvas scaling**: the whole window scales as one unit
  preserving aspect ratio (RQ-GUI-005) — any new dialog/window shall use the
  same `AffineTransform`-based approach (ADR-JUC-013's diagram), not an
  independent per-dialog scaling scheme.

## 6. Accessibility & Ergonomics

### RQ-DSN-050: Text contrast check

`colour.text.primary` (white) on `colour.surface.
{base,recessed}` (both near-black) shall be verified against a minimum
4.5:1 contrast ratio as part of the follow-up ADR — both are very dark so
this is expected to pass, but is asserted here as a check to run, not
assumed.

### RQ-DSN-051: Meaning not conveyed by colour alone

The three MIDI-activity LEDs and the modulation-matrix
highlight currently convey meaning by **colour alone** (green/blue/red
source identity; accent-colour highlight vs. none). This is a genuine gap
against the "never colour-alone" rule (template §6): a colour-vision-
deficient user cannot distinguish the automation/synth-in/synth-out LEDs
by colour alone. Flagged for owner decision (e.g. distinct LED shapes or
position labels already exist per RQ-GUI-022's fixed layout — whether that
positional redundancy is sufficient, or a stronger cue is wanted, is an
owner call, not decided here).

### RQ-DSN-052: Minimum hit target of the knobs

Minimum hit target: the 49 rotary knobs render at their
full extracted control-table bounds (RQ-GUI-034); no token-driven size
reduction (e.g. a future "compact" variant) shall shrink a knob below its
current reference-derived bounds without an explicit owner decision, since
that bound is also the minimum comfortable pointer target today.

## 7. Framework Binding (JUCE)

### RQ-DSN-060: Single token header

A single header, e.g. `juce/app/src/DesignTokens.hpp`
(or, if headless testing is wanted per RQ-DSN-070, `xpl_app_core`'s
headless tree, mirroring the `BackgroundSpec`-in-core pattern ADR-JUC-013
considered and deferred) shall declare every token in §2 as a `constexpr`
value or accessor, with no `juce::Component`/`Graphics` dependency.
Spec-name → identifier transliteration: `colour.surface.recessed` →
`kColourSurfaceRecessed` (dot → nothing, PascalCase segments, `k` prefix
matching this codebase's existing constant style, e.g. `CANVAS_PADDING`
uses `SCREAMING_SNAKE_CASE` today — **owner to confirm** which convention
the new module follows; not silently decided here).
*(As built: `DesignTokens.hpp` is **generated** from `design-tokens.yaml`
(ADR-JUC-015), not hand-declared; token names are camelCase grouped in
`tokens::{global,semantic,component}` namespaces, so the dotted spec name
`colour.surface.recessed` maps to `tokens::semantic::surfaceRecessed`.)*

### RQ-DSN-061: Components read their values from the token header

`XplorerLookAndFeel`, `BackgroundRenderer`,
`ModMatrixPanel`, `SettingsDialog`, `ProgressWindow` and `MainComponent`
shall all read from `DesignTokens.hpp` instead of their current
independent literals; migrating each is a Tier M task per file (contained,
mechanical, testable by the grep-based check of RQ-DSN-071).

### RQ-DSN-062: State-to-code mapping

State-to-code mapping: Hover/Active uses
`juce::Component::isMouseOverOrDragging()`; Disabled uses `isEnabled()`;
~~Focused uses `hasKeyboardFocus()`~~ *(struck 2026-08-04, session GFX:
RQ-GUI-054 removed the Focused rendering, so no `draw*` override reads
`hasKeyboardFocus()` — the state has no visual rule left to resolve)*;
Selected is component-local state
(e.g. `SettingsDialog`'s row index) — each `draw*` override reads the
live JUCE state and resolves the matching §3 rule, no cached per-instance
state duplicating what JUCE already tracks (same principle as
ADR-JUC-011's single-source-of-truth LED colour).

### RQ-DSN-063: One source of truth for the code and the mockup

The C++ token module and the SVG mockup prototype shall
derive from ONE language-neutral source of truth (`juce/tools/design-tokens.yaml`),
so they cannot diverge on a token value: `DesignTokens.hpp` is *generated*
from it (`tools/generate_design_tokens.py`) and the mockup *consumes* it
(`tools/generate_background_mockup.py`, via the generator's shared
`resolve()`), closing the sync gap ADR-JUC-013 flagged. Mechanism decided in
ADR-JUC-015. *(Supersedes the earlier "import or mirror … hand-synced"
wording — the sync is now structural, not a review obligation.)*

## 8. Testability

### RQ-DSN-070: Headless testability of the token header

`DesignTokens.hpp` shall be consumable and unit-testable
headlessly (no display required), consistent with the `xpl_app_core`
pattern; under `session.unit_tests = true`, at minimum a compile-time/
static-assert-level check that component tokens only ever alias semantic
tokens (never a raw literal) is in scope for the follow-up implementation
task.

### RQ-DSN-071: Search-based check for raw literals

A grep-based check (e.g. `rg` for
`Colour::fromRGB|Colour\(0x` outside `DesignTokens.hpp`, and for
`juce::Font\(` with a numeric literal outside it) shall be run and reported
clean as part of the Definition-of-Done for any task closing an item in
§4's "States missing" / token-migration backlog.

## 9. Governance

### RQ-DSN-080: Adding a token

Adding a token: propose the row (tier, name per the §2
grammar, value, source) in this document, get owner sign-off on the
*value* if it's new (not just a rename of an existing literal), then add
the constant and migrate call sites in the same change.

### RQ-DSN-081: Changing a token's value without call-site edits

Changing a token's value shall never require a call-site
edit; if a change does require one, the token was not actually load-bearing
as a single source of truth and that is itself a defect to fix, not an
accepted cost of the change.

### RQ-DSN-082: Deprecating a token

Deprecating a token requires a zero-result grep for its
identifier across `juce/` before removal.

### RQ-DSN-083: Visual ADRs reference their tokens

Any future ADR-JUC-* deciding a visual-presentation detail
shall reference the RQ-DSN token(s) it uses or adds, per template §9 —
extends, never bypasses, this token set (mirrors how ADR-JUC-011 is
already referenced by RQ-GUI-018).

## 10. Non-Goals

- Does not alter any RQ-GUI/RQ-CTL functional behaviour — migrating a
  component onto tokens is a pure refactor (RQ-DSN-090).
- Does not fix the flagged accessibility gaps (§6) or missing states (§3) by
  itself — it documents them as tracked, owner-decidable items; fixing them
  is follow-up implementation work.
- Does not redesign the visual language (§1's principles are descriptive of
  the current, owner-validated direction, not a proposal to change it).

---

## Non-Functional Requirements

### RQ-DSN-090: Token migration is a pure refactor

Adopting this design system for an existing component is
a pure refactor: no RQ-GUI/RQ-CTL requirement it fulfils changes as a
result — only whether a literal is inline or token-referenced.

### RQ-DSN-091: Scope of this document and follow-up sign-off

This document defines token *structure* and *proposed*
values (explicitly flagged where a value is a proposal pending owner
confirmation, e.g. RQ-DSN-010's consolidation candidates, RQ-DSN-032's
disabled opacity, RQ-DSN-060's identifier casing); final sign-off and the
component-by-component migration are recorded in a follow-up ADR-JUC-*
and implementation plan, per the mandated requirements → ADR → plan →
implementation sequence (`prompt.md` §1.2, removed 2026-12-30, readable in git at `a746b1c`).

---

## Appendix: Good / Bad Examples (this codebase)

| ❌ Bad (current) | ✅ Good (target) | Why |
|---|---|---|
| `g.setColour(juce::Colour::fromRGB(30, 36, 44));` (`XplorerLookAndFeel.cpp:8`, `ModMatrixPanel.cpp:22`, `SettingsDialog.cpp:44`) | `g.setColour(DesignTokens::colourSurfaceRecessed());` | Same value, four independent literals — a colour change today means four hand-edits, easy to miss one |
| `FS_CAPTION = 12.0F` in `BackgroundRenderer.cpp` and an unrelated `12.0F` toggle-caption size in `XplorerLookAndFeel.cpp:75` | Both reference `text.caption` | Values coincide today by accident; a designer changing one would not know to change the other |
| Only `drawRotarySlider` checks `isMouseOverOrDragging` for a hover brighten | Every interactive `draw*` override checks its matching JUCE state and applies the shared `motion.hoverBrighten` rule | Hover is a control-type feature today, not a design-system rule — RQ-DSN-031 |
| `ledColour.withAlpha(0.6F)` (`XplorerLookAndFeel.cpp:50`) — a bespoke alpha, undocumented as a rule | A named, documented component-tier transform of `colour.accent.default` | Same pattern (alpha-modified accent) could silently diverge in a new component if not named |

---

## Traceability

| RQ-DSN | Depends on / relates to |
|---|---|
| 001–006 | RQ-SET-003, ADR-JUC-011 |
| 010–011 | RQ-GUI-032, RQ-GUI-033, ADR-JUC-013 |
| 020–024 | RQ-GUI-005, RQ-NFR-001, ADR-JUC-008, ADR-JUC-013 |
| 030–033 | RQ-GUI-018, RQ-GUI-022, RQ-GUI-031, RQ-GUI-034, ADR-JUC-008, ADR-JUC-009, ADR-JUC-010, ADR-JUC-011 |
| 040 | RQ-GUI-010, RQ-GUI-011, RQ-GUI-018, RQ-GUI-022, RQ-GUI-025, RQ-GUI-030–037, ADR-JUC-008–013 |
| 050–052 | RQ-GUI-005, RQ-GUI-022, RQ-GUI-034 |
| 060–063 | ADR-JUC-013 |
| 070–071 | RQ-NFR-007, RQ-TST (process) |
| 080–083 | ADR-JUC-011, ADR-JUC-013 |
| 090–091 | `prompt.md` §1.2 (removed 2026-12-30, readable in git at `a746b1c`) |
| 092–096 | RQ-GUI-046, RQ-GUI-047, RQ-GUI-048, RQ-SET-007, ADR-JUC-014, ADR-JUC-018–022 |
| 097 | RQ-GUI-033, RQ-GUI-049, ADR-JUC-014, ADR-JUC-015, ADR-JUC-023 |
| 098 | RQ-GUI-050, RQ-DSN-094, RQ-DSN-097, ADR-JUC-014, ADR-JUC-015, ADR-JUC-024 |
| 099 | RQ-GUI-051, RQ-GUI-037, RQ-GUI-044, RQ-DSN-021, RQ-DSN-094, ADR-JUC-013, ADR-JUC-014, ADR-JUC-015, ADR-JUC-027 |
| 100 | RQ-GUI-045, RQ-GUI-052, RQ-DSN-023, RQ-DSN-092, RQ-DSN-094, RQ-DSN-095, RQ-DSN-099, ADR-JUC-014, ADR-JUC-018, ADR-JUC-020, ADR-JUC-028 |
| 102 | RQ-GUI-028, RQ-GUI-074, RQ-GUI-075, RQ-DSN-020, ADR-JUC-014, ADR-JUC-015, ADR-JUC-035 |
