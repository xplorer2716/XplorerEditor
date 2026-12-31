# FTR-BLD-001: Build System & Tooling

### RQ-BLD-001: CMake build with a pinned JUCE dependency

The C++ implementation shall build with CMake (≥ 3.22) fetching JUCE 8.x as a pinned dependency, with no manually-copied binaries.

### RQ-BLD-002: Target platforms

The primary target platform shall be Windows (x64); the non-UI layers (MID, FMW, MOD, CTL, SET) shall also compile and run their tests headless on Linux. *Amended 2026-07-29: macOS (arm64) is added as an additional CI-covered GUI-app build target — see RQ-BLD-011/RQ-BLD-012 — without changing Windows' status as the primary target.*

### RQ-BLD-003: C++20, warning-clean project code

The code shall use C++20, compile warning-clean at high warning levels (/W4, -Wall -Wextra) with warnings-as-errors for project code.

### RQ-BLD-004: Dedicated top-level directory for the C++ tree

The C++ tree shall live in this repository under a dedicated top-level directory, leaving the .NET solution untouched and buildable during the whole migration.

### RQ-BLD-005: One library per layer from a single CMake invocation

A single CMake invocation shall build libraries per layer (midi, framework, model, controller, settings), the application, and the test executables.

### RQ-BLD-006: AGPL v3 licensing of the sources

*(amended 2026-08-05, session ABT — architecture: ADR-ABT-002)* — All source files shall carry the **AGPL v3** header; JUCE shall be used under its **AGPL** option (no commercial JUCE license assumed).
- *Amended 2026-08-05 (owner decision, session ABT) — relicensed from GPL v3 to AGPL v3.* The original wording ("GPL v3 header ... GPL option") was accurate for JUCE 6/7, which offered a GPLv3 open-source tier. **JUCE 8.0.9 — the pinned version (RQ-BLD-001) — offers AGPLv3, not GPLv3**, verified against the vendored tag's own `LICENSE.md` (finding surfaced by TASK-ABT-004/ADR-ABT-001 while writing the dependency-disclosure SBOM). GPLv3 §13 permits combining GPL and AGPL-licensed code, but the AGPL's network-source-disclosure obligation travels with the combination — so a project linking AGPL-licensed JUCE cannot correctly remain declared plain GPLv3. See ADR-ABT-002 for the full analysis and the (rejected) alternative of purchasing a commercial JUCE license to stay GPLv3. **Dependencies:** RQ-BLD-001, RQ-NFR-005; ADR-ABT-002.
- **Acceptance (Gherkin):** *Given* the repository root, *When* `LICENSE` is read, *Then* it is the text of the GNU Affero General Public License, version 3. *Given* any source file carrying the project's licence header, *When* it is read, *Then* the header names the GNU Affero General Public License, not the GNU General Public License. *Given* `juce/CMakeLists.txt`, *When* its `SPDX-License-Identifier` line is read, *Then* it reads `AGPL-3.0-or-later`.

### RQ-BLD-007: Linux CI for the non-UI test suite

*(revised 2026-08-16, session BLD, owner decision during the canary/preprod trigger review)* — CI shall build and run the non-UI test suite on Linux (GitHub Actions), triggered manually (`workflow_dispatch`) rather than automatically on every push. *When this was decided, dropping the automatic trigger left Linux uncovered*: `linux-headless-release` was then the only Linux build in the pipeline. **TASK-BLD-006 has since closed that gap** — `linux-x64` is a full deployment platform (canary, preprod and prod), so Linux regressions are caught automatically again and this workflow is now only the headless, non-UI suite it always was.

### RQ-BLD-008: Windows GUI binary built with MSVC

The Windows (x64) GUI binary shall be produced with the MSVC toolchain. JUCE does not support MinGW (`juce_TargetPlatform.h` `#error`s on `__MINGW32__`), so cross-compiling the GUI app from Linux with MinGW-w64 is not viable; the amd64 `Xplorer.exe` is built by a native Windows CI job (`.github/workflows/windows-app-release.yml`) that also runs the unit suite and uploads the binary as an artifact.

### RQ-BLD-011: macOS arm64 Release build in CI

**EARS type: Event-driven.** WHEN a push or pull request touches `juce/**`, CI SHALL build the JUCE GUI application for macOS (arm64) in Release configuration and upload the resulting `.app` bundle as a downloadable GitHub Actions artifact — mirroring RQ-BLD-008's Windows build. *Rationale:* the JUCE GUI app targets macOS as a real user platform, and a downloadable Release-config build lets the owner validate it without a local toolchain. *Amended 2026-07-29 (owner decision, same session, before merge): the original "CI artifact only, no GitHub Release" restriction is lifted — on `main` the bundle is additionally published to the shared alpha pre-release per RQ-BLD-013.* **Dependencies:** RQ-BLD-002, RQ-BLD-010, RQ-BLD-013, ADR-BLD-002.
- **Acceptance (Gherkin):** *Given* a push or pull request touching `juce/**`, *When* `macos-app-release.yml` runs on `macos-latest` (arm64), *Then* the build succeeds in Release configuration and the produced `Xplorer.app` bundle is uploaded as a CI artifact. *Given* a run on `main`, *When* it completes, *Then* the bundle is additionally attached to that commit's shared alpha pre-release (RQ-BLD-013).

### RQ-BLD-012: macOS arm64 Debug build in CI, with tests

**EARS type: Event-driven.** WHEN a push or pull request touches `juce/**`, CI SHALL also build the JUCE GUI application for macOS (arm64) in Debug configuration with tests enabled, running the full suite including the real-metrics combo-box fit check (`xpl_tests_app_juce`) against macOS's own font-rendering stack — extending the cross-platform fit guarantee of RQ-GUI-047/RQ-GUI-048/RQ-DSN-096 to a third platform, mirroring `windows-app-debug`. **Dependencies:** RQ-GUI-047, RQ-GUI-048, RQ-DSN-096, ADR-JUC-022, ADR-BLD-002.
- **Acceptance (Gherkin):** *Given* a push or pull request touching `juce/**`, *When* `macos-app-debug.yml` runs on `macos-latest` (arm64), *Then* the build succeeds in Debug configuration with `XPL_BUILD_TESTS=ON` and `ctest` runs every suite, including `xpl_tests_app_juce`, to completion. *Given* a combo-box label that would overflow at the shipped size on macOS's real font metrics, *When* this workflow runs, *Then* `xpl_tests_app_juce` fails the build (not just logs).

