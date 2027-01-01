---
type: overview
synth: both
sources: code of XplorerEditor and SuperJX
updated: 2026-12-30
---
# Knowledge base: XplorerEditor as a VST3 plugin

Working notes for FTR-VST-001, ADR-VST-001 and PLAN-VST-002 (TASK-VST-002), to avoid repeating the analysis at each task. It
defines no requirement: where it disagrees with FTR-VST-001 or ADR-VST-001, they win. Update it when a task proves a point wrong
or settles an open one. Line numbers are avoided on purpose: find a name with the `code-model` skill.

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
| 3 | The sending queue is first in, first out: each tick adds up to N changed parameters and sends one. **It must not be changed**: the image of the modulation matrix depends on its order (`KB-VST-transmit-queue-report.md`) | `scanChangedParametersIntoQueue()`, `workerThreadProc()` | Automating several parameters makes the delay grow without end |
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

The page also exists on the synthesizer, which only accepts a parameter of the page it shows. The values of the host go into the transmit queue like those of a knob (decision of the owner): one curve follows in time, several curves together arrive late but whole. Figures in `KB-VST-transmit-queue-report.md`.

## Open point: does sending a sound overwrite a program?

A dump carries a program number. `storeSinglePatchToSynth()` sends the dump **and then** a store message, and its comment calls it the only permanent change. But `sendFullToneToSynthIntoProgram()` selects the same program again after the dump, which suggests that the synthesizer keeps the dump somewhere. The code cannot settle this. It must be tried on a real Xpander before a project sends its sound by itself.

## Taken from SuperJX, and not

- **Taken**: processor owning the session, own standalone application without an audio device, silent external instrument, lock-free exchange with the audio thread, JSON state, one plugin per output, Steinberg validator, archive with both products.
- **Not taken**: context menu for the actions (the shortcut buttons exist), fact index, JUCE 9 (this project stays on 8.0.9, to keep the upgrade apart).

## Rule of scope

The VST3 work does not change the behaviour of the application (owner, 2026-12-30). One exception, asked by the owner: the progress of a transfer on the VFD (RQ-GUI-084). A potential defect found on the way is added to the list of `KB-VST-transmit-queue-report.md`, not corrected.

## Where things are in XplorerEditor

| Subject | Place |
|---|---|
| Creation order of the session: settings, logger, controller, registry, look, handlers, controls, `applyMidiSettings()`, `start()` | `juce/app/src/MainComponent.cpp`, constructor |
| Seven controller handlers to route from the session to the window: parameter, MIDI activity, full tone, page, modulation entry, dump progress, and the local edit of the registry | same |
| Menu actions, all through `menuItemSelected()`; identities in `MenuIds.hpp` | same; `juce/app/core/include/xplorer/app/` |
| Eight shortcut buttons, `_shortcutActions` | `createShortcutButtonsAndDisplay()` |
| Rename by double-click on the display | `mouseDoubleClick()` |
| Scaled canvas, menu bar, file drop | `ScaledCanvasComponent`, same files |
| Settings window: pages MIDI, User interface, Randomizer, Logging; automation input `_autoIn` and table `_automationTable` | `juce/app/src/SettingsDialog.cpp`, `MidiSettingsPage` |
| Settings folder: common application data, else that of the user | `preferredSettingsDirectory()`, `fallbackSettingsDirectory()` |
| Settings behind an interface, with an in-memory version for the tests | `ISettingsService`, `InMemorySettingsService` |
| Page and instance to parameter name, both ways | `PageFamilyModel.hpp`: `resolveControlTag()`, `familyParameterFor()` |
| Parameter definitions: page, subpage, range, label | `XpanderTone::initializeParameterMap()`, `XpanderToneFixedParameters.inc` (generated, never edited) |
| Matrix parameter names | `amountSourceParameterNameForEntry()`, `quantizeSourceParameterNameForEntry()` |
| Patch to bytes and back | `XpanderTone::toByteArray()`, `fromByteArray()` |
| Sending thread | `XpanderController::workerThreadProc()`, `AbstractControllerWorker.cpp` |
| Simulated MIDI for the tests | `MockMidiBackend` |
| Tests with JUCE windows and fonts | target `xpl_tests_app_juce`, `juce/tests/CMakeLists.txt`, which lists application sources by name |

## What the VST3 work added

