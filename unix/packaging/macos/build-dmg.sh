#!/bin/bash
# Builds Dittux-macOS.dmg: Dittux.app with Qt embedded (macdeployqt), signed
# ad hoc, next to an "Applications" shortcut to drag it onto.
#
#   unix/packaging/macos/build-dmg.sh <build-dir> <output-dir>
#
# <build-dir> must hold a Release build (Dittux.app). macdeployqt of the Qt used
# for the build must be in PATH, or MACDEPLOYQT set.
set -euo pipefail

BUILD_DIR="$(cd "$1" && pwd)"
mkdir -p "$2"
OUT_DIR="$(cd "$2" && pwd)"
MACDEPLOYQT="${MACDEPLOYQT:-$(command -v macdeployqt || true)}"
[[ -n "$MACDEPLOYQT" ]] || { echo "macdeployqt introuvable : définir MACDEPLOYQT" >&2; exit 1; }

STAGE="${BUILD_DIR}/dmg-stage"
rm -rf "$STAGE"
mkdir -p "$STAGE"
cp -R "${BUILD_DIR}/Dittux.app" "$STAGE/"
APP="${STAGE}/Dittux.app"

"$MACDEPLOYQT" "$APP" -verbose=1
# Dependency lines only (indented): otool also prints the binary's own path.
if otool -L "${APP}/Contents/MacOS/Dittux" | grep -E $'^\t' | grep -qE "/opt/homebrew|/usr/local/opt|/Users/"; then
    echo "Dittux.app dépend encore d'un Qt extérieur" >&2
    otool -L "${APP}/Contents/MacOS/Dittux" >&2
    exit 1
fi

# Ad hoc signature (no Apple Developer ID): required on Apple Silicon, and keeps
# a stable identity for the Accessibility permission.
codesign --force --deep -s - --identifier fr.dittux.app "$APP"
codesign --verify --deep --strict "$APP"

ln -s /Applications "${STAGE}/Applications"
DMG="${OUT_DIR}/Dittux-macOS.dmg"
rm -f "$DMG"
hdiutil create -volname "Dittux" -srcfolder "$STAGE" -fs HFS+ -format UDZO -ov "$DMG"
echo "DMG : ${DMG}"