### RQ-BLD-014: SBOM placed beside the executable

*(specified 2026-08-05, session ABT — architecture: ADR-ABT-001)* — **EARS type: Event-driven.** WHEN the JUCE application target is built, the build SHALL place a Software Bill of Materials in **SPDX 2.3 JSON** format, named **`xplorer.sbom.spdx.json`**, in the same directory as the produced executable, describing the third-party components the product depends on — so the running application can disclose them (RQ-GUI-057) by reading a build artifact rather than a hard-coded list.
- **Format is fixed by its future producer.** SPDX (not CycloneDX) is required because it is the format GitHub's own dependency-graph export emits natively: a later CI step SHALL be able to replace the shipped file with GitHub's generated SBOM **without any application change**. The application's reader therefore depends on the SPDX schema only, never on this repository's particular file.
- **Location is fixed by the consumer.** The file SHALL be a sibling of the executable, resolved at run time from the executable's own path — the same convention already used for the default patch `oberheim.syx` (RQ-GUI-008, DEC-JUC-100), so a copied or relocated install keeps working.
- **Absence is not a build failure.** The application SHALL handle a missing or unusable SBOM as a normal, reported condition (RQ-GUI-057), so a developer build that skipped the copy still runs and still opens its dependency window.
- *Rationale:* discharges the attribution obligations of the bundled components (RQ-BLD-006) with an artifact that is machine-generated at source, and decouples the disclosure content from the application's release cycle. **Priority:** Must. **Dependencies:** RQ-GUI-057, RQ-BLD-006, RQ-BLD-005; ADR-ABT-001.
- **Acceptance (Gherkin):** *Given* a successful build of the application target, *When* the output directory is listed, *Then* `xplorer.sbom.spdx.json` sits beside the executable. *Given* that file, *When* it is parsed, *Then* it is valid JSON, declares an SPDX version, and its package list covers every third-party component bundled in the binary. *Given* a build tree where the file was deleted, *When* the application is launched and its dependency window opened, *Then* the application reports the absence and does not fail. *Given* GitHub's own dependency-graph SBOM for this repository, *When* it replaces the shipped file verbatim, *Then* the application reads it with no code change.
- **Amended 2026-08-18 (owner decision, session BLD) — sibling-file delivery superseded by embedding.** The owner reversed the "sibling of the executable, swappable without a rebuild" property this requirement's location clause and its last two acceptance lines depend on: `xplorer.sbom.spdx.json` (and `oberheim.syx`, RQ-GUI-008/ADR-JUC-032 DEC-JUC-100) are now compiled into the executable as `BinaryData` instead of copied beside it, so the deployment is one self-contained file, immune to a file sitting next to it being edited, deleted or substituted. **What survives:** the document format (SPDX 2.3 JSON), its generation from the build's own version (RQ-BLD-022), and "absence is impossible" replacing "absence is not a build failure" — there is no longer a file that can go missing. **What is retracted:** the sibling-of-the-executable location, and the GitHub-generated-SBOM-swapped-in-verbatim acceptance line — a post-build swap is exactly what embedding forecloses, accepted deliberately in exchange for tamper-resistance. See ADR-BLD-005 (DEC-BLD-027, DEC-BLD-028), which also supersedes DEC-JUC-100 and ADR-ABT-001's DEC-ABT-002/DEC-ABT-007.

---

## Product Versioning

*Specified 2026-08-16, session BLD — architecture: ADR-BLD-003. Discharges the gap deliberately
deferred by RQ-GUI-025's note of 2026-08-05: the About box's version string was a hard-coded
literal matching neither the CMake project version nor any published release tag.*

> **Reworked 2026-08-16 (owner requirement, session BLD).** This section was drafted around a
> **semantic** version `MAJOR.MINOR.PATCH` **declared** in one file and validated against a pushed
> `vX.Y.Z` tag. The owner's delivery model replaces that with a version **derived from the commit**
> and a two-branch deployment flow (RQ-BLD-019..RQ-BLD-028). **RQ-BLD-015 and RQ-BLD-016 survive**
> — one source of truth, and an About box that reads what was built — but 015's mechanism changes
> from *single declaration* to *single derivation*: with a computed version there is no literal to
> be the single copy of. **RQ-BLD-017 and RQ-BLD-018 are superseded** by RQ-BLD-020 and RQ-BLD-028
> respectively. Nothing in this section was ever implemented, so the change costs no rework.

### RQ-BLD-015: Single derivation of the product version

*(reworked 2026-08-16, session BLD — was "single declaration", now "single derivation")* — **Category:** Functional. **EARS type: Ubiquitous.** The product version SHALL be produced by **one derivation, in one place**, and every artifact that states a version — the CMake project, the GUI application target, the About dialog, the Windows executable's version resources, the macOS bundle's `Info.plist`, the generated SBOM's describing package, the deployment archive names and the release tag — SHALL take its value from that one derivation. No file in the repository SHALL contain a literal product version.
- *Rationale:* the version is currently written out four times (`juce/CMakeLists.txt`, `juce/app/CMakeLists.txt`, `juce/app/src/MainComponent.cpp`, `juce/app/sbom/xplorer.sbom.spdx.json`) with nothing keeping them equal — the classic duplicated-literal defect the process forbids, here across four different languages. **Priority:** Must. **Dependencies:** RQ-BLD-001, RQ-BLD-005, RQ-BLD-014, RQ-BLD-020; ADR-BLD-003 (DEC-BLD-013, DEC-BLD-014, DEC-BLD-015).
- **Acceptance (Gherkin):** *Given* the repository, *When* it is searched for the current version string, *Then* exactly one non-generated file declares it and every other occurrence is produced from that file at build time. *Given* the single declaration is changed to a new version, *When* the project is configured and built, *Then* the CMake project version, the application target version, the About dialog text and the shipped SBOM's describing package all report the new value with no other file edited.

### RQ-BLD-016: About dialog version taken from the build

