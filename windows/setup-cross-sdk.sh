#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Download and extract the Fedora MinGW-w64 + Qt6 Windows cross SDK into
# .toolchain-win/.  This is Fedora-specific; on other hosts use MSYS2/Qt.
set -euo pipefail

ROOT="$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)"
SDK="${SDK_ROOT:-$ROOT/.toolchain-win}"

if ! command -v dnf >/dev/null 2>&1; then
    echo "错误：该脚本依赖 Fedora 的 dnf。其他发行版请使用原生 Windows/MSYS2 构建。" >&2
    exit 1
fi

mkdir -p "$SDK/rpms" "$SDK/sysroot"

echo "==> 下载 MinGW GCC / Qt6 RPM"
dnf download --resolve --forcearch=x86_64 --destdir="$SDK/rpms" \
    mingw64-gcc-c++ mingw64-qt6-qtbase

# Dependencies that Qt loads but which dnf --resolve does not always pull.
dnf download --forcearch=x86_64 --destdir="$SDK/rpms" \
    mingw64-crt mingw64-libstdc++ mingw64-winpthreads mingw64-libgcc mingw64-headers \
    mingw64-libpng mingw64-libjpeg-turbo mingw64-zlib mingw64-win-iconv

echo "==> 解压到 $SDK/sysroot"
for rpm in "$SDK"/rpms/mingw64-*.rpm; do
    rpm2cpio "$rpm" | cpio -idm --quiet -D "$SDK/sysroot"
done

echo "==> 完成"
echo "SDK:        $SDK/sysroot"
echo "下一步:     ./windows/build-windows.sh"
echo "宿主 Qt:    默认使用 $ROOT/.toolchain/sysroot/usr；也可设置 HOST_QT_PREFIX=/usr"
