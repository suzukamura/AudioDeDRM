#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Package the cross-compiled audiodedrm.exe with Qt/MinGW DLLs and plugins.
set -euo pipefail

ROOT="$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)"
APP="audiodedrm"
VERSION="$(sed -n 's/^project(AudioDeDRM VERSION \([0-9][0-9.]*\).*/\1/p' "$ROOT/CMakeLists.txt")"
BUILD_DIR="${BUILD_DIR:-$ROOT/windows/build}"
MINGW_ROOT="${MINGW_ROOT:-$ROOT/.toolchain-win/sysroot}"
QT_TARGET="${QT_TARGET_PREFIX:-$MINGW_ROOT/usr/x86_64-w64-mingw32/sys-root/mingw}"
DIST_ROOT="${DIST_ROOT:-$ROOT/windows/dist}"
DIST="$DIST_ROOT/AudioDeDRM-${VERSION}-win64"

if [ ! -x "$BUILD_DIR/$APP.exe" ]; then
    echo "错误：找不到 $BUILD_DIR/$APP.exe，请先运行 windows/build-windows.sh" >&2
    exit 1
fi
if [ ! -d "$QT_TARGET/bin" ]; then
    echo "错误：Qt 目标前缀不存在：$QT_TARGET" >&2
    exit 1
fi

echo "==> 收集依赖到 $DIST"
rm -rf "$DIST"
mkdir -p "$DIST/platforms" "$DIST/styles" "$DIST/imageformats"

cp "$BUILD_DIR/$APP.exe" "$DIST/"
[ -f "$BUILD_DIR/$APP.exe.manifest" ] && cp "$BUILD_DIR/$APP.exe.manifest" "$DIST/"

# Plugins needed at runtime.
cp "$QT_TARGET/lib/qt6/plugins/platforms/qwindows.dll" "$DIST/platforms/"
[ -f "$QT_TARGET/lib/qt6/plugins/styles/qmodernwindowsstyle.dll" ] && \
    cp "$QT_TARGET/lib/qt6/plugins/styles/qmodernwindowsstyle.dll" "$DIST/styles/"
for plugin in qico qjpeg qgif; do
    [ -f "$QT_TARGET/lib/qt6/plugins/imageformats/$plugin.dll" ] && \
        cp "$QT_TARGET/lib/qt6/plugins/imageformats/$plugin.dll" "$DIST/imageformats/"
done

declare -A seen=()
queue=()

queue_file() {
    local file="$1" name
    name="$(basename "$file")"
    [ -n "${seen[$name]:-}" ] && return 0
    seen[$name]=1
    queue+=("$file")
}

add_binary() {
    local src="$1" name
    name="$(basename "$src")"
    [ -n "${seen[$name]:-}" ] && return 0
    seen[$name]=1
    cp "$src" "$DIST/$name"
    queue+=("$DIST/$name")
}

queue_file "$DIST/$APP.exe"
queue_file "$DIST/platforms/qwindows.dll"
[ -f "$DIST/styles/qmodernwindowsstyle.dll" ] && queue_file "$DIST/styles/qmodernwindowsstyle.dll"
for plugin in "$DIST"/imageformats/*.dll; do
    [ -e "$plugin" ] && queue_file "$plugin"
done

# Optional software/OpenGL helpers shipped by some Qt builds.
for extra in opengl32sw.dll d3dcompiler_47.dll libEGL.dll libGLESv2.dll; do
    if [ -f "$QT_TARGET/bin/$extra" ]; then
        add_binary "$QT_TARGET/bin/$extra"
    fi
done

misses=0
index=0
while [ "$index" -lt "${#queue[@]}" ]; do
    file="${queue[$index]}"
    index=$((index + 1))
    while IFS= read -r dep; do
        if [ -f "$QT_TARGET/bin/$dep" ]; then
            add_binary "$QT_TARGET/bin/$dep"
        elif [[ "$dep" == lib* || "$dep" == Qt6* ]]; then
            echo "警告：未找到依赖 $dep（可能由系统提供）" >&2
            misses=$((misses + 1))
        fi
    done < <(objdump -p "$file" 2>/dev/null | awk '/DLL Name:/ {print $3}')
done

cat > "$DIST/qt.conf" <<'EOF'
[Paths]
Prefix = .
Plugins = plugins
EOF

cp "$ROOT/LICENSE" "$DIST/LICENSE"
cp "$ROOT/README.md" "$DIST/README.md"
cp "$ROOT/THIRD_PARTY_NOTICES.md" "$DIST/THIRD_PARTY_NOTICES.md"
cp "$ROOT/windows/README.md" "$DIST/README-Windows.md"

echo "==> 打包 zip"
if command -v zip >/dev/null 2>&1; then
    (cd "$DIST_ROOT" && rm -f "$(basename "$DIST").zip" && zip -qr "$(basename "$DIST").zip" "$(basename "$DIST")")
else
    python3 - "$DIST" "$DIST.zip" <<'PY'
import pathlib, sys, zipfile
src = pathlib.Path(sys.argv[1]); out = pathlib.Path(sys.argv[2])
with zipfile.ZipFile(out, "w", zipfile.ZIP_DEFLATED) as z:
    for p in sorted(src.rglob("*")):
        if p.is_file():
            z.write(p, p.relative_to(src.parent))
PY
fi

echo "==> 完成：$DIST"
du -sh "$DIST" "$DIST.zip" 2>/dev/null || true
if [ "$misses" -gt 0 ]; then
    echo "提示：有 $misses 个非系统依赖未找到，请用 Wine 或 Windows 运行验证。" >&2
fi