**Category:** Functional. **EARS type: Event-driven.** WHEN the user opens the About dialog, the application SHALL display the product name and version taken from the build's own compile-time definitions, never from a literal written in application source.
- *Rationale:* closes the RQ-GUI-025 defect at its root — a source literal cannot be kept in step with the build, so the dialog must read what was actually built. **Priority:** Must. **Dependencies:** RQ-BLD-015, RQ-GUI-025; ADR-BLD-003 (DEC-BLD-015).
- **Acceptance (Gherkin):** *Given* the application sources, *When* they are searched for a literal product version, *Then* there is no match. *Given* a build whose declared version is `X.Y.Z`, *When* the About dialog is opened, *Then* its version row reads the product name followed by `X.Y.Z`. *Given* the declared version is changed and the application rebuilt, *When* the About dialog is opened, *Then* it reports the new version with no source edit.


---

## Delivery Model — two long-lived branches, three deployment streams

*Specified 2026-08-16, session BLD — architecture: ADR-BLD-003 (branching, versioning, release
streams) and ADR-BLD-004 (per-platform build and packaging). Owner requirement.*

**Vocabulary, fixed by the owner and used consistently below.** A **deployment** is a GitHub
Release. It is never a synonym for a *release build* — that phrase is reserved for the CMake
configuration (`Release` vs `Debug`). The two words were colliding in RQ-BLD-009/011/013 and the
distinction is what this section is written against.

### RQ-BLD-019: Two long-lived branches, one deployment behaviour each

**Category:** Functional. **EARS type: Ubiquitous.** The repository SHALL carry **two long-lived branches** and feature branches, and each SHALL have exactly one deployment behaviour:
- **`main`** — production. Deployments from `main` SHALL be GitHub Releases that are **not** pre-releases and that take the repository's **Latest** badge. `main` SHALL be built in **Release configuration only**.
- **`dev`** — integration / pre-production, and the repository's **default branch**. Deployments from `dev` SHALL be GitHub Releases marked **pre-release**, carrying a note stating plainly that they are not production deployments. `dev` SHALL be built in **both Debug and Release** configurations.
- **`feature/*`** — canary. These SHALL produce **no deployment at all**, in neither stream; their binaries SHALL remain GitHub Actions artifacts of their own run. They SHALL be built in both Debug and Release.
- **Protection.** `main` SHALL be protected explicitly. *This is not automatic:* GitHub protects the default branch only through a rule, and `dev` is taking that role — leaving `main` to inherit protection would leave it with none.
- *Rationale:* owner requirement, 2026-08-16 — the single-branch model gives no place to integrate and validate a change before it reaches the stream users are pointed at. **Priority:** Must. **Dependencies:** RQ-BLD-020, RQ-BLD-028; ADR-BLD-003 (DEC-BLD-013). **Supersedes:** RQ-BLD-009 and RQ-BLD-013, whose whole subject is "`main` publishes an alpha pre-release".
- **Acceptance (Gherkin):** *Given* the repository settings, *When* the default branch is read, *Then* it is `dev`. *Given* a push to `dev`, *When* its workflows complete, *Then* exactly one GitHub Release exists for that commit, marked pre-release, and it does not hold the Latest badge. *Given* a production deployment from `main`, *When* the Releases page is viewed, *Then* it carries no pre-release badge and holds the Latest badge. *Given* a push to any `feature/*` branch, *When* its workflows complete, *Then* no release and no tag were created and the binaries are downloadable only from the run's artifacts. *Given* a pull request that targets `dev`, *When* its verification workflows complete, *Then* they build and run the tests against the merge result but publish no release — only the eventual push that lands the merge on `dev` publishes (ADR-BLD-003, DEC-BLD-024). *Given* the branch protection rules, *When* they are read, *Then* `main` is covered by one.

### RQ-BLD-020: Version derived from the commit being built

**Category:** Functional. **EARS type: Ubiquitous.** The product version SHALL be **derived from the commit being built**, as `YYYY.MM.DD-HHMM` taken from that commit's own committer timestamp **in UTC**, with a stage suffix appended for non-production streams. The derivation SHALL produce **three forms**, and each consumer SHALL take the form it can carry:

| form | example | consumers | why this form |
|---|---|---|---|
| numeric | `2026.8.19.1740` | CMake `project(VERSION)`, `juce_add_gui_app(VERSION)`, Windows `FILEVERSION`/`PRODUCTVERSION`, `CFBundleVersion` | four integers, no zero-padding, no suffix |
| display | `2026.08.19-1740` | release tag, release title, deployment archive names | human-readable, zero-padded |
| full | `2026.08.19-1740-preprod` | About dialog, Windows `ProductVersion` **string**, `CFBundleShortVersionString`, SBOM describing package | carries the stage |

- **Stage suffix.** `refs/heads/main` **or any tag** → none; `refs/heads/dev` → `-preprod`; any other ref → `-canary`.
  - *Corrected 2026-08-16, during TASK-BLD-002, before any workflow existed.* This rule first read "`main` → none; `dev` → `-preprod`; **any other ref** → `-canary`" — and a production build never runs on `refs/heads/main`. RQ-BLD-028 has it triggered by the **tag** `cut-deployment` pushes, so its ref is `refs/tags/…` and it would have fallen through to `-canary`: **every production binary would have shipped stamped as a canary build**, in its About box, its `ProductVersion` string and its SBOM alike. Treating a tag as production is sound rather than expedient, because tags are minted by `cut-deployment` on `main` alone (DEC-BLD-017) — a tag *is* the production stream. The case is pinned by a test.
  - *Falling out of that:* a build triggered from the tag derives the same `display` form as the tag's own name, since both come from the same commit. A production workflow can therefore assert `github.ref_name == display` for free, and catch a hand-pushed tag that `cut-deployment` did not create.
