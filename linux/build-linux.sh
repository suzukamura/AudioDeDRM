#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Build the Linux edition from the shared source tree into linux/build/,
# then package linux/dist/.
set -euo pipefail

SCRIPT_DIR="$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)"
ROOT="$(CDPATH= cd -- "$SCRIPT_DIR/.." && pwd)"
BUILD_DIR="${BUILD_DIR:-$SCRIPT_DIR/build}"
SYS="$ROOT/.toolchain/sysroot"

CMAKE_BIN="${CMAKE:-}"
EXTRA=()
if [ -z "$CMAKE_BIN" ] && command -v cmake >/dev/null 2>&1; then
    CMAKE_BIN="$(command -v cmake)"
fi
if [ -z "$CMAKE_BIN" ] && [ -x "$SYS/usr/bin/cmake" ]; then
    CMAKE_BIN="$SYS/usr/bin/cmake"
    export LD_LIBRARY_PATH="$SYS/usr/lib64${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
    _gcc_dir="$(find "$SYS/usr/libexec/gcc/x86_64-redhat-linux" -mindepth 1 -maxdepth 1 -type d -print -quit)"
    EXTRA=(-DCMAKE_PREFIX_PATH="$SYS/usr;$SYS/usr/lib64/cmake"
           -DCMAKE_C_COMPILER=/usr/bin/gcc
           -DCMAKE_CXX_COMPILER="$SYS/usr/bin/g++"
           -DCMAKE_CXX_FLAGS="-B${_gcc_dir}/")
fi
if [ -z "$CMAKE_BIN" ]; then
    echo "错误：未找到 cmake，请安装 cmake 或设置 CMAKE=/path/to/cmake" >&2
    exit 1
fi

generator=()
if command -v ninja >/dev/null 2>&1; then
    generator=(-G Ninja)
fi

echo "==> 配置 Linux 构建"
"$CMAKE_BIN" -S "$ROOT" -B "$BUILD_DIR" "${generator[@]}" \
    -DCMAKE_BUILD_TYPE=Release \
    "${EXTRA[@]}"

echo "==> 编译"
"$CMAKE_BIN" --build "$BUILD_DIR" --parallel "$(nproc 2>/dev/null || echo 2)"

if [ -x "$BUILD_DIR/kgm_tests" ]; then
    echo "==> 单元测试"
    "$CMAKE_BIN" --build "$BUILD_DIR" --target kgm_tests >/dev/null
    LD_LIBRARY_PATH="${LD_LIBRARY_PATH:-}" "$BUILD_DIR/kgm_tests"
fi

echo "==> 打包 Linux 发布目录"
"$SCRIPT_DIR/package-linux.sh"
