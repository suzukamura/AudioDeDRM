#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Build AudioDeDRM for Windows x86_64 from Fedora Linux using MinGW-w64 and
# mingw64-qt6-qtbase.  All generated files stay under windows/.
set -euo pipefail

ROOT="$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)"
BUILD_DIR="${BUILD_DIR:-$ROOT/windows/build}"
MINGW_ROOT="${MINGW_ROOT:-$ROOT/.toolchain-win/sysroot}"
QT_TARGET="${QT_TARGET_PREFIX:-$MINGW_ROOT/usr/x86_64-w64-mingw32/sys-root/mingw}"
HOST_QT="${QT_HOST_PATH:-$ROOT/windows/host-qt}"

if [ -z "${HOST_QT_PREFIX:-}" ]; then
    if [ -d "$ROOT/.toolchain/sysroot/usr/lib64/cmake/Qt6" ]; then
        HOST_QT_PREFIX="$ROOT/.toolchain/sysroot/usr"
    elif [ -d "$ROOT/.toolchain/sysroot/usr/lib/cmake/Qt6" ]; then
        HOST_QT_PREFIX="$ROOT/.toolchain/sysroot/usr"
    else
        HOST_QT_PREFIX="/usr"
    fi
fi

CMAKE_BIN="${CMAKE:-}"
if [ -z "$CMAKE_BIN" ]; then
    if command -v cmake >/dev/null 2>&1; then
        CMAKE_BIN="$(command -v cmake)"
    elif [ -x "$ROOT/.toolchain/sysroot/usr/bin/cmake" ]; then
        CMAKE_BIN="$ROOT/.toolchain/sysroot/usr/bin/cmake"
        export LD_LIBRARY_PATH="$ROOT/.toolchain/sysroot/usr/lib64${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
    else
        echo "错误：未找到 cmake，请安装 cmake 或设置 CMAKE=/path/to/cmake" >&2
        exit 1
    fi
fi

if [ ! -x "$MINGW_ROOT/usr/bin/x86_64-w64-mingw32-g++" ]; then
    echo "错误：MinGW 交叉工具链不存在：$MINGW_ROOT" >&2
    echo "      请先运行 windows/setup-cross-sdk.sh（Fedora）。" >&2
    exit 1
fi
if [ ! -d "$QT_TARGET/lib/cmake/Qt6" ]; then
    echo "错误：未找到 Qt6 Windows 目标库：$QT_TARGET" >&2
    exit 1
fi
if [ ! -d "$HOST_QT_PREFIX/lib64/cmake/Qt6" ] && [ ! -d "$HOST_QT_PREFIX/lib/cmake/Qt6" ]; then
    echo "错误：找不到宿主 Qt6（moc/rcc）：$HOST_QT_PREFIX" >&2
    echo "      请设置 HOST_QT_PREFIX，例如 /usr 或 Linux Qt 的安装前缀。" >&2
    exit 1
fi

# Qt6 cross compilation expects a host prefix with lib/lib64, bin and libexec.
if [ "$HOST_QT" = "$ROOT/windows/host-qt" ]; then
    rm -rf "$HOST_QT"
fi
mkdir -p "$HOST_QT"
ln -sfn "$HOST_QT_PREFIX/bin" "$HOST_QT/bin"
ln -sfn "$HOST_QT_PREFIX/include" "$HOST_QT/include"
if [ -d "$HOST_QT_PREFIX/lib64" ]; then
    ln -sfn "$HOST_QT_PREFIX/lib64" "$HOST_QT/lib"
    ln -sfn "$HOST_QT_PREFIX/lib64" "$HOST_QT/lib64"
    ln -sfn "$HOST_QT_PREFIX/lib64/qt6/libexec" "$HOST_QT/libexec"
else
    ln -sfn "$HOST_QT_PREFIX/lib" "$HOST_QT/lib"
    ln -sfn "$HOST_QT_PREFIX/lib" "$HOST_QT/lib64"
    ln -sfn "$HOST_QT_PREFIX/lib/qt6/libexec" "$HOST_QT/libexec"
fi

export MINGW_ROOT QT_HOST_PATH="$HOST_QT"
export PATH="$MINGW_ROOT/usr/bin:$PATH"
generator=()
if command -v ninja >/dev/null 2>&1; then
    generator=(-G Ninja)
fi

echo "==> 配置 Windows 交叉构建"
fresh=()
if "$CMAKE_BIN" --help 2>&1 | grep -q -- '--fresh'; then
    fresh=(--fresh)
else
    rm -rf "$BUILD_DIR"
fi
"$CMAKE_BIN" "${fresh[@]}" -S "$ROOT" -B "$BUILD_DIR" "${generator[@]}" \
    -DCMAKE_TOOLCHAIN_FILE="$ROOT/windows/toolchain-mingw64.cmake" \
    -DCMAKE_C_COMPILER="$MINGW_ROOT/usr/bin/x86_64-w64-mingw32-gcc" \
    -DCMAKE_CXX_COMPILER="$MINGW_ROOT/usr/bin/x86_64-w64-mingw32-g++" \
    -DCMAKE_RC_COMPILER="$MINGW_ROOT/usr/bin/x86_64-w64-mingw32-windres" \
    -DCMAKE_PREFIX_PATH="$QT_TARGET" \
    -DQT_HOST_PATH="$HOST_QT" \
    -DCMAKE_BUILD_TYPE=Release \
    -DAUDIODEDRM_BUILD_TESTS=OFF

echo "==> 编译"
"$CMAKE_BIN" --build "$BUILD_DIR" --parallel "$(nproc 2>/dev/null || echo 2)"

echo "==> 打包"
MINGW_ROOT="$MINGW_ROOT" QT_TARGET_PREFIX="$QT_TARGET" BUILD_DIR="$BUILD_DIR" \
    "$ROOT/windows/package-windows.sh"