- **Derived, never assigned.** The version SHALL be a **pure function of the commit**: no counter, no `github.run_number`, no repository variable, no wall-clock "now". *This is a load-bearing property, not a preference* — the six workflows that build one `dev` commit run independently and must compute the identical string without communicating, which is the same invariant RQ-BLD-013 already depends on. It also makes a re-run of a failed workflow produce the same version rather than a new one.
- **Why not the owner's original "Nth build of the day, across all branches".** That is a mutable counter shared by every branch, and it cannot be satisfied without shared state: GitHub offers no atomic counter, the default `GITHUB_TOKEN` cannot write repository variables, canary builds consume numbers while publishing nothing (so the count is not reconstructible from releases), and a workflow re-run would burn a fresh number. `HHMM` keeps the shape the owner asked for, is globally unique without any state, and orders identically. Owner decision, 2026-08-16, after that trade was put to them.
- **The numeric form is constrained by Windows, not chosen.** `FILEVERSION` is four **16-bit** fields (0–65535). `2026.8.19.1740` fits; the unpunctuated `20260819` the owner first wrote does not, and the stage suffix cannot appear there at all — hence three forms rather than one.
- *Rationale:* owner requirement — a deployment must state a unique version everywhere it can, so a bug report names an artifact unambiguously. **Priority:** Must. **Dependencies:** RQ-BLD-015, RQ-BLD-016, RQ-BLD-019; ADR-BLD-003 (DEC-BLD-014, DEC-BLD-015). **Supersedes:** RQ-BLD-017.
- **Acceptance (Gherkin):** *Given* a commit whose UTC committer time is 2026-08-19 17:40, *When* the version is derived on `dev`, *Then* the three forms are `2026.8.19.1740`, `2026.08.19-1740` and `2026.08.19-1740-preprod`. *Given* the same commit built by all six `dev` workflows, *When* each derives the version independently, *Then* all six produce identical strings. *Given* a workflow that failed and is re-run, *When* it derives the version again, *Then* it is unchanged. *Given* a build on a `feature/*` branch, *When* the About dialog is opened, *Then* it reads `…-canary`. *Given* the derivation, *When* it is searched for `run_number`, a repository variable or a wall-clock date, *Then* there is no match.

### RQ-BLD-021: One archive per platform and configuration

