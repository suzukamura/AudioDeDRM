#!/usr/bin/env bash
# Build the native macOS app bundle. Requires Xcode command line tools and Qt 6.
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BUILD="${BUILD_DIR:-$ROOT/macos/build}"
VERSION="$(sed -n 's/^project(AudioDeDRM VERSION \([^ ]*\).*/\1/p' "$ROOT/CMakeLists.txt")"

if [[ "$(uname -s)" != "Darwin" ]]; then
    echo "This script must run on macOS." >&2
    exit 1
fi

if [[ -z "${QT_PREFIX:-}" ]]; then
    QT_PREFIX="$(brew --prefix qt 2>/dev/null || true)"
fi
if [[ -z "$QT_PREFIX" || ! -d "$QT_PREFIX" ]]; then
    echo "Qt 6 not found. Install it with 'brew install qt' or set QT_PREFIX." >&2
    exit 1
fi

cmake -S "$ROOT" -B "$BUILD" -G Ninja \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_PREFIX_PATH="$QT_PREFIX" \
    -DCMAKE_OSX_DEPLOYMENT_TARGET=12.0 \
    ${CMAKE_ARGS:-}
cmake --build "$BUILD" --parallel
ctest --test-dir "$BUILD" --output-on-failure

APP="$BUILD/AudioDeDRM.app"
"$QT_PREFIX/bin/macdeployqt" "$APP" -always-overwrite
codesign --force --deep --sign - "$APP"

mkdir -p "$ROOT/macos/dist"
rm -rf "$ROOT/macos/dist/AudioDeDRM.app"
cp -R "$APP" "$ROOT/macos/dist/"
ditto -c -k --keepParent "$ROOT/macos/dist/AudioDeDRM.app" \
    "$ROOT/macos/dist/AudioDeDRM-${VERSION}-macos-$(uname -m).zip"
echo "Built $ROOT/macos/dist/AudioDeDRM-${VERSION}-macos-$(uname -m).zip"
