# XplorerEditor as a VST3 plugin: analysis

<!-- TASK-VST-002, RQ-VST-001 to RQ-VST-027, ADR-VST-001 -->

State of `dev` on 2026-12-30, compared with SuperJX (`0996bf7`). Structure read with the `code-model` skill; the functions cited were read in full. Nothing was tried in a host or on a synthesizer.

## What can be reused as it is

- **Layers**: `model`, `controller`, `framework`, `midi` and `settings` are libraries without a user interface.
- **Parameters by name**: `AbstractController::setParameter(name, value)` changes the model whatever page the window shows.
- **System MIDI ports**: opened by the program itself, as in SuperJX.
- **Dialogs**: all asynchronous; no `runModalLoop`.
- **Shared state**: the only mutable static variable is the state of the logger (`Logger.cpp:56`).

## What must change

| # | Finding | Place | Effect in a host |
|---|---|---|---|
| 1 | The window component owns the controller, the MIDI ports and the settings, and starts and stops them | `MainComponent` constructor and destructor | Closing the plugin window would lose the sound and close the ports |
| 2 | Opening sends a program change and asks for the patch | `XpanderController::start()` | A project scan or load would change the synthesizer |
| 3 | The sending queue is first in, first out, without a limit: each tick adds up to N changed parameters and sends one | `scanChangedParametersIntoQueue()`, `workerThreadProc()` | Automating several parameters makes the delay grow without end |
| 4 | A parameter of another page needs a page message first, plus one more delay | `needsPageSelect()` | Alternating between two pages halves the rate |
| 5 | `setParameter()` takes a lock, searches a text and allocates | `AbstractController`, `AbstractParameter` | Not allowed on the audio thread |
| 6 | Waits of 100 ms and more on the message thread | `sleepMs()` callers | Freezes the window of the host |
| 7 | The destructor resets the default look and closes the logger | `MainComponent::~MainComponent()` | Closing one plugin window affects the other instances |
| 8 | MIDI settings are in one file for the computer | `XmlSettingsService` | Two instances would use the same port |
| 9 | `JUCEApplication::getInstance()` is used | `MainComponent::menuItemSelected()` | Null in a plugin |
| 10 | One target, `juce_add_gui_app` | `juce/app/CMakeLists.txt` | No VST3 format |

## Pages and automation

The host must see the parameters of the **model**, not the knobs of the window. A knob such as "ENV attack" stands for five parameters, `ENV_1_ATTACK` to `ENV_5_ATTACK`; the page only chooses which one it shows.

| Group | Count | Host parameters |
|---|---:|---:|
| VCO, VCF, VCA, FM, lag | 40 | 40 |
| Tracking generators, 3 x 6 | 18 | 18 |
| Envelopes, 5 x 14 | 70 | 70 |
| LFO, 5 x 7 | 35 | 35 |
| Ramps, 4 x 6 | 24 | 24 |
| Modulation matrix, amount, 20 lines | 20 | 20 |
| Modulation matrix, quantize, source, destination | 60 | 0 |
| **Total** | | **207** |

Sources, destinations and quantize build the patch rather than play it: they are saved with the project but not automated. An amount means nothing on a line without a source.

The page also exists on the synthesizer, which only accepts a parameter of the page it shows. Sending the newest values, grouped by page, bounds the delay: with 8 parameters on 4 pages and 20 ms between messages, each one is refreshed every (8 + 4) x 20 = 240 ms.

## Open point: does sending a sound overwrite a program?

A dump carries a program number. `storeSinglePatchToSynth()` sends the dump **and then** a store message, and its comment calls it the only permanent change. But `sendFullToneToSynthIntoProgram()` selects the same program again after the dump, which suggests that the synthesizer keeps the dump somewhere. The code cannot settle this. It must be tried on a real Xpander before a project sends its sound by itself.

## Taken from SuperJX, and not

- **Taken**: processor owning the session, own standalone application without an audio device, silent external instrument, lock-free exchange with the audio thread, JSON state, one plugin per output, Steinberg validator, archive with both products.
- **Not taken**: context menu (the shortcut buttons exist), fact index, JUCE 9 (this project stays on 8.0.9, to keep the upgrade apart).
