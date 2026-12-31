#!/usr/bin/env bash
# Puts the application, the VST3 plugin and the user manual of one build in one archive.
# [RQ-BLD-021, RQ-VST-027, RQ-DOC-003, ADR-BLD-004 (DEC-BLD-018), ADR-VST-001 (DEC-VST-002)]
#
# Reads: PRODUCTS_DIR, output of build-app; VERSION; OS; ARCH; CONFIG; ICON and
# APPIMAGETOOL, on Linux; RUNNER_TEMP and GITHUB_OUTPUT, given by GitHub.
set -euo pipefail

name="Xplorer-${VERSION}-${OS}-${ARCH}-${CONFIG}.zip"
out="${RUNNER_TEMP}/${name}"

# Fail loudly on a missing part rather than shipping an archive that is
# quietly empty.
require() {
  [ -e "$1" ] || { echo "::error::deployment part missing: $1"; exit 1; }
}

staging="${RUNNER_TEMP}/deployment"
rm -rf "${staging}" "${out}"
mkdir -p "${staging}"
require "${PRODUCTS_DIR}/Xplorer.vst3"
manual="${PRODUCTS_DIR}/Xplorer-${VERSION}-User-Manual.pdf"
require "${manual}"
cp "${manual}" "${staging}/"

case "$OS" in
  macos)
    # ditto, not zip: the archiver of macOS keeps the bundles as they were
    # built. Without the extended attributes, which would add a folder.
    # [ADR-BLD-002]
    require "${PRODUCTS_DIR}/Xplorer.app"
    ditto "${PRODUCTS_DIR}/Xplorer.app" "${staging}/Xplorer.app"
    ditto "${PRODUCTS_DIR}/Xplorer.vst3" "${staging}/Xplorer.vst3"
    ditto -c -k --norsrc --noextattr "${staging}" "${out}"
    ;;
  windows)
    require "${PRODUCTS_DIR}/Xplorer.exe"
    # Copied by name: a build tree also holds .pdb and object files.
    cp "${PRODUCTS_DIR}/Xplorer.exe" "${staging}/"
    cp -R "${PRODUCTS_DIR}/Xplorer.vst3" "${staging}/"
    # CMake, not zip: Git Bash on the runner ships neither zip nor unzip, and
    # CMake is on every computer that builds.
    (cd "${staging}" && cmake -E tar cf "${out}" --format=zip -- *)
    ;;
  linux)
    # The AppImage is the application. It no longer needs oberheim.syx
    # or the SBOM copied into AppDir/usr/bin: both are compiled into the
    # Xplorer binary itself as BinaryData, so the executable is
    # self-contained wherever it runs from, mounted squashfs included.
    # [RQ-BLD-021, RQ-BLD-025, ADR-BLD-005]
    require "${PRODUCTS_DIR}/Xplorer"
    require "${ICON}"

    appdir="${RUNNER_TEMP}/Xplorer.AppDir"
    rm -rf "${appdir}"
    mkdir -p "${appdir}/usr/bin"
    cp "${PRODUCTS_DIR}/Xplorer" "${appdir}/usr/bin/"
    chmod +x "${appdir}/usr/bin/Xplorer"

    # The icon is the one RQ-BLD-026 already gave the Windows executable
    # and the macOS bundle -- reused in place, never a second copy. It
    # is needed twice: at the AppDir root, which is what appimagetool
    # reads, and in hicolor/, which is where a desktop environment looks
    # once the AppImage is integrated. [RQ-BLD-026]
    hicolor="${appdir}/usr/share/icons/hicolor/256x256/apps"
    mkdir -p "${hicolor}"
    cp "${ICON}" "${hicolor}/xplorer.png"
    cp "${ICON}" "${appdir}/xplorer.png"

    # Exec is the bare name: AppRun puts usr/bin on PATH. Icon carries
    # no extension, per the Desktop Entry Specification.
    cat > "${appdir}/xplorer.desktop" <<'DESKTOP'
[Desktop Entry]
Type=Application
Name=Xplorer
Comment=Realtime editor for the Oberheim Xpander and Matrix-12
Exec=Xplorer
Icon=xplorer
Categories=AudioVideo;Audio;
Terminal=false
DESKTOP

    cat > "${appdir}/AppRun" <<'APPRUN'
#!/bin/sh
# Resolve the mount point rather than assuming the working directory:
# an AppImage may be launched from anywhere, and the binary finds
# oberheim.syx and the SBOM relative to its own location.
HERE="$(dirname "$(readlink -f "$0")")"
export PATH="${HERE}/usr/bin:${PATH}"
exec "${HERE}/usr/bin/Xplorer" "$@"
APPRUN
    chmod +x "${appdir}/AppRun"

    appimage="${RUNNER_TEMP}/Xplorer.AppImage"
    # --appimage-extract-and-run: appimagetool is itself an AppImage and
    # the runner has no FUSE, which is the same fallback the deployment
    # notes hand the user (RQ-BLD-027). ARCH is read from the
    # environment by appimagetool and has no default.
    ARCH=x86_64 "${APPIMAGETOOL}" --appimage-extract-and-run \
        "${appdir}" "${appimage}" >/dev/null

    cp -R "${PRODUCTS_DIR}/Xplorer.vst3" "${staging}/"
    cp "${appimage}" "${staging}/Xplorer-${VERSION}-x86_64.AppImage"
    (cd "${staging}" && cmake -E tar cf "${out}" --format=zip -- *)
    ;;
  *)
    echo "::error::unsupported os '${OS}'"; exit 1 ;;
esac

require "${out}"
echo "archive=${out}" >> "$GITHUB_OUTPUT"
echo "archive-name=${name}" >> "$GITHUB_OUTPUT"
echo "Packaged ${name}" >&2
