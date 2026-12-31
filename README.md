# Xplorer

![Platform](https://img.shields.io/badge/platform-JUCE%20%2F%20C%2B%2B20-blue)
[![Quality gate status](https://sonarcloud.io/api/project_badges/measure?project=xplorer2716_XplorerEditor&metric=alert_status)](https://sonarcloud.io/summary/new_code?id=xplorer2716_XplorerEditor)
[![License: AGPL v3](https://img.shields.io/badge/License-AGPLv3-green.svg)](https://www.gnu.org/licenses/agpl-3.0)

![Xplorer UI](/docs/assets/README.XplorerFullScreen.jpg)

**A real-time, bi-directional editor for the Oberheim Xpander and Matrix-12, as an application and as a VST3 plugin, for Windows, macOS and Linux.**

Xplorer is not just another generic synthesizer editor with ranges of slider controls that are all the same and don't really tell you what you are doing.
Xplorer is developed by an Xpander owner for use by Xpander and Matrix-12 owners. With Xplorer you quickly get an overview of all parameters of a single patch, including an overview of the Modulation Matrix — each functional block of the signal path (VCO, VCF, ENV, LFO, RAMP, LAG, TRACK, Modulation Matrix) is colour-coded so you can read the panel at a glance.

With Xplorer you can tweak the sound simultaneously using a computer mouse, a hardware MIDI controller, the automation of your DAW, or directly on your Xpander or Matrix-12. Use the method you prefer to change the sound. Xplorer's display shows you in real-time which parameter is currently being modified.

"Real-time and bi-directional" means that every change you make in Xplorer is reflected into the synthesizer memory with minimal latency, and vice-versa. Whether you change the sound parameters on the synthesizer, in Xplorer, or with a MIDI controller, the software and the synthesizer will simultaneously update the parameters of the sound, without needing to reload the patch into the synthesizer memory.

The main goal of Xplorer is to explore the sound capabilities of these wonderful synths (hence the name). More to come in the next releases...

## User manual

**[Read the user manual](docs/manual/XplorerUserManual.md)**: installation, application or plugin, MIDI ports step by step, first sounds, and help when something does not work.

It also comes as a PDF with each release after `2026.09.06-2032`: in every archive, and alone as `Xplorer-<version>-User-Manual.pdf`.

## Main features

- Modification of all the parameters of a single patch, modulation matrix included
- Works in both directions: what you change on the synthesizer moves in the window too, without reloading the patch
- Single patch load/save on disk, rename, go to patch, store into the synthesizer
- Backup and restore of the synthesizer's whole memory (single and multi patches) to/from a SysEx file
- Extraction of all single patches, from the synthesizer or from a bank file, into a folder
- Copy/paste page for TRACK, ENV, LFO, and RAMP pages (e.g. copy all ENV1 page parameters and paste them to ENV3)
- Patch randomizer, with settings that keep the results playable
- In the application: MIDI control of the parameters with freely assignable control changes, even for filter modes (except the Modulation Matrix), and an on-screen piano keyboard
- In the plugin: automation by the DAW, and the sound saved with your project

## VST3 plugin

Put Xplorer on a track of your DAW, like a virtual instrument. The plugin comes with each release after `2026.09.06-2032`, beside the application. It:

- **plays the synthesizer** from the notes of its track
- **offers 207 parameters to automation**, modulation amounts included: each envelope, LFO, ramp and track has its own, whatever page is displayed
- **saves the sound and the MIDI settings with the project**. When the project opens, Xplorer compares its sound with that of the synthesizer; if they differ, you choose which one to keep
- **opens the MIDI ports of the synthesizer itself**: no virtual MIDI cable is needed

Good to know:

- The plugin makes no sound: record the audio outputs of the synthesizer.
- Turn off the MIDI ports of the synthesizer in the settings of the DAW, input and output: Xplorer needs them for itself.
- Automate few parameters at the same time: the synthesizer handles its messages slowly. The manual [explains why](docs/manual/XplorerUserManual.md#the-pages-of-the-synthesizer).

## What's new in the JUCE port

- **Vector-drawn, resizable user interface** — the whole panel (background, block frames, signal-path diagram) is drawn with vector primitives instead of a fixed bitmap, so it stays crisp at any window size and on high-resolution displays
- **Window size presets & full screen** — a View menu offers five size presets (1x to 2x) plus full screen, falling back to full screen automatically when a preset doesn't fit the display; the VFD's glyph grid is snapped to whole device pixels so text stays equally crisp at every scale
- **Colour-coded functional blocks** — VCO, VCF, ENV, LFO, RAMP, LAG, TRACK and the Modulation Matrix each carry their own colour identity (frame, fill and section header), with a live modulation-matrix highlight, making the signal-path diagram easier to read at a glance
- **Refined VFD display** — a recessed bezel and vector-drawn segments, with the three MIDI-activity indicators redesigned as glowing lamps instead of flat squares
- **Double-click to type a value** — double-clicking any slider opens a numeric entry field for precise parameter values
- **Preset values from the number row** — hover a knob and press a key of the number row to jump to a preset value; the oscillator frequencies follow musical intervals
- **Double-click to rename from the VFD** — double-clicking the VFD display opens the patch rename dialog directly
- **Your own colours** — the knobs and each functional block can be recoloured, with a live preview
- **Native cross-platform target** — Windows, Linux and macOS, on a modern C++20/JUCE stack with no legacy third-party framework dependency
- **Modernised interaction feedback** — consistent hover and disabled states across every control, radio-button selectors matching the reference hardware panel (e.g. FM destination, LAG timing), and instant startup with no splash screen

This port also aims to demonstrate the integration of AI software development agents such as GitHub Copilot and Claude Code into the SDLC, by following a strict process and ensuring end-to-end traceability, using the AGNOS lightweight agentic development process (see the [agnos-process](agnos-process) folder).

## Requirements

- An Oberheim Xpander or Matrix-12, and a MIDI interface connected in both directions (MIDI IN and MIDI OUT)
- Windows (x64), macOS (Apple silicon) or Linux (x64)
- For the plugin: a DAW that accepts VST3 instruments

Tried with a real Xpander, the plugin in FL Studio and in Cubase. Not tried with a Matrix-12. The macOS and Linux versions are built and checked by automatic tests at each change; **macOS is still experimental**.

## Installation

Download the archive of your system from the [latest release](https://github.com/xplorer2716/XplorerEditor/releases/latest). Start the application from any folder. For the plugin, copy `Xplorer.vst3` whole to the VST3 folder of your system, then scan the plugins again in your DAW. The binaries are not signed: the [manual](docs/manual/XplorerUserManual.md#installation) says how to accept the first start, and gives the VST3 folders.

## Project structure

- [juce](juce): C++ source code of the application and of the plugin, with its tests (CMake)
- [docs/manual](docs/manual): user manual, and the tool that makes its PDF
- [agnos-process](agnos-process): AGNOS requirements / architecture-decision / plan artifacts

## Community

- Found a bug or have an idea? Open an issue using the
  [Bug Report](https://github.com/xplorer2716/XplorerEditor/issues/new?template=bug_report.yml) or
  [Feature Request](https://github.com/xplorer2716/XplorerEditor/issues/new?template=feature_request.yml) form.
- Want to contribute code? See [CONTRIBUTING.md](CONTRIBUTING.md) — it
  covers the workflow and, if you use an AI coding agent (GitHub Copilot,
  Claude Code, ...), the mandatory AGNOS process.
- This project follows a [Code of Conduct](CODE_OF_CONDUCT.md).
- Found a security vulnerability? **Don't open a public issue** — see
  [SECURITY.md](SECURITY.md) for private reporting.

## Credits

- Segmented LED Display - ASCII Library https://github.com/dmadison/led-segment-ascii

## License

This project is licensed under the AGPL v3.
See [LICENSE](LICENSE).

## Links

- website: https://xplorer2716.github.io/XplorerEditor.site/

