# PLAN-JUC-007: Phase 6 — Integration & cut-over

### TASK-JUC-070: Windows build validation + packaging
- **Tier**: L
- **Description**: Windows build validation + packaging: native MSVC `windows-latest` CI (`windows-app-release.yml`) building `XplorerApp` (x64) + tests, uploading `Xplorer.exe` as an artifact; `make-windows-local.bat` provides the equivalent local MSVC x64 GUI build with CMake prerequisite discovery. *MinGW cross-compile ruled out — JUCE `#error`s on it (RQ-BLD-008).*
- **Requirement and ADR refs**: RQ-BLD-002, RQ-BLD-008

### TASK-JUC-071: Manual hardware validation checklist executed by owner
- **Tier**: —
- **Status**: Done
- **Description**: Manual hardware validation checklist executed by owner (real Xpander/Matrix-12). **Status: Done — full checklist completed by the owner against real hardware (confirmed 2026-09-19).**
- **Requirement and ADR refs**: RQ-TST-006

### TASK-JUC-080: Vector background
- **Tier**: L
- **Status**: Done
- **Description**: Vector background (added 2026-07, session goal): replace `main-background.jpg` by a JUCE-drawn vector background per ADR-JUC-013 — `paintVectorBackground` (`BackgroundRenderer.cpp`) transcribing the owner-validated mockup 1:1 (boxes/lines/stubs/captions/sections/out-labels), direct `Graphics` paint (no image buffering under the canvas transform), procedural brushed-metal/wood textures with fixed seed; JPEG dropped from BinaryData and the splash now renders the vector background to an image *(splash removed 2026-08-04 by PLAN-GFX-002 / TASK-GFX-004, RQ-GUI-055, ADR-JUC-030 — see below; JPEG stays dropped)*. See ADR-JUC-013 Implementation Notes for the two recorded deviations. **Status: Done — built (XplorerApp, exit 0) and visually verified against the mockup under Xvfb; controls overlay their stubs exactly.**
- **Requirement and ADR refs**: RQ-GUI-037, RQ-GUI-005

### TASK-JUC-081: Vector background corner finish
- **Tier**: S
- **Status**: Done
- **Description**: Vector background corner finish (added 2026-07, owner review of TASK-JUC-080): stroke the diagram signal lines as `juce::Path` segments with rounded joint + end-cap style (`frameStroke`) instead of `drawLine`, so perpendicular 90° junctions get the same softly-rounded corner as the block frames (`drawRoundedRectangle`) rather than a notched butt-cap. Cosmetic only, no geometry change. **Status: Done — rebuilt (XplorerApp, exit 0) and verified under Xvfb; all line corners now match the frames.**
- **Requirement and ADR refs**: RQ-GUI-037, ADR-JUC-013

### TASK-JUC-082: Vector background finish pass
- **Tier**: S
- **Status**: Done
- **Description**: Vector background finish pass (added 2026-07, owner review): (1) drop the procedural brushed-metal streaks that read as unwanted horizontal lines — keep only the gentle vertical luminance gradient (light shading); (2) re-sync the SVG prototype `ADR-JUC-013-mockup-generator.py` / `ADR-JUC-013-mockup.svg` with the JUCE code (streaks removed + round line caps, so the script keeps prototyping the real rendering). Cosmetic only. **Status: Done — rebuilt (XplorerApp, exit 0) and verified under Xvfb; SVG regenerated.**
- **Requirement and ADR refs**: RQ-GUI-037, ADR-JUC-013

### TASK-JUC-083: Canvas top-band crop
- **Tier**: M
- **Status**: Done
- **Description**: Canvas top-band crop (added 2026-07, owner review): remove the 32 px dead band the reference bitmap reserved for the WinForms menustrip (measured on the original: 14 px dark strip + 18 px empty plate, first content at y=32). `extract_control_table.py` gains `CANVAS_TOP_CROP = 32` (every control y shifts up; the script also no longer re-extracts the retired background bitmap), `GeneratedControlTable.inc` regenerated, `LOGICAL_CANVAS_HEIGHT` 813 → 781, and the diagram geometry (kept in reference/mockup coordinates) is translated up by the crop in both `BackgroundRenderer.cpp` and the SVG prototype generator. **Status: Done — rebuilt (XplorerApp, exit 0), verified under Xvfb: diagram starts right under the menu bar, controls stay aligned on their stubs, bottom row intact.**
- **Requirement and ADR refs**: RQ-GUI-037, RQ-GUI-001, ADR-JUC-013

