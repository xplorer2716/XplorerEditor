#!/usr/bin/env python3
"""Generate the deployment workflows under .github/workflows/.

RQ-BLD-023 requires one workflow per operating system / architecture /
configuration / stream, with the file name, the workflow name and the job key
all equal, so a pull-request status check names all four without
cross-referencing. That is a good property and it costs ten near-identical
files, which is ten copies of one procedure waiting to drift apart.

So the files are GENERATED, exactly as DesignTokens.hpp is generated from
design-tokens.yaml and GeneratedControlTable.inc from the control table: the
matrix below is the source of truth, the .yml files are output, and each one
says so in its own header. The alternative mechanisms that would have removed
the duplication in GitHub's own terms were both rejected by RQ-BLD-023 — a
reusable workflow reports its check as `<caller> / <job>`, and a matrix reports
`<workflow> / build (windows, release)`; neither is the single self-describing
string the rule exists to produce.

Everything a workflow actually DOES lives in .github/actions/. What is generated
here is only a name, a trigger and a call sequence.

Usage:
    python3 juce/tools/generate_workflows.py           # write
    python3 juce/tools/generate_workflows.py --check   # fail if out of date
"""
import argparse
import pathlib
import sys

HERE = pathlib.Path(__file__).resolve().parent
WORKFLOWS = HERE.parent.parent / ".github" / "workflows"

# --- the matrix ------------------------------------------------------------
# Adding a tuple here is the whole cost of a new platform: TASK-BLD-006 added
# linux/x64 and changed nothing else in this file.
#
# The runner images are PINNED, and linux's pin is load-bearing rather than
# tidy: glibc is backward- but not forward-compatible, so a binary linked on a
# newer image refuses to start on an older distribution -- on the user's
# machine, where no CI run is watching. `ubuntu-latest` would move that failure
# out of the pipeline. [RQ-BLD-025, ADR-BLD-004 (DEC-BLD-021)]
PLATFORMS = [
    ("windows", "x64", "windows-2022"),
    ("macos", "arm64", "macos-latest"),
    ("linux", "x64", "ubuntu-22.04"),
]

STREAMS = {
    # stage -> (configurations, permission, human name)
    "prod": (("release",), "write", "production"),
    "preprod": (("debug", "release"), "write", "pre-production"),
    "canary": (("debug", "release"), "read", "canary"),
}

GENERATED_HEADER = """# =====================================================================
# GENERATED FILE — DO NOT EDIT BY HAND.
# Source of truth : juce/tools/generate_workflows.py
# Regenerate with : python3 juce/tools/generate_workflows.py
# =====================================================================
#
# {name}
#
# One operating system, one architecture, one build configuration, one
# deployment stream — and the file name, the workflow name and the job key are
# the same string, so a pull-request check states all four without
# cross-referencing. [RQ-BLD-019, RQ-BLD-023, ADR-BLD-003 (DEC-BLD-016)]
#
# Every step delegates to a composite action under .github/actions/. That is
# what keeps one-file-per-combination affordable: the procedure exists once.
"""


def paths_filter(name: str) -> str:
    return ("    paths:\n"
            "      - 'juce/**'\n"
            # The manual is delivered, with the pictures it shows. [RQ-DOC-003]
            "      - 'docs/manual/**'\n"
            "      - 'docs/assets/**'\n"
            f"      - '.github/workflows/{name}.yml'\n"
            "      - '.github/actions/**'\n")


def triggers_for(stage: str, name: str) -> str:
    if stage == "prod":
        # Production is reached through the tag cut-deployment pushes, never
        # through a push to main: RQ-BLD-028 puts a deliberate human act between
        # a merge and a public release.
        return ("  push:\n"
                "    tags:\n"
                "      - '[0-9][0-9][0-9][0-9].[0-9][0-9].[0-9][0-9]-[0-9][0-9][0-9][0-9]'\n")
    if stage == "preprod":
        # Both a push that lands on dev and a pull request that targets it
        # build dev's pre-production configuration; only the push publishes
        # (see PUBLISH's own event_name guard). branches: on pull_request
        # matches the PR's base branch, so this excludes PRs merging INTO
        # something else that happen to touch dev as their head.
        # [RQ-BLD-019, ADR-BLD-003 (DEC-BLD-024)]
        return ("  push:\n    branches: [dev]\n" + paths_filter(name)
                + "  pull_request:\n    branches: [dev]\n" + paths_filter(name))
    # Canary triggers on push alone, restricted to anything that is not main
    # or dev: a feature branch gets fast, unconditional feedback on every push,
    # with no need to open a pull request first. Excluding main/dev keeps it
    # from overlapping preprod's own push trigger on dev.
    # [RQ-BLD-019, ADR-BLD-003 (DEC-BLD-024)]
    return "  push:\n    branches-ignore: [main, dev]\n" + paths_filter(name)


