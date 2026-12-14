#!/bin/bash
# Builds Dittux-Linux-x86_64.AppImage (Qt bundled) with linuxdeploy.
#
#   unix/packaging/linux/build-appimage.sh <build-dir> <output-dir>
#
# <build-dir> must hold a Release build of dittux. qmake6 (or qmake) of the Qt
# used for the build must be in PATH, or QMAKE set.
set -euo pipefail

BUILD_DIR="$(realpath "$1")"
OUT_DIR="$(realpath -m "$2")"
HERE="$(cd "$(dirname "$0")" && pwd)"
UNIX_DIR="$(cd "$HERE/../.." && pwd)"
TOOLS="${BUILD_DIR}/appimage-tools"
APPDIR="${BUILD_DIR}/AppDir"

mkdir -p "$TOOLS" "$OUT_DIR"
fetch() { [[ -x "$TOOLS/$1" ]] || { curl -fsSL -o "$TOOLS/$1" "$2"; chmod +x "$TOOLS/$1"; }; }
fetch linuxdeploy-x86_64.AppImage \
    https://github.com/linuxdeploy/linuxdeploy/releases/download/continuous/linuxdeploy-x86_64.AppImage
fetch linuxdeploy-plugin-qt-x86_64.AppImage \
    https://github.com/linuxdeploy/linuxdeploy-plugin-qt/releases/download/continuous/linuxdeploy-plugin-qt-x86_64.AppImage

if [[ -z "${QMAKE:-}" ]]; then
    QMAKE="$(command -v qmake6 || command -v qmake || true)"
    [[ -n "$QMAKE" ]] || { echo "qmake introuvable : définir QMAKE" >&2; exit 1; }
fi
export QMAKE
export APPIMAGE_EXTRACT_AND_RUN=1          # no FUSE needed on the build machine
# Only the xcb platform plugin is bundled: Dittux runs through XWayland on
# Wayland sessions anyway (clipboard monitoring, see main.cpp).
export LDAI_OUTPUT="${OUT_DIR}/Dittux-Linux-x86_64.AppImage"
export LINUXDEPLOY_OUTPUT_VERSION="${DITTUX_VERSION:-dev}"

rm -rf "$APPDIR"
cd "$BUILD_DIR"
cp "${UNIX_DIR}/resources/dittux.png" "${BUILD_DIR}/fr.dittux.app.png"   # name must match Icon=
"$TOOLS/linuxdeploy-x86_64.AppImage" \
    --appdir "$APPDIR" \
    --executable "${BUILD_DIR}/dittux" \
    --desktop-file "${UNIX_DIR}/packaging/linux/fr.dittux.app.desktop" \
    --icon-file "${BUILD_DIR}/fr.dittux.app.png" \
    --plugin qt \
    --output appimage

echo "AppImage : ${LDAI_OUTPUT}"