### TASK-JUC-084: Rotary knob transparent interior
- **Tier**: S
- **Status**: Done
- **Description**: Rotary knob transparent interior (added 2026-07, owner review): `drawRotarySlider` no longer fills a dark knob body — the interior is left transparent so the (non-opaque) `Slider`'s panel background shows through; only the ring track + coloured crown are drawn. **Status: Done — rebuilt (XplorerApp, exit 0), verified under Xvfb: knobs show the shaded background inside the ring.**
- **Requirement and ADR refs**: RQ-GUI-031, ADR-JUC-009

### TASK-JUC-085: Vector background padding + flat section bars
- **Tier**: M
- **Status**: Done
- **Description**: Vector background padding + flat section bars (added 2026-07, owner review): (1) keep a 5 px black margin at the top of the panel and add a matching one at the bottom (`CANVAS_PADDING`), so a full-screen window clears the menu bar and OS taskbar — `CANVAS_TOP_CROP` becomes 32−5=27, `LOGICAL_CANVAS_HEIGHT` 781→786, table regenerated, painter + SVG generator inset the panel and translate the diagram by the new crop; (2) repaint the section-title bars as flat rects with a left-to-right blue luminance gradient (bright at the label) instead of the vertical tube gradient. **Status: Done — rebuilt (XplorerApp, exit 0) and full test suite green (81/81); verified under Xvfb.**
- **Requirement and ADR refs**: RQ-GUI-037, ADR-JUC-013

### TASK-JUC-086: Vector background alignment pass
- **Tier**: S
- **Status**: Done
- **Description**: Vector background alignment pass (added 2026-07, owner review): (1) fill the top/bottom panel margins with panel material (full-height metal + wood rails) instead of black — the black bands made the menu-bar edge stand out; (2) snap every diagram stub tick and its caption to the exact control-table knob centre (the mockup values had drifted, worst on TRACK X ~3–7 px), so all rotaries are centred under their ticks; (3) left-align the LAG IN / TRACK IN labels with their selector combos (x=combo left) at a common 9 px offset. Painter + SVG generator updated together. **Status: Done — rebuilt (XplorerApp, exit 0), test suite green (81/81), verified under Xvfb.**
- **Requirement and ADR refs**: RQ-GUI-037, ADR-JUC-013

