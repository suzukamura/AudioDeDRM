#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Create a portable Linux release folder and tarball under linux/dist/.
set -euo pipefail

SCRIPT_DIR="$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)"
ROOT="$(CDPATH= cd -- "$SCRIPT_DIR/.." && pwd)"
APP="audiodedrm"
VERSION="$(sed -n 's/^project(AudioDeDRM VERSION \([0-9][0-9.]*\).*/\1/p' "$ROOT/CMakeLists.txt")"
BUILD_DIR="${BUILD_DIR:-$SCRIPT_DIR/build}"
DIST_ROOT="${DIST_ROOT:-$SCRIPT_DIR/dist}"
DIST="$DIST_ROOT/AudioDeDRM-${VERSION}-linux-x86_64"
ICON_SIZES="16 24 32 48 64 72 96 128 256"

if [ ! -x "$BUILD_DIR/$APP" ]; then
    echo "错误：找不到 $BUILD_DIR/$APP，请先运行 linux/build-linux.sh" >&2
    exit 1
fi

rm -rf "$DIST"
mkdir -p "$DIST/icons"

cp "$BUILD_DIR/$APP" "$DIST/"
cp "$SCRIPT_DIR/install.sh" "$DIST/install.sh"
cp "$SCRIPT_DIR/packaging/$APP.desktop" "$DIST/$APP.desktop"
chmod 755 "$DIST/install.sh" "$DIST/$APP"

for icon_size in $ICON_SIZES; do
    cp "$ROOT/resources/icons/$APP-${icon_size}.png" "$DIST/icons/"
done
cp "$ROOT/LICENSE" "$ROOT/README.md" "$ROOT/THIRD_PARTY_NOTICES.md" "$DIST/"

tar -C "$DIST_ROOT" -czf "$DIST.tar.gz" "$(basename "$DIST")"

echo "==> 完成：$DIST"
du -sh "$DIST" "$DIST.tar.gz"