| Subject | Place |
|---|---|
| Session without its window, commands on their thread, notices | `juce/app/core`: `Session`, `CommandThread` |
| Values of the host, their list, its notes | `juce/app/core`: `HostMailbox`, `HostParameterList`, `HostPlaying`; `juce/app/src/HostParameters.cpp` |
| Settings part project, part user | `juce/app/core`: `ProjectSettingsService` |
| Plugin, its window, its state | `juce/app/src`: `Processor`, `PluginWindow`, `ProjectState` |
| Who builds the session of each product | `juce/app/src/SessionFactory.cpp` |
| One plugin per output | `juce/midi`: `ReservedMidiBackend` |
| Simulated synthesizer, message loop, plugin fixture | `juce/tests/support/`, `juce/tests/plugin/PluginFixture.hpp` |

A function called back later must not keep the window: commands keep the controller, dialogs a `SafePointer`.

## Threads

- **Message thread**: window, handlers (through `JuceEventDispatcher`, thus `callAsync`), and every command of the controller, waits included.
- **Sending thread**: one `std::jthread` per controller, stopped and restarted by each full load (`stop()`, `start()`).
- **MIDI input threads**: one per port; they change the model directly.
- **Added in a host**: the audio thread, and any thread for `getStateInformation()`.
- **Trap**: a function posted by `callAsync` may run after its window or session is gone. Handlers capture `this` today, which is safe only because the window lives as long as the program.

## Protocol used by the plugin

| Message | Bytes |
|---|---|
| Patch dump | built by `toByteArray()`, with the editing program number |
| Request a patch | `F0 10 02 00 00 <program> F7` |
| Store in a program (permanent) | `F0 10 02 07 <program> F7` |
| Select a page | `F0 10 02 0B <page> <subpage> F7` |
| Change a parameter of the page shown | `F0 10 02 0A 00 <button> 00 00 00 <value> <sign> F7` |
| Edit a matrix line | `F0 10 02 0F 00 <id> 00 <command> 00 <value> 00 F7` |

Delays: never under 20 ms between SysEx messages on an Xpander, up to 100 ms on a Matrix-12 (owner); 30 ms by default in the settings, 100 ms around program changes, 150 ms between the patches of a bank. After a program change the editor selects the page VCO 1 itself.

## Where to look in SuperJX

| Need | File in `../SuperJX` |
|---|---|
| Plugin target, codes, standalone-only sources | `src/plugin/CMakeLists.txt` |
| Processor, silent output, state | `src/plugin/Processor.cpp` |
| Application without an audio device | `src/plugin/StandaloneApp.cpp`, `SettingsFile.cpp` |
| Host parameters, echo of the host | `src/plugin/HostParameters.cpp` |
| Mailbox and notes without a lock | `src/plugin/HostMailbox.cpp`, `HostNotes.cpp` |
| Link between session and windows | `src/plugin/SessionRelay.cpp` |
| JSON state, whole check before a change | `src/plugin/ProjectState.cpp` |
| One plugin per output | `src/midi_juce/Reservation.cpp` |
| Validator, Windows version, icon and imports | `tests/CMakeLists.txt`, `tests/plugin/` |
| Archive with both products | `.github/actions/package-deployment/package-deployment.sh` |
| Reasons and sources of the choices | `agnos-process/2.architecture/ADR-DAW-001-host-integration.md`, `ADR-STA-001-standalone-application.md` |

Differences to remember: SuperJX has one control per parameter and no page; it sends the whole sound in 195 bytes; it uses JUCE 9.0.7, so check each JUCE option against 8.0.9 before copying it.

## Build and delivery to adapt

- `juce_add_plugin` changes the place of the programs: `VST3/` and `Standalone/` under the artefact folder. `build-app` looks for `Xplorer.exe`, `Xplorer.app` and `Xplorer`, and the macOS screenshot action uses its result.
- Kept on the application: icon, version resource (`JUCE_USER_DEFINED_RC_FILE`), static Windows runtime, `XPL_VERSION_FULL_STRING`.
- The 15 stream workflows are generated by `juce/tools/generate_workflows.py`: change the generator, not the files.
- The software inventory `sbom/xplorer.sbom.spdx.json.in` must list what is added to the delivery.

## Open points

| Point | Settled by |
|---|---|
| Does a dump without a store message change a program? | settled: **yes** (`KB-VST-hardware-validation.md`); RQ-VST-011 reads and asks instead |
| Can a host and the plugin share a Windows port? | trial by the owner, TASK-VST-007 |
| Does JUCE 8.0.9 pass the validator as 9.0.7 does? | settled: yes, 47 tests of 47 (TASK-VST-007) |
| Room for one more button under the display | settled: nine buttons over the width of the glass (TASK-VST-012) |
| Order between the queue and the commands that wait 100 ms, once moved to another thread | settled: same messages as the application (TASK-VST-006) |
| Building on Linux and macOS | first canary build of the branch; written on Windows, only checked with Clang |