### TASK-JUC-087: Combo box full-text labels
- **Tier**: M
- **Status**: Done
- **Description**: Combo box full-text labels (added 2026-07, issue #12): `XplorerLookAndFeel::getComboBoxFont` override — per combo box, measures its widest item label against the text area `LookAndFeel_V4::positionComboBoxText` lays out (box width − 30px arrow zone − 10px label border) and shrinks the base font (down to a 9px floor) so it always fits, instead of JUCE's default 70%-squish-then-ellipsis. **Status: Done — rebuilt (XplorerApp, exit 0), test suite green (81/81); verified under Xvfb: no ellipsis anywhere (KEYBD, VCO1, TRIANGLE, 1 POLE LOW, etc. all shown in full).**
- **Requirement and ADR refs**: RQ-GUI-032, issue #12

### TASK-JUC-088: Page copy/paste UI
- **Tier**: M
- **Status**: Done
- **Description**: Page copy/paste UI (added 2026-07, issue #13): new `PageSelectorButton` (`PageFamilyBlock.hpp/.cpp`) — right-click opens a "Copy Page"/"Paste Page" context menu (Paste greyed out per `XpanderController::canClipboardPasteTo`), Ctrl+C/Ctrl+V do the same while the button is focused; both call the already-ported controller clipboard (`setClipboardSource`/`pasteClipboardTo`/`clearClipboard`, RQ-CTL-040 — no controller change needed). Left-click keeps the normal radio-selection behavior. **Status: Done — rebuilt (XplorerApp, exit 0), test suite green (81/81); verified interactively under Xvfb with xdotool: right-click ENV_2 → Copy Page → right-click ENV_4 shows Paste Page now enabled → click → app stable.**
- **Requirement and ADR refs**: RQ-GUI-027, RQ-CTL-040, issue #13

### TASK-JUC-089: VFD unassigned-CC sentinel
- **Tier**: S
- **Status**: Done
- **Description**: VFD unassigned-CC sentinel (added 2026-07, issue #11): `VfdDisplayHelper::showControlEdit` now excludes `unassignedControlChange()` (128, the CC-name list's last "None" entry) from the shown `MIDI CC:` line, matching the reference's `ccNumber != Length-1` check — previously every unassigned parameter (the loaded defaults are all `NAME;128`) showed "MIDI CC: 128". **Status: Done — rebuilt (XplorerApp, exit 0), test suite green (81/81).**
- **Requirement and ADR refs**: RQ-GUI-020, issue #11

### TASK-JUC-079: AGNOS process conformance
- **Tier**: S
- **Description**: AGNOS process conformance (added 2026-07): write `agnos-process/_sessionstate/session.yaml` (platform=linux, unit_tests=false); rename artifact identifiers to the AGNOS `<TYPE>-<TRI>-NNN` format under the single migration trigram `JUC` — `ADR-NNN` → `ADR-JUC-NNN` and `TASK-JUCE-NNN` → `TASK-JUC-NNN` (numbers preserved) — across ADR files, plan, requirements, analysis and all source-code/CMake traceability comments. RQ IDs keep their per-area trigrams (already conformant). Comments/docs only; no behaviour change.
- **Requirement and ADR refs**: RQ-TST (process)

### TASK-JUC-072: Cross-compat campaign
- **Tier**: M
- **Status**: Done
- **Description**: Cross-compat campaign: patch libraries and settings exchanged between .NET and JUCE builds. **Status: Done — full campaign completed by the owner, confirmed working both directions (confirmed 2026-09-19).**
- **Requirement and ADR refs**: RQ-MOD-050, RQ-SET-006, RQ-NFR-003

### TASK-BLD-021: README.md functional-description rewrite
- **Tier**: S
- **Status**: Done
- **Description**: README.md functional-description rewrite (added 2026-07-25, session `feature/BLD`): reintroduce the full functional feature list from the archived .NET README (`xplorer2716/XplorerEditor-dotnet-archive`) — single-patch load/save, extract-from-dump, get-all-from-synth, all-data backup/restore, 226-parameter editing, real-time bidirectional automation, page copy/paste, rename/goto/store, live dual-editing sync, randomizer — folded together with the JUCE-specific evolutions already documented (vector UI, block-colour identity, cross-platform target, AGNOS process). No change to Status/Installation/License sections beyond what the feature rewrite requires. **Status: Done** — delivered in commit `260d68f`, merged to `main` via PR #22; `README.md` now carries the full "Main features" list plus a "What's new in the JUCE port" section. *(Status corrected 2026-07-27 during the traceability audit: commit `7829484`, titled "TASK-BLD-021/022 mark Done", in fact only flipped TASK-BLD-022 — this entry was left at "Not Started" although the work was merged.)* *(Formerly TASK-BLD-001: renumbered 2026-12-30, that ID also names a later task, the one the code cites. Commits up to 2026-08-06 use the former ID.)*
- **Requirement and ADR refs**: none (documentation)

### TASK-BLD-022: `main`-branch alpha pre-release
- **Tier**: M
- **Status**: Done
- **Description**: `main`-branch alpha pre-release (added 2026-07-25, session `feature/BLD`): additive step in the `windows-app-release.yml` workflow, gated on `github.ref == 'refs/heads/main'`, publishing the built `Xplorer.exe` as a GitHub Release (`softprops/action-gh-release`) tagged `alpha-<run_number>-<short-sha>`, `prerelease: true`, `make_latest: false`; release notes = `git log <previous alpha tag>..HEAD --pretty='- %s (%h)'` (first-ever release falls back to the last 20 commits). Requires adding `permissions: contents: write` to the job. **Status: Done** — `permissions: contents: write` + `fetch-depth: 0` added; two new steps appended to `windows-app-release` gated on `github.ref == 'refs/heads/main'`. YAML validated (`python3 -c "import yaml..."`); functional trigger **confirmed end-to-end in production** (verified 2026-07-27): every `main` merge since has published its alpha pre-release automatically — `alpha-72-2c82dfc`, `alpha-78-4dcb400`, `alpha-81-07b4e38` — each with `Xplorer.exe` attached, `prerelease: true`, and notes listing only the commits since the previous alpha. *Acceptance (Gherkin, per RQ-BLD-009):* Given a push to `main` that touches `juce/**`, When the Windows build succeeds, Then a pre-release GitHub Release is created with `Xplorer.exe` attached, a tag distinct from production tags, and notes listing only the commits since the previous alpha release; Given a production release exists, When the new alpha publishes, Then the production release stays GitHub's "Latest". *(Formerly TASK-BLD-002: renumbered 2026-12-30, that ID also names a later task, the one the code cites. Commits up to 2026-08-06 use the former ID.)*
- **Requirement and ADR refs**: RQ-BLD-009; ADR-BLD-001

### TASK-MAC-001: macOS Release CI build
- **Tier**: M
- **Status**: Done
- **Description**: macOS Release CI build (added 2026-07-29, session `feature/MAC`, issue-free — owner request): new `macos-app-release.yml` — `macos-latest` (arm64, `CMAKE_OSX_ARCHITECTURES=arm64` pinned explicitly), builds the JUCE GUI app in Release, runs the test suite, uploads the produced `Xplorer.app` bundle as a CI artifact. *Amended 2026-07-29 (owner): the initial artifact-only scope is lifted — on `main` the bundle is also attached to the commit's shared alpha pre-release (TASK-MAC-003).* **Status: Done — green on `9ea06cf` (run 30439335158): Release build on `macos-latest` (arm64) succeeds, `ctest` passes, and `Xplorer.app` is packaged with `ditto` and uploaded as artifact. The first run (`7939a93`) had failed to compile — not a workflow defect but the real portability finding of TASK-MAC-004.** **Acceptance Criteria:** Given a push or PR touching `juce/**`, When `macos-app-release.yml` runs, Then the Release build succeeds on arm64 and `Xplorer.app` is uploaded as a downloadable artifact; Given a run on `main`, When it completes, Then the bundle is also attached to that commit's alpha pre-release.
- **Requirement and ADR refs**: RQ-BLD-011, RQ-BLD-002, RQ-BLD-010; ADR-BLD-002

### TASK-MAC-002: macOS Debug CI build
- **Tier**: M
- **Status**: Done
- **Description**: macOS Debug CI build (added 2026-07-29, session `feature/MAC`, owner request): new `macos-app-debug.yml` — `macos-latest` (arm64 pinned), Debug config, `XPL_BUILD_TESTS=ON`, running the full suite including the real-metrics JUCE-linked test (`xpl_tests_app_juce`) against macOS's own font-rendering stack — extending the RQ-GUI-047/048 fit guarantee, already checked on Windows, to a third platform. *Amended 2026-07-29 (owner): no longer tests-only — the Debug bundle is uploaded as an artifact and, on `main`, attached to the shared alpha pre-release (TASK-MAC-003).* **Status: Done — green on `9ea06cf` (run 30439335330): Debug build succeeds and the `Run unit tests (Debug, incl. real-metrics combo-box fit)` step passes, so `xpl_tests_app_juce` has now measured every shipped combo-box label against macOS's own text stack — the cross-platform claim ADR-JUC-022 made is, for the first time, actually checked on macOS rather than argued. Bundle packaged and uploaded (9.2 MB); the pre-release step correctly reports `skipped` off `main`.** **Acceptance Criteria:** Given a push or PR touching `juce/**`, When `macos-app-debug.yml` runs, Then the Debug build succeeds on arm64 with tests on and `ctest` runs every suite — including `xpl_tests_app_juce` — to completion; Given a combo-box label that would overflow at the shipped size under macOS's real font metrics, When this workflow runs, Then `xpl_tests_app_juce` fails the build.
- **Requirement and ADR refs**: RQ-BLD-012, RQ-GUI-047, RQ-GUI-048, RQ-DSN-096; ADR-BLD-002, ADR-JUC-022

### TASK-MAC-003: Shared alpha pre-release across all build workflows
- **Tier**: M
- **Status**: Done (closed 2026-12-30, owner) — mechanism since superseded by ADR-BLD-003 (RQ-BLD-013 superseded; `alpha-prerelease` action removed)
- **Description**: Shared alpha pre-release across all build workflows (added 2026-07-29, owner request mid-session): all four build workflows (`windows-app-release`, `windows-app-debug`, `macos-app-release`, `macos-app-debug`) attach their binary to **one** pre-release per `main` commit, each asset named for its own os/arch/config. Tag derivation moves from `github.run_number` (per-workflow, would split one commit across four releases) to the commit count, and the derivation + notes + create-then-upload sequence is factored into a composite action `.github/actions/alpha-prerelease` so the four cannot disagree. Publication is idempotent: first arrival creates, others `--clobber`-upload; the upload is unguarded so a genuinely failed creation still fails the run. **Status as of 2026-07-29 — YAML validated, asset names verified unique across the four publishers, and all four workflows confirmed green on `9ea06cf` with the new step wired in and correctly reporting `skipped` off `main` (`windows-app-release` 30439335141, `windows-app-debug` 30439335151, `macos-app-release` 30439335158, `macos-app-debug` 30439335330). What remains unverified is the publish path itself: it is guarded by `github.ref == 'refs/heads/main'`, so no feature-branch run can exercise release creation, tag derivation or the concurrent-publisher race. First `main` merge is the verification.** **Acceptance Criteria:** Given a push to `main` touching `juce/**`, When all four build workflows succeed, Then exactly one pre-release exists for that commit carrying four distinctly-named assets; Given two workflows publishing simultaneously, When both run, Then one creates the release and the other only adds its asset, and neither fails.
- **Requirement and ADR refs**: RQ-BLD-013, RQ-BLD-009, RQ-BLD-011, RQ-BLD-012; ADR-BLD-002 (DEC-BLD-010), ADR-BLD-001

### TASK-MAC-004: macOS portability fix
- **Tier**: S
- **Status**: Done
- **Description**: macOS portability fix — hidden virtual `saveTone` (added 2026-07-29, found by the very first `macos-app-debug` run): AppleClang rejects `XpanderController.hpp` under `-Woverloaded-virtual`, an error given RQ-BLD-003's warnings-as-errors, because the 1-arg `saveTone(filename)` convenience overload hides `AbstractController`'s virtual `saveTone(filename, writer)`. Neither GCC (default flags) nor MSVC reports it, so it was latent. First resolved in `9ea06cf` with a `using midiapp::controller::AbstractController::saveTone;` declaration. **Superseded after owner design review:** the 1-arg method is not a specialisation of the inherited 2-arg virtual at all — it is a distinct Xplorer-level operation (pick the Xplorer writer, delegate, then clear the *page clipboard*, a notion that does not exist anywhere in the framework layer — verified: zero occurrences of `clipboard` under `juce/framework/`). Sharing the name was therefore the actual defect, and the `.NET` original only got away with it because C# hides by signature while C++ hides by name. Final fix: the Xplorer operation is renamed `saveXplorerTone(filename)`, so no overload set spans the inheritance boundary, the inherited `saveTone(filename, writer)` stays reachable untouched, and the `using` is no longer needed. Making it an `override` was explicitly rejected: it would push the clipboard concern into a base contract that has no clipboard and give polymorphic callers an unrequested side effect. **Status: Done — GCC `-Wall -Wextra -Woverloaded-virtual` compiles the controller clean with no `using`; a `static_cast` probe proves both `X::saveTone(string, IToneWriter&)` (inherited) and `X::saveXplorerTone(string)` still resolve, i.e. nothing is hidden; full build including `XplorerApp` succeeds and the whole suite is green (85/85, 1 environment-dependent MIDI scenario skipped).** **Acceptance Criteria:** Given the `-Woverloaded-virtual` diagnostic enabled, When `XpanderController.cpp` is compiled, Then it compiles without warning; Given the fix reverted, When it is compiled again, Then the compile fails — proving the check is not vacuous.
- **Requirement and ADR refs**: RQ-BLD-003, RQ-BLD-012; ADR-BLD-002

### TASK-MAC-005: Naming symmetry on the load side
- **Tier**: S
- **Status**: Done
- **Description**: Naming symmetry on the load side (added 2026-07-29, owner review following TASK-MAC-004): `XpanderController::loadTone(filename)` is the same kind of Xplorer-level operation as the save side — it picks the Xplorer reader, delegates, then clears the page clipboard — so it is renamed `loadXplorerTone(filename)` for the same reason. **Distinct from TASK-MAC-004 in that there was no defect to fix here:** the 2-arg `loadTone` *is* a genuine `override` (Xplorer loading really does specialise the base contract — all-notes-off, resync, full tone sent to the synth), and because both overloads were declared in the derived class nothing was ever hidden. The change makes the naming state that intent instead of depending on that accident, and both header declarations now carry a comment explaining why the load side legitimately has an override while the save side must not. **Status: Done — controller compiles clean under `-Wall -Wextra -Woverloaded-virtual`; a `static_cast` probe proves all four members still resolve (`saveTone`/`loadTone` 2-arg inherited-or-overridden, `saveXplorerTone`/`loadXplorerTone` 1-arg); full build including `XplorerApp` succeeds and the suite is green (85/85, 1 environment-dependent MIDI scenario skipped).** **Acceptance Criteria:** Given a caller holding an `XpanderController`, When it invokes the Xplorer-level load or save, Then the method name says so; Given a caller holding an `AbstractController&`, When it invokes `loadTone`/`saveTone`, Then the inherited contract resolves unchanged.
- **Requirement and ADR refs**: RQ-CTL-001, RQ-CTL-002, RQ-CTL-040

### TASK-BLD-023: Alpha tag readability
- **Tier**: S
- **Status**: Done
- **Description**: Alpha tag readability — timestamp instead of hex short-sha (added 2026-08-06, owner report, session GUI). `.github/actions/alpha-prerelease/action.yml`: `TAG` derivation changes from `alpha-$(git rev-list --count HEAD)-$(git rev-parse --short HEAD)` to `alpha-$(TZ=UTC git log -1 --format=%cd --date=format-local:'%Y%m%d-%H%M%S' HEAD)` — HEAD's own committer timestamp (UTC forced explicitly), never wall-clock "now", so all four independently-run publishing workflows (`windows-app-release/-debug`, `macos-app-release/-debug`) still compute the identical tag for one commit, preserving DEC-BLD-010's core invariant. Per ADR-BLD-002 (DEC-BLD-011, supersedes DEC-BLD-010's tag format). **No unit test**: a shell one-liner inside a composite GitHub Action, no headless-testable logic — verified instead by running the exact command locally against this repo's own `HEAD` (produced `20260806-230235`, matching the `YYYYMMDD-HHmmSS` format requested) and by reading `--date=format-local:`'s documented behaviour (converts to the `TZ` env var's zone, not the runner's own default) before relying on it. **Status: Done** — command verified locally; the actual CI path (gated on `github.ref == 'refs/heads/main'`) is exercised on the next `main` merge, same verification gap already noted for TASK-MAC-003's own publish path. *Acceptance (Gherkin):* Given a push to `main`, When any build workflow publishes to the shared alpha pre-release, Then the tag reads `alpha-YYYYMMDD-HHmmSS` using HEAD's own committer time in UTC; Given all four build workflows for the same commit, When each computes its tag independently, Then all four compute the identical string. *(Formerly TASK-BLD-003: renumbered 2026-12-30, that ID also names a later task, the one the code cites. Commits up to 2026-08-06 use the former ID.)*
- **Requirement and ADR refs**: RQ-BLD-013 (amended); ADR-BLD-002 (DEC-BLD-011)

### TASK-BLD-024: Watch the shared alpha-prerelease action from every build workflow
- **Tier**: S
- **Status**: Done
- **Description**: Watch the shared alpha-prerelease action from every build workflow (added 2026-08-06, found by the owner immediately after TASK-BLD-023: Windows showed the new tag format after a manual `workflow_dispatch`, macOS still showed the old one after a "Re-run jobs" on its existing `push` run). Root cause: TASK-BLD-023's commit touched only `.github/actions/alpha-prerelease/action.yml` and `agnos-process/**`, neither matching any of the four workflows' `paths:` filter (`juce/**` + each workflow's own `.yml`), so none auto-triggered on it; `macos-app-release`/`macos-app-debug` also have no `workflow_dispatch`, so "Re-run jobs" was the only re-run path available and it replays the run's **original** commit, not current `main`. Fix: `'.github/actions/alpha-prerelease/**'` added to the `push`/`pull_request` `paths:` of all four workflows (`windows-app-release/-debug`, `macos-app-release/-debug`) — each workflow's own-file self-watch means this very commit triggers all four together, verifying the fix on every platform at once instead of waiting for an unrelated `juce/**` change. Per ADR-BLD-002 (DEC-BLD-012). **No unit test**: workflow trigger configuration, no headless-testable logic; all four `.yml` files validated with `python -c "import yaml..."` before committing. **Status: Done** — YAML valid on all four; the four workflows firing together on this commit is the live verification. *Acceptance (Gherkin):* Given a future change touching only `.github/actions/alpha-prerelease/**`, When it is pushed to `main` or opened as a PR, Then all four build workflows trigger automatically; Given this task's own commit, When it is pushed, Then `windows-app-release`, `windows-app-debug`, `macos-app-release` and `macos-app-debug` all run and, on `main`, all publish to the same newly-tagged alpha pre-release. *(Formerly TASK-BLD-004: renumbered 2026-12-30, that ID also names a later task, the one the code cites. Commits up to 2026-08-06 use the former ID.)*
- **Requirement and ADR refs**: RQ-BLD-013 (amended); ADR-BLD-002 (DEC-BLD-012)