**Category:** Functional. **EARS type: Event-driven.** WHEN a deployment is published, each platform/configuration it covers SHALL be carried by **one archive** containing the application executable (or bundle/AppImage) as its only required part. The archive name SHALL state the version, the operating system, the architecture and the build configuration.
- *Rationale:* owner requirement. `oberheim.syx` is what File > New loads (RQ-GUI-008); a deployment without it produces an application that cannot create a patch. Today no release asset carries it at all — the four workflows upload a bare executable. **Priority:** Must. **Dependencies:** RQ-GUI-008, RQ-BLD-022, RQ-GUI-057; ADR-BLD-004.
- **Amended 2026-08-18 (owner decision, session BLD) — "exactly three things" reduced to one.** `oberheim.syx` and the generated SBOM are now `BinaryData` compiled into the executable (RQ-BLD-014's amendment, ADR-BLD-005) rather than files the archive carries beside it, so the "cannot create a patch" and "no dependency disclosure" failure modes this requirement was written against are no longer reachable by a short-shipped archive — there is nothing left to short-ship. The archive/bundle/AppImage container itself is unchanged (still named for version/os/arch/config, RQ-BLD-023), now holding one item instead of three.
- **Amended 2026-12-30 (RQ-VST-027):** the archive holds two parts, the application and the VST3 plugin.
- **Amended 2026-12-31 (RQ-DOC-003):** and a third one, the user manual in PDF.
- **Acceptance (Gherkin):** *Given* any published deployment, *When* one of its assets is downloaded and expanded, *Then* the executable (or bundle/AppImage) alone is sufficient to start the application, create a patch via File > New, and open its dependency window — no sibling file is required. *Given* a deployment's asset list, *When* the names are read, *Then* each states its version, os, architecture and configuration and no two collide.

### RQ-BLD-022: SBOM generated by the build

**Category:** Functional. **EARS type: Event-driven.** WHEN a deployment is built, its SBOM SHALL be **generated by that build** rather than copied from a file committed to the repository, and its describing package SHALL carry the **full** version form of RQ-BLD-020.
- **RQ-BLD-014 is refined, not replaced.** The format (SPDX 2.3 JSON), the file name, the sibling-of-the-executable location and the "absence is not a build failure" rule all stand unchanged; only the *producer* changes, from a committed artefact to a build step. ADR-ABT-001 (DEC-ABT-002) anticipated exactly this move.
- **The generator must see what the build actually links.** *Noted as a constraint, not a choice of tool:* JUCE arrives through CMake `FetchContent`, which GitHub's dependency graph does not observe — so GitHub's own SPDX export would describe a project that does not include its largest dependency. Whatever generator is chosen SHALL cover the components actually linked into the binary.
- *Rationale:* owner requirement; and a committed SBOM cannot state a version that is only known at build time (RQ-BLD-020). **Priority:** Must. **Dependencies:** RQ-BLD-014, RQ-BLD-020, RQ-GUI-057; ADR-BLD-004, ADR-ABT-001.
- **Acceptance (Gherkin):** *Given* a deployment build, *When* the SBOM is opened, *Then* its describing package version equals the built binary's full version. *Given* the repository, *When* it is searched for a committed SBOM used as a build input, *Then* there is none. *Given* the generated SBOM, *When* its package list is read, *Then* JUCE appears in it. *Given* the application built from that deployment, *When* its dependency window is opened, *Then* it reads the generated file with no code change (RQ-GUI-057 unaffected).
- **Amended 2026-08-18 (owner decision, session BLD) — generation is unchanged, delivery is not.** `configure_file` still produces `xplorer.sbom.spdx.json` from the same template with the same build-known version (nothing in this requirement's generation half changes), but the result is now embedded as `BinaryData` (RQ-BLD-014's amendment, ADR-BLD-005) instead of copied beside the executable. "The application built from that deployment reads the generated file with no code change" now means *the file baked into that specific build* — a later CI step can no longer substitute a different SBOM into an already-built binary, which is the capability this amendment deliberately trades away.

### RQ-BLD-023: One workflow per OS, architecture, configuration and stream

**Category:** Functional. **EARS type: Ubiquitous.** Each deployment workflow SHALL cover exactly one operating system, architecture, build configuration and stream, and its **file name, workflow name and job name SHALL be identical**, formed as `<os>-<arch>-<config>-<stage>`:

```
windows-x64-release-prod      windows-x64-{debug,release}-preprod   windows-x64-{debug,release}-canary
macos-arm64-release-prod      macos-arm64-{debug,release}-preprod   macos-arm64-{debug,release}-canary
linux-x64-release-prod        linux-x64-{debug,release}-preprod     linux-x64-{debug,release}-canary
```

- **The shared logic SHALL live in composite actions**, not be copied into one file per combination. *Reusable workflows (`workflow_call`) are excluded by this requirement's own naming rule*: a called workflow's status check is reported as `<caller> / <called job>`, which is no longer the single string a reviewer can read. Composite actions keep the check name equal to the job name.
- **`linux-headless-release` stays outside this scheme.** It builds no application and deploys nothing — it is the non-UI test job of RQ-BLD-007. Renaming it to fit a deployment nomenclature would state something false about it.
- *Rationale:* extends RQ-BLD-010's property (a status check names its own os/target/configuration without cross-referencing) to a matrix that now also has an architecture and a stream. **Priority:** Must. **Dependencies:** RQ-BLD-019; ADR-BLD-003 (DEC-BLD-016). **Supersedes:** RQ-BLD-010, whose `<os>-<application>-<build>` form has no place for either.
- **Acceptance (Gherkin):** *Given* any deployment workflow, *When* it is read, *Then* its `name:`, its single job key and its file stem are the same `<os>-<arch>-<config>-<stage>` string. *Given* the fifteen deployment workflows (`windows-x64`, `macos-arm64`, `linux-x64`), *When* their build steps are compared, *Then* the shared logic appears once, in composite actions under `.github/actions/`. *Given* a pull request, *When* its checks are listed, *Then* each name states its own os, architecture, configuration and stream. *Given* `linux-headless-release`, *When* it is read, *Then* it keeps its name and carries a note saying why it is outside the scheme.

### RQ-BLD-024: Static debug C runtime for published Windows Debug binaries

**Category:** Functional. **EARS type: Unwanted-behavior.** IF a Windows Debug binary is published in a deployment, THEN it SHALL be linked against the **static** debug C runtime, so that it starts on a machine with no Visual Studio installed.
- *Rationale:* the dynamic debug CRT (`MSVCP140D.dll`, `VCRUNTIME140D.dll`) is **not redistributable** and exists only where Visual Studio is installed. The project sets no runtime-library policy today, so it takes the dynamic default — and `windows-app-debug.yml` already publishes `Xplorer-windows-x64-debug.exe`, meaning the defect is live now and merely unreported. Under RQ-BLD-019 `dev` publishes Debug binaries deliberately, so this stops being incidental. **Priority:** Must. **Dependencies:** RQ-BLD-008, RQ-BLD-019; ADR-BLD-004 (DEC-BLD-020).
- **The policy SHALL be set repository-wide, before JUCE is fetched.** *Not a style point:* `MSVC_RUNTIME_LIBRARY` is a per-target property, so setting it on the application alone while JUCE keeps the dynamic runtime makes the link fail with `LNK2038`. Every target in the build must agree.
- **Acceptance (Gherkin):** *Given* a published Windows Debug binary, *When* it is launched on a machine without Visual Studio, *Then* it starts. *Given* the built executable, *When* its imports are listed, *Then* no `*D.dll` C-runtime module appears. *Given* the CMake tree, *When* the runtime-library policy is read, *Then* it is set once, before JUCE is made available, so application and dependency agree.

### RQ-BLD-025: Linux x64 GUI build packaged as an AppImage

**Category:** Functional. **EARS type: Event-driven.** WHEN a deployment covers Linux, CI SHALL build the **JUCE GUI application for `linux-x64`** and package it as an **AppImage**.
- **This build does not exist today.** CI covers only `linux-headless-release`, which builds the non-UI layers. The GUI build additionally needs X11, Xrandr, Xinerama, Xcursor, Xcomposite, Xext, FreeType, Fontconfig, ALSA and GL development packages. It does **not** need libcurl or WebKit: `JUCE_USE_CURL=0` and `JUCE_WEB_BROWSER=0` are already set.
- **The runner SHALL be the oldest supported Ubuntu image, not `ubuntu-latest`.** A binary linked against a newer glibc will not start on an older distribution, and the failure appears only on the user's machine.
- **AppImage, chosen for the user.** Owner decision, 2026-08-16: "*ce doit être simple pour l'utilisateur — les geeks compileront les sources de toute façon*". A bare ELF would need the same libraries present and correctly versioned on the target.
- *Rationale:* Linux is a supported 64-bit platform for this application and has never had a GUI build. **Priority:** Must. **Dependencies:** RQ-BLD-002, RQ-BLD-021, RQ-BLD-026; ADR-BLD-004 (DEC-BLD-021).
- **Acceptance (Gherkin):** *Given* a deployment build for Linux, *When* it completes, *Then* an AppImage is produced and included in the deployment archive with `oberheim.syx` and the SBOM. *Given* that AppImage on a supported distribution, *When* it is made executable and run, *Then* the application window opens. *Given* the Linux workflows, *When* their runner image is read, *Then* it is pinned, not `ubuntu-latest`.

### RQ-BLD-026: Application icon on every platform

**Category:** Functional. **EARS type: Ubiquitous.** The application SHALL carry an **application icon** on every platform: the Windows executable and its windows, the macOS bundle, and the Linux AppImage and its desktop entry.
- **The icon already exists in this repository** and SHALL be reused rather than redrawn: `xdata/IconeXplorer/Hazard_256.png` and its smaller siblings. JUCE generates the Windows `.ico` and the macOS `.icns` from these PNGs itself, so `Xplorer.ico` is not a build input and remains the archived original.
- **This is a prerequisite of RQ-BLD-025, not an embellishment.** An AppImage requires a `.desktop` entry and an icon; the application currently declares neither `ICON_BIG` nor `ICON_SMALL` and has no icon asset at all — which is also why its executable and its main window show the platform's generic icon.
- **ADR-GUI-001's "no binary asset" rule does not apply here.** That decision governs *control-surface* icons, painted every frame by `juce::Path`. An application icon is OS chrome consumed by the shell, the same category as the `about.jpg` and `menu_*.png` already kept verbatim from the reference.
- *Rationale:* owner instruction, 2026-08-16, on being asked how the AppImage should be iconified. **Priority:** Must. **Dependencies:** RQ-BLD-025, RQ-GUI-070; ADR-BLD-004 (DEC-BLD-023), ADR-GUI-001 (referenced, not amended).
- **Acceptance (Gherkin):** *Given* the built Windows executable, *When* it is viewed in Explorer, *Then* it shows the Xplorer icon and not the generic one. *Given* the macOS bundle, *When* it is viewed in Finder, *Then* it shows the same icon. *Given* the AppImage, *When* it is placed in a desktop environment, *Then* its entry shows the same icon. *Given* the repository, *When* it is searched for a second copy of the icon artwork, *Then* there is none.

### RQ-BLD-027: First-launch notice in the release notes

**Category:** Functional. **EARS type: Event-driven.** WHEN a deployment is published — from `main` or from `dev` alike — its release notes SHALL carry a **concise first-launch notice covering Windows, macOS and Linux**, stating that the binaries are unsigned and giving the one action each operating system requires of the user.
- **The binaries will not be signed.** Owner decision, 2026-08-16: an Apple Developer ID costs 99 USD/year and is the only way to satisfy Gatekeeper; the owner declines to fund it for an AGPL project. Windows code-signing certificates are a comparable recurring cost with the same conclusion. The notice is the accepted mitigation, recorded rather than left to the user to discover.
- **The notice SHALL be generated with the deployment**, from one source shared by both streams, not written by hand per release.
- *Rationale:* without it every platform silently blocks the download — SmartScreen on Windows, Gatekeeper quarantine on macOS, and a non-executable file on Linux — and each looks to a user like a broken build. **Priority:** Must. **Dependencies:** RQ-BLD-019, RQ-BLD-021, RQ-BLD-025; ADR-BLD-004 (DEC-BLD-022).
- **Acceptance (Gherkin):** *Given* any published deployment, *When* its notes are read, *Then* they state that the binaries are unsigned and give one instruction each for Windows, macOS and Linux. *Given* the macOS instruction, *When* it is read, *Then* it names the System Settings route and does not tell the user to right-click → Open, which macOS 15 removed. *Given* the Linux instruction, *When* it is read, *Then* it covers both the executable bit and the FUSE-less fallback. *Given* two deployments from different streams, *When* their notices are compared, *Then* they are identical and generated from one source.

### RQ-BLD-028: Production deployment cut by a manual action on `main`

**Category:** Functional. **EARS type: Event-driven.** WHEN a production deployment is wanted, it SHALL be cut by an **explicit manual action on `main`** which derives the version (RQ-BLD-020), pushes it as a tag, and thereby triggers the three production workflows (`windows-x64`, `macos-arm64`, `linux-x64`); a push to `main` on its own SHALL NOT publish a deployment.
- **The version SHALL NOT be typed by a human.** *This is what makes a tag trigger possible at all:* the version is a function of the commit, so it cannot be known before the commit exists, and a hand-written tag could disagree with what the binaries report. Having CI compute and push it removes the disagreement instead of checking for it — which is why RQ-BLD-018's tag-versus-declaration check is superseded rather than carried over.
- **The production notes SHALL name the pre-production build being promoted.** The merge into `main` is a new commit, so a production deployment carries a different version from the `dev` pre-release that was actually tested. That is inherent to rebuilding on `main` (which RQ-BLD-019 requires) and is accepted; naming the promoted build in the notes is what keeps the chain readable.
- *Rationale:* owner choice, 2026-08-16, between "every push to `main` deploys" and a human gate. **Priority:** Must. **Dependencies:** RQ-BLD-019, RQ-BLD-020, RQ-BLD-023; ADR-BLD-003 (DEC-BLD-017). **Supersedes:** RQ-BLD-018.
- **Acceptance (Gherkin):** *Given* a push to `main` with no tag, *When* its workflows complete, *Then* no deployment was published. *Given* the cut action run on `main`, *When* it completes, *Then* a tag equal to the display version exists and every production workflow has run. *Given* the resulting release, *When* it is viewed, *Then* it is not a pre-release, holds the Latest badge, and its notes name the `dev` pre-release it promotes. *Given* the cut action, *When* its inputs are read, *Then* none of them is a version string.

### RQ-BLD-029: Unused JUCE audio codecs disabled

**Category:** Functional. **EARS type: Ubiquitous.** The build SHALL disable JUCE's FLAC, Ogg-Vorbis and Windows Media audio-codec support (`JUCE_USE_FLAC=0`, `JUCE_USE_OGGVORBIS=0`, `JUCE_USE_WINDOWS_MEDIA_FORMAT=0`), following the same pattern as the existing `JUCE_USE_CURL=0`/`JUCE_WEB_BROWSER=0`.
- **The application performs no audio file I/O.** It is a MIDI SysEx editor: confirmed by a full-codebase search finding no use of `AudioFormatManager`, `AudioFormatReader` or any codec class, anywhere. The three codecs these flags gate are vendored third-party libraries `juce_audio_formats` compiles in by default, unused and unreachable from any code path.
- **Verified independent of MIDI.** MIDI ports (`JuceMidiBackend`) go through `juce_audio_devices`' own `JUCE_USE_WINRT_MIDI` flag — a different flag in a different module, confirmed by reading JUCE's module headers directly rather than assumed. This requirement's three flags touch only `juce_audio_formats`.
- **JUCE's plugin-hosting flags (`JUCE_PLUGINHOST_VST/VST3/AU/LADSPA/LV2/ARA`) already default to off** and need no explicit setting; confirmed by reading `juce_audio_processors.h` before deciding this requirement's scope, so it names only the flags that actually change behaviour.
- *Rationale:* owner request, 2026-08-17 — reduce compiled surface for functionality the application never exercises, once the JUCE module/flag inventory was actually read rather than guessed at. **Priority:** Could. **Dependencies:** RQ-BLD-002; ADR-BLD-004 (DEC-BLD-025).
- **Acceptance (Gherkin):** *Given* the `XplorerApp` CMake target, *When* its compile definitions are read, *Then* `JUCE_USE_FLAC=0`, `JUCE_USE_OGGVORBIS=0` and `JUCE_USE_WINDOWS_MEDIA_FORMAT=0` are present. *Given* the codebase, *When* it is searched for `AudioFormatManager`, `AudioFormatReader` or any `*AudioFormat` codec class, *Then* there is no match outside JUCE's own sources. *Given* the built application, *When* a MIDI input or output port is opened, *Then* it still works — these flags never touch `JUCE_USE_WINRT_MIDI` or any other `juce_audio_devices` symbol.

### RQ-BLD-030: Signed build-provenance attestation

**Category:** Non-Functional. **NFR Type:** Security. **EARS type: Event-driven.** WHEN a production or pre-production archive is published, CI SHALL attach a **signed build-provenance attestation** binding that exact archive to the workflow run and commit that produced it.
- **Complements DEC-BLD-022, does not replace it.** The binaries carry no code-signing certificate — an Apple Developer ID and a Windows certificate are both recurring costs the owner declined for an AGPL project — so SmartScreen and Gatekeeper keep showing their warning regardless of this requirement. What an attestation adds is a **free, verifiable** answer to a different question: *did this specific file really come from this repository's CI, unmodified* — checkable with `gh attestation verify <file> --owner xplorer2716`.
- **Canary is excluded.** It publishes no deployment (RQ-BLD-019) — nothing durable exists for an attestation to be worth attaching to.
- *Rationale:* owner request, 2026-08-17, after being shown what `actions/attest-build-provenance` does — free supply-chain integrity signal, no certificate required. **Priority:** Could. **Dependencies:** RQ-BLD-019, RQ-BLD-021; ADR-BLD-004 (DEC-BLD-026, DEC-BLD-022).
- **Acceptance (Gherkin):** *Given* a production or pre-production workflow, *When* its permissions are read, *Then* `id-token: write` and `attestations: write` are present alongside `contents: write`. *Given* a completed production or pre-production run, *When* its published archive is checked, *Then* `gh attestation verify` against it succeeds and names this repository and commit. *Given* a canary workflow, *When* its permissions and steps are read, *Then* neither the extra permissions nor an attestation step are present. *Given* a pull request build against `dev`, *When* it completes, *Then* no attestation was generated — it never reaches the `push`-only step.

### RQ-BLD-031: Compiler parallelism bounded to the runner's cores

**Category:** Non-Functional. **NFR Type:** Reliability. **EARS type: Ubiquitous.** The `Build the Xplorer application` composite action SHALL bound its compiler parallelism to the runner's own core count, never launching the build with unlimited parallel jobs.
- **Defect closed 2026-08-18 (owner report, session GUI, TASK-BLD-014).** The step ran `cmake --build ... -j` with no number — on the Unix Makefiles generator, a bare `-j` means unlimited parallel jobs, not "one per core". A Debug JUCE build (full symbols, no optimization) is heavy enough per translation unit that once the tree had enough targets to launch several dozen compiles within the same couple of seconds, a `linux-x64-debug` run OOM-killed `cc1plus` outright (`c++: fatal error: Killed signal terminated program cc1plus`) on a 2-core/7GB GitHub-hosted runner, after ~5 minutes of memory thrashing. Release builds and the other two operating systems happened not to trip it — Release's lighter per-TU footprint, and Windows/macOS's different toolchains/build-parallelism behaviour — but nothing about the failure was Linux- or Debug-specific in principle, so the fix is unconditional across all three.
- **Metric:** the build step's own job-count argument, read from the workflow log, is a finite number derived from the runner's core count — never a bare `-j`.
- **Measurement Method:** read the `Build` step's `run:` script in `.github/actions/build-app/action.yml`.
- *Rationale:* an unbounded build is a latent failure waiting for the tree to grow past whatever headroom the runner happened to have — as this session's own added test files did. **Priority:** Must. **Dependencies:** None.
- **Acceptance (Gherkin):** *Given* the `Build` step, *When* its script is read, *Then* the job count passed to `-j` is computed from the runner's detected core count (`getconf _NPROCESSORS_ONLN`, with `nproc`/`sysctl -n hw.ncpu`/a fixed default as portable fallbacks), never passed bare. *Given* a `linux-x64-debug` canary or pre-production run after this fix, *When* it completes, *Then* it does not fail with a `cc1plus` kill.

### RQ-BLD-032: Launch screenshot from the macOS Debug canary

*(specified 2026-09-12, session BLD — architecture: ADR-BLD-006)* — **Category:** Non-Functional. **NFR Type:** Reliability. **EARS type: Event-driven.** WHEN the `macos-arm64-debug-canary` workflow builds the application, CI SHALL launch the built `Xplorer.app`, capture a screenshot of it running, and upload that screenshot as a downloadable workflow artifact — failing the job if the process is no longer running by the time the screenshot is captured.
- **Scope is deliberately the macOS Debug canary combination only.** A link-clean build is not proof the app actually launches — a missing framework, a bad `Info.plist` or a startup crash would otherwise surface only on the owner's own Mac, exactly the gap ADR-BLD-002 already closed once for compile errors and font metrics. macOS canary is where this owner iterates fastest and where no interactive access exists to check by hand, unlike a local Windows/Linux dev machine. Extending the same check to every other platform/stream combination is explicitly out of scope — not requested, and Windows/Linux CI runners cannot open a real on-screen window to photograph in the first place.
- **Metric:** the workflow run's own artifact list carries a screenshot PNG named for the build's version; a run whose app crashed before capture is red, not green with a missing or blank image.
- **Measurement Method:** inspect a `macos-arm64-debug-canary` run's artifacts and job log.
- *Rationale:* owner request, 2026-09-12 — catch a macOS build that compiles but does not run, at the earliest and most frequent CI signal, with no code-signing or interactive-access workaround needed (`macos-latest` carries a real window server). **Priority:** Should. **Dependencies:** RQ-BLD-011, RQ-BLD-012; ADR-BLD-002, ADR-BLD-006 (DEC-BLD-029, DEC-BLD-030).
- **Acceptance (Gherkin):** *Given* a push to a `feature/*` branch touching `juce/**`, *When* `macos-arm64-debug-canary` runs, *Then* it launches the built `Xplorer.app`, captures a screenshot, and uploads it as an artifact named for that build's version. *Given* the app crashes immediately after launch, *When* the screenshot step runs, *Then* the job fails instead of silently uploading a placeholder. *Given* any other workflow (`macos-arm64-release-canary`, any `preprod`/`prod` stream, or any Windows/Linux workflow), *When* it is read, *Then* it carries no screenshot step.

### RQ-BLD-033: Explicit UTF-8 encoding in the workflow generator

*(specified 2026-09-12, session BLD, TASK-BLD-020 — defect found while delivering RQ-BLD-032)* — **Category:** Non-Functional. **NFR Type:** Portability. **EARS type: Ubiquitous.** `juce/tools/generate_workflows.py` SHALL read and write the generated workflow files using an explicitly declared UTF-8 encoding, never the platform's own default text encoding.
- **Defect found 2026-09-12 (session BLD), regenerating workflows for RQ-BLD-032 on `session.platform = windows`.** `main()`'s `target.read_text()` and `target.write_text(body)` passed no `encoding=`. Python's default text encoding is the locale's own codepage — `cp1252` on this session's machine, not UTF-8 — so both calls silently mis-decode/mis-encode the generated header's non-ASCII em dash characters. Effect verified directly: `--check` reported all 15 generated files stale immediately after a run with no matrix change (confirmed byte-identical to the generator's own UTF-8-encoded output before the fix), and an actual (non-`--check`) run would have written those characters back corrupted rather than merely mis-reported them.
- **Metric:** `generate_workflows.py --check`, run immediately after a plain `generate_workflows.py` with no matrix change, reports zero stale files.
- **Measurement Method:** run `python juce/tools/generate_workflows.py` then `python juce/tools/generate_workflows.py --check` back to back on `session.platform = windows`; compare against the same pair on a UTF-8-locale shell.
- *Rationale:* RQ-BLD-023's own guarantee — the matrix is the single source of truth for all fifteen files — depends on `--check` being trustworthy regardless of which OS a contributor runs it from; a platform-dependent false "stale" (or a silent corruption on write) undermines that on Windows specifically. **Priority:** Must. **Dependencies:** RQ-BLD-023.
- **Acceptance (Gherkin):** *Given* `session.platform = windows` (locale codepage not UTF-8), *When* `generate_workflows.py --check` is run immediately after a plain `generate_workflows.py`, *Then* it reports all workflows up to date. *Given* the same two commands run from a UTF-8-locale shell, *When* their results are compared, *Then* they agree — the reported staleness does not depend on the platform.