# A newer commit makes the checks in progress useless. Each push on dev publishes,
# so it has a group of its own; production has no rule. [RQ-BLD-034]
CONCURRENCY = {
    "canary": """
# A newer push cancels the build of the previous one. [RQ-BLD-034]
concurrency:
  group: ${{ github.workflow }}-${{ github.ref }}
  cancel-in-progress: true
""",
    "preprod": """
# A newer commit cancels the check of a pull request, never a publication.
# [RQ-BLD-034]
concurrency:
  group: ${{ github.workflow }}-${{ github.event_name == 'push' && github.sha || github.ref }}
  cancel-in-progress: ${{ github.event_name == 'pull_request' }}
""",
    "prod": "",
}

CHECKOUT = """
    steps:
      # fetch-depth 0, not the default 1: the deployment notes list the commits
      # since the previous deployment of this stream, and the previous one is
      # found among the tags. A shallow checkout yields notes claiming every
      # commit is new. (The version derivation itself needs only HEAD.)
      - uses: actions/checkout@v4
        with:
          fetch-depth: 0

      - id: version
        uses: ./.github/actions/resolve-version

      # Before the build, which is much longer: a manual that cannot be made
      # stops the run at once. [RQ-DOC-003, ADR-DOC-001 (DEC-DOC-003)]
      - id: manual
        uses: ./.github/actions/make-manual
        with:
          version-display: ${{{{ steps.version.outputs.display }}}}
          version-full: ${{{{ steps.version.outputs.full }}}}

      - id: build
        uses: ./.github/actions/build-app
        with:
          os: {os}
          config: {config}
          version-numeric: ${{{{ steps.version.outputs.numeric }}}}
          version-full: ${{{{ steps.version.outputs.full }}}}
          version-timestamp: ${{{{ steps.version.outputs.timestamp }}}}

      - name: Put the manual beside the products
        shell: bash
        env:
          MANUAL: ${{{{ steps.manual.outputs.manual }}}}
          PRODUCTS_DIR: ${{{{ steps.build.outputs.products-dir }}}}
        run: cp "$MANUAL" "$PRODUCTS_DIR/"
"""

TAG_GUARD = """
      # The tag is minted by cut-deployment from this same commit, so the two
      # agree by construction. Checking says so out loud, and catches a tag
      # pushed by hand — the one way they could diverge.
      - name: The tag must be this commit's own version
        shell: bash
        run: |
          if [ "${{{{ github.ref_name }}}}" != "${{{{ steps.version.outputs.display }}}}" ]; then
            echo "::error::tag ${{{{ github.ref_name }}}} is not this commit's version ${{{{ steps.version.outputs.display }}}} — pushed by hand instead of by cut-deployment?"
            exit 1
          fi
"""

PUBLISH = """
      # Runs on push only. For prod the only trigger IS a tag push, so this
      # never excludes anything there; for preprod it is what keeps a pull
      # request that targets dev from publishing a pre-release before the
      # merge actually lands. [RQ-BLD-019, ADR-BLD-003 (DEC-BLD-024)]
      - id: package
        if: github.event_name == 'push'
        uses: ./.github/actions/package-deployment
        with:
          products-dir: ${{{{ steps.build.outputs.products-dir }}}}
          version: ${{{{ steps.version.outputs.display }}}}
          os: {os}
          arch: {arch}
          config: {config}

      # Signed, keyless (Sigstore/OIDC) proof that this exact archive was built
      # by this exact workflow run from this exact commit — free, and it does
      # not need a paid code-signing certificate. It complements DEC-BLD-022's
      # unsigned-binaries notice rather than replacing what that notice is for:
      # SmartScreen/Gatekeeper still show their warning either way, but
      # `gh attestation verify` now has something to check.
      # [RQ-BLD-030, ADR-BLD-004 (DEC-BLD-026)]
      - if: github.event_name == 'push'
        uses: actions/attest-build-provenance@v2
        with:
          subject-path: ${{{{ steps.package.outputs.archive }}}}

      - uses: ./.github/actions/publish-deployment
        if: github.event_name == 'push'
        with:
          archive: ${{{{ steps.package.outputs.archive }}}}
          archive-name: ${{{{ steps.package.outputs.archive-name }}}}
{manual_input}          version-display: ${{{{ steps.version.outputs.display }}}}
          version-full: ${{{{ steps.version.outputs.full }}}}
          stage: ${{{{ steps.version.outputs.stage }}}}
          token: ${{{{ secrets.GITHUB_TOKEN }}}}
"""

# One workflow only adds the manual alone to the release, so that the same name
# is written once. [RQ-DOC-003, ADR-DOC-001 (DEC-DOC-003)]
MANUAL_INPUT = "          manual: ${{ steps.manual.outputs.manual }}\n"

CANARY_UPLOAD = """
      # Canary builds publish NO deployment (RQ-BLD-019). The binary stays
      # downloadable from this run's own artifacts, and reports "-canary" in
      # Help → About, so a copy that escapes onto a test machine says so itself.
      - uses: actions/upload-artifact@v4
        with:
          name: Xplorer-${{{{ steps.version.outputs.full }}}}-{os}-{arch}-{config}
          path: ${{{{ steps.build.outputs.products-dir }}}}
          if-no-files-found: error
"""

