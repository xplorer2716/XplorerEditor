# ADR-MLT-002: Multi patch screen

## Status
Accepted (owner, 2027-01-01)

## Context
The MULTI tab takes the place of the SINGLE one, with the same display, buttons and menus (mockup `juce/tools/multi-mockup-xpander.svg`). The plugin
shows the same `MainComponent`, without tabs. The design system is that of ADR-JUC-014, ADR-JUC-015 and ADR-JUC-020.

## Decision

### DEC-MLT-011: Tab strip outside the canvas
- **Statement**: `ScaledCanvasComponent` SHALL use a component `ModeTabs`, under the canvas and at its scale, for choosing the mode.
- **Rationale**: The plugin does not use this class: it has no tabs and keeps its size. The canvas and its coordinates do not change (RQ-MLT-001).

### DEC-MLT-012: Window height with the tab strip
- **Statement**: `windowSizeForScale` SHALL use the height of the canvas plus that of the strip, 786 + 28, for the sizes of the View menu.
- **Rationale**: At 1x the window becomes 1440 × 954 instead of 1440 × 922: RQ-SCL-001 and RQ-SCL-002 are to be changed with their tests.

### DEC-MLT-013: Opaque multi panel over the single controls
- **Statement**: `MainComponent` SHALL use a component `MultiPanel` that covers the canvas under the display, the lamps and the buttons, for showing the multi patch.
- **Rationale**: The display, the menus and the dialogs exist once. The single controls stay in place, hidden and not clickable.

### DEC-MLT-014: Geometry computed from the counts
- **Statement**: `MultiPanel` SHALL use a function without JUCE component, from the numbers of voices and zones to the rectangles of the controls, for its layout.
- **Rationale**: The rules are those of the mockup script; the case of 12 voices and 6 zones is tested without a Matrix-12 (RQ-MLT-016).

### DEC-MLT-015: Zone colours from the live palette
- **Statement**: `MultiPanel` SHALL use the colours of the blocks of `BlockPalette`, through one table, for the zones, the pairs of voices and the separators.
- **Rationale**: No new colour, and the choices of the user in the settings apply (RQ-MLT-004, RQ-DSN-095). The sizes of the strip, of the fader and of the bars are new tokens (RQ-MLT-019, RQ-DSN-080).

### DEC-MLT-016: Commands allowed by mode in one table
- **Statement**: The menus, the buttons and the keyboard shortcuts SHALL use one table of the commands allowed in multi mode, for being enabled or not.
- **Rationale**: The three already share `menuItemSelected`. The table has no JUCE type and is tested alone (RQ-MLT-021).

## Consequences
- **Easier**: the plugin can receive the tab later: only its strip is missing.
- **Harder**: the vertical fader is a new kind of control, with its tokens and its states.
- **Constrained**: a screen of 1920 × 1080 still shows the window at 1x; the larger scales pass to full screen a little earlier.

## Alternatives Considered
- **Second main component**: rejected, the display, menus and dialogs would exist twice.
- **`juce::TabbedComponent`**: rejected, it owns its pages, while the display is shared by both.
- **Strip inside the canvas**: rejected, each coordinate of the SINGLE tab would move, and the plugin would show it.

## Diagram

```mermaid
classDiagram
    MainWindow *-- ScaledCanvasComponent
    ScaledCanvasComponent *-- MainComponent
    ScaledCanvasComponent *-- ModeTabs : application only
    PluginWindow *-- MainComponent
    MainComponent *-- MultiPanel
    MainComponent *-- DisplayPanel
    MultiPanel *-- VoiceColumn
    MultiPanel *-- ZoneBlock
    MultiPanel *-- ZoneKeyboard
    MultiPanel ..> MultiLayout : rectangles
    MultiPanel ..> BlockPalette : colours
    MainComponent ..> ModeCommands : allowed commands
```

```mermaid
sequenceDiagram
    participant U as User
    participant T as ModeTabs
    participant M as MainComponent
    participant C as MultiPatchEditor
    participant X as Xpander
    U->>T: MULTI
    T->>C: enter the multi mode
    C->>X: MULTI, then the default patch the first time
    C-->>M: mode changed
    M->>M: show MultiPanel, disable the other commands
    X-->>C: dump
    C-->>M: patch changed
    U->>X: SINGLE on the panel
    X-->>C: SINGLE
    C-->>M: mode changed
    M->>T: select SINGLE, nothing sent
```