### RQ-BLD-034: Cancellation of outdated checks

**Category:** Functional. **EARS type: Event-driven.** WHEN a new commit is pushed to a branch, the check workflows still running for this branch SHALL be cancelled.
- **Exception:** a workflow that publishes (push on `dev`, production tag) is never cancelled.
- *Rationale:* each push starts up to 12 builds, and those of the previous commit are of no more use (owner, 2027-01-01). **Priority:** Should. **Dependencies:** RQ-BLD-019, RQ-BLD-023; ADR-BLD-003.
- **Acceptance (Gherkin):** *Given* builds of a branch in progress, *When* a new commit is pushed, *Then* they are cancelled and only those of the new commit go on. *Given* a pull request to `dev`, *When* it receives a new commit, *Then* its checks in progress are cancelled. *Given* a publication in progress on `dev`, *When* another push reaches `dev`, *Then* both publications go to their end.

---

## Superseded — historical index

These five described the single-branch `alpha-*` pipeline that the two-branch delivery model
replaced (RQ-BLD-019..RQ-BLD-028; ADR-BLD-003, ADR-BLD-004). Their full text was deliberately kept
in place *while the replacement was being built* — it was the reference a reviewer compared the new
model against — and pruned to this index once the model had published real deployments
(TASK-BLD-011, owner sign-off 2026-08-16).