MACOS_DEBUG_CANARY_SCREENSHOT = """
      # A link-clean build is not proof the app opens a window -- a missing
      # framework, a bad Info.plist or a startup crash would otherwise only
      # surface once the owner downloaded and ran this artefact by hand.
      # macOS Debug canary is where a feature branch gets its fastest,
      # least-supervised feedback (RQ-BLD-019), so this launches the built
      # app directly on the runner's own window server and photographs it.
      # Scoped to this one combination only: Windows/Linux runners have no
      # comparable on-screen window, and this was not requested for the
      # other macOS streams. [RQ-BLD-032, ADR-BLD-006 (DEC-BLD-029,
      # DEC-BLD-030)]
      - id: screenshot
        uses: ./.github/actions/screenshot-macos-app
        with:
          artefact-dir: ${{{{ steps.build.outputs.artefact-dir }}}}

      - uses: actions/upload-artifact@v4
        with:
          name: Xplorer-${{{{ steps.version.outputs.full }}}}-macos-arm64-debug-screenshot
          path: ${{{{ steps.screenshot.outputs.screenshot-path }}}}
          if-no-files-found: error
"""

PREPROD_PR_UPLOAD = """
      # A pull request targeting dev verifies the merge result before it lands:
      # build and test, but PUBLISH's own guard keeps it from publishing, so an
      # unmerged PR never produces a pre-release. Its version stage is
      # "-canary" (resolve-version.sh's pull_request rule, DEC-BLD-020) — this
      # exact commit was never merged into dev, and the label says so.
      - if: github.event_name == 'pull_request'
        uses: actions/upload-artifact@v4
        with:
          name: Xplorer-${{{{ steps.version.outputs.full }}}}-{os}-{arch}-{config}
          path: ${{{{ steps.build.outputs.products-dir }}}}
          if-no-files-found: error
"""


def workflow(os_name: str, arch: str, runner: str, config: str, stage: str) -> tuple[str, str]:
    name = f"{os_name}-{arch}-{config}-{stage}"
    _, permission, human = STREAMS[stage]
    tail = {"prod": TAG_GUARD + PUBLISH, "preprod": PUBLISH + PREPROD_PR_UPLOAD, "canary": CANARY_UPLOAD}[stage]
    # Launch-and-screenshot smoke test, macOS Debug canary only.
    # [RQ-BLD-032, ADR-BLD-006 (DEC-BLD-029)]
    if stage == "canary" and os_name == "macos" and config == "debug":
        tail += MACOS_DEBUG_CANARY_SCREENSHOT
    # id-token/attestations are what actions/attest-build-provenance needs to
    # mint its OIDC token and store the result; only the streams that reach
    # PUBLISH (prod, preprod) call it, so canary carries neither permission.
    # [RQ-BLD-030, ADR-BLD-004 (DEC-BLD-026)]
    permissions = f"  contents: {permission}\n"
    if stage != "canary":
        permissions += "  id-token: write\n  attestations: write\n"
    body = (
        GENERATED_HEADER.format(name=name)
        + f"name: {name}\n\non:\n{triggers_for(stage, name)}\npermissions:\n"
          f"{permissions}{CONCURRENCY[stage]}\njobs:\n  {name}:\n"
          f"    name: {os_name} {arch} {config.capitalize()} ({human})\n"
          f"    runs-on: {runner}\n"
        + CHECKOUT.format(os=os_name, config=config)
        + tail.format(os=os_name, arch=arch, config=config,
                      manual_input=MANUAL_INPUT if (os_name, config) == ("linux", "release") else "")
    )
    return name, body


def generate() -> dict[str, str]:
    out = {}
    for os_name, arch, runner in PLATFORMS:
        for stage, (configs, _, _) in STREAMS.items():
            for config in configs:
                name, body = workflow(os_name, arch, runner, config, stage)
                out[f"{name}.yml"] = body
    return out


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--check", action="store_true",
                        help="fail if any generated workflow is missing or out of date")
    args = parser.parse_args()

    stale = []
    for filename, body in generate().items():
        target = WORKFLOWS / filename
        if args.check:
            # encoding="utf-8" is not optional here: the header below carries
            # an em dash, and the platform default text encoding is not UTF-8
            # on every OS (cp1252 on a Windows session, RQ-BLD-033) -- without
            # it this comparison mis-decodes and reports every file stale.
            if not target.exists() or target.read_text(encoding="utf-8") != body:
                stale.append(filename)
        else:
            # newline="\n" stops write_text from translating "\n" to the
            # platform's own line separator -- without it, a Windows run
            # rewrites all fifteen files to CRLF, whereas the committed
            # files (and a Linux/macOS run) are LF. [RQ-BLD-033]
            target.write_text(body, encoding="utf-8", newline="\n")

    if args.check:
        if stale:
            print("Out of date — run python3 juce/tools/generate_workflows.py:", file=sys.stderr)
            for name in stale:
                print(f"  {name}", file=sys.stderr)
            return 1
        print(f"{len(generate())} generated workflows are up to date")
        return 0

    print(f"Wrote {len(generate())} workflows to {WORKFLOWS}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
