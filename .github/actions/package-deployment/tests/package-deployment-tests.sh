#!/usr/bin/env bash
# Content of the archives of the three systems, made from false products.
# Adapted from SuperJX, same owner and licence: tests/workflows/PackageDeploymentTests.sh.
# [RQ-DOC-003, RQ-BLD-021, RQ-VST-027, ADR-DOC-001 (DEC-DOC-003)]
#
# Run:  bash .github/actions/package-deployment/tests/package-deployment-tests.sh
set -uo pipefail

script="$(cd "$(dirname "$0")/.." && pwd)/package-deployment.sh"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
failures=0
version='2026.12.31-2300'
manual="Xplorer-$version-User-Manual.pdf"

check() { # <label> <expected> <actual>
  if [ "$2" = "$3" ]; then
    echo "ok    $1"
  else
    echo "FAIL  $1: expected '$2', got '$3'"
    failures=$((failures + 1))
  fi
}

# False tools: the one of the AppImage makes a file; that of macOS exists there only
mkdir "$work/tools"
printf '#!/usr/bin/env bash\necho image >"${@: -1}"\n' >"$work/tools/appimagetool"
if ! command -v ditto >/dev/null; then
  cat >"$work/tools/ditto" <<'TOOL'
#!/usr/bin/env bash
if [ "$1" = -c ]; then cd "${@: -2:1}" && cmake -E tar cf "${@: -1}" --format=zip -- *; else cp -R "$1" "$2"; fi
TOOL
fi
chmod +x "$work/tools/"*
export PATH="$work/tools:$PATH"
echo icon >"$work/icon.png"

products_for() { # <system> <folder>
  mkdir -p "$2/Xplorer.vst3"
  echo plugin >"$2/Xplorer.vst3/plugin"
  echo manual >"$2/$manual"
  case "$1" in
    windows) echo program >"$2/Xplorer.exe"; echo useless >"$2/Xplorer.pdb" ;;
    macos) mkdir -p "$2/Xplorer.app"; echo program >"$2/Xplorer.app/Xplorer" ;;
    linux) echo program >"$2/Xplorer" ;;
  esac
}

package() { # <system> <folder>
  : >"$work/outputs"
  rm -rf "$work/temp" && mkdir "$work/temp"
  PRODUCTS_DIR="$2" VERSION="$version" OS="$1" ARCH=x64 CONFIG=release ICON="$work/icon.png" \
    APPIMAGETOOL="$work/tools/appimagetool" RUNNER_TEMP="$work/temp" GITHUB_OUTPUT="$work/outputs" \
    bash "$script" >"$work/log" 2>&1
}

while read -r system program; do
  echo "GIVEN the products for $system"
  products_for "$system" "$work/$system"
  package "$system" "$work/$system"
  check "THEN the archive is made" 0 "$?"
  rm -rf "$work/opened" && mkdir "$work/opened"
  (cd "$work/opened" && cmake -E tar xf "$(sed -n 's/^archive=//p' "$work/outputs")")
  check "THEN it holds the application, the plugin and the manual only" \
    "$(printf '%s\n' "$manual" Xplorer.vst3 "$program" | LC_ALL=C sort | paste -sd ' ' -)" \
    "$(cd "$work/opened" && find . -mindepth 1 -maxdepth 1 | cut -c3- | LC_ALL=C sort | paste -sd ' ' -)"

  for part in Xplorer.vst3 "$manual"; do
    echo "GIVEN the products for $system without $part"
    rm -rf "$work/part" && cp -R "$work/$system" "$work/part" && rm -rf "$work/part/${part:?}"
    package "$system" "$work/part"
    check "THEN the archive is refused" 1 "$?"
    check "THEN the missing part is named" 1 "$(grep -c "::error::.*$part" "$work/log")"
    check "THEN there is no output" '' "$(cat "$work/outputs")"
  done
done <<LIST
windows Xplorer.exe
macos Xplorer.app
linux Xplorer-$version-x86_64.AppImage
LIST

echo "$failures failure(s)"
[ "$failures" -eq 0 ]