**They keep their IDs on purpose.** Eight artefacts still cite them, and an ID that resolves to a
one-line redirect is a working reference; an ID deleted outright is a dangling one. The full
original text is in git history.

### RQ-BLD-009: Alpha pre-release published from `main`
- **Status**: Retired
- **Replaced by**: RQ-BLD-019, RQ-BLD-027
- **Why it went, and what survived it**: Its whole subject was "`main` publishes an alpha pre-release". Under the two-branch model `main` publishes **production** and `dev` carries the pre-release stream. *Survives:* a preview build must be continuously available and impossible to mistake for production.

### RQ-BLD-010: Workflow naming `<os>-<application>-<build>`
- **Status**: Retired
- **Replaced by**: RQ-BLD-023
- **Why it went, and what survived it**: Its form `<os>-<application>-<build>` has no place for the architecture or the deployment stream. *Survives, verbatim:* file name = workflow name = job name, one build configuration each, so a pull-request check names itself without cross-referencing — now `<os>-<arch>-<config>-<stage>`.

### RQ-BLD-013: Shared alpha pre-release per commit
- **Status**: Retired
- **Replaced by**: RQ-BLD-019, RQ-BLD-020, RQ-BLD-021
- **Why it went, and what survived it**: One shared alpha pre-release per commit carrying four bare binaries; the asset shape is now an archive holding executable + `oberheim.syx` + SBOM. *Survives, load-bearing:* the tag is a function of the **commit alone** — never a per-workflow counter — and publication is **idempotent**, which is what lets fifteen independent workflows converge on one release.

### RQ-BLD-017: Alpha tag with version and timestamp
- **Status**: Retired
- **Replaced by**: RQ-BLD-020
- **Why it went, and what survived it**: It tagged the alpha stream `vX.Y.Z-alpha-<timestamp>`, and that stream no longer exists. Never implemented. *Survives:* a workflow may never tag a binary with a version the binary does not itself report — which RQ-BLD-020 gets for free, both forms coming from one derivation.

### RQ-BLD-018: Production release from a hand-pushed tag
- **Status**: Retired
- **Replaced by**: RQ-BLD-028
- **Why it went, and what survived it**: A hand-pushed `vX.Y.Z` tag triggering production, checked against a declared literal. That check is **impossible** under a commit-derived version: the version cannot be typed before the commit it is derived from exists. RQ-BLD-028 has CI compute and push the tag, removing the possibility of disagreement rather than detecting it afterwards. Never implemented.
