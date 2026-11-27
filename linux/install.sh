#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Install / uninstall the Linux build. Works both in the source tree
# (linux/build/audiodedrm) and from the packaged linux/dist folder.
set -euo pipefail

APP="audiodedrm"
SCRIPT_DIR="$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)"
PREFIX=""
SYSTEM=0
BUILD_MODE="auto"
UNINSTALL=0
ICON_SIZES="16 24 32 48 64 72 96 128 256"

usage() {
    cat <<'EOF'
AudioDeDRM Linux 安装脚本

用法:
  ./linux/install.sh [选项]

选项:
  -p, --prefix <目录>   安装前缀（默认 ~/.local；--system 时为 /usr/local）
      --system          安装到 /usr/local（需要 root，建议 sudo）
      --build           强制先构建
      --no-build        跳过构建，安装现有二进制
  -u, --uninstall       按相同前缀卸载
  -h, --help            显示本帮助

示例:
  ./linux/install.sh
  sudo ./linux/install.sh --system
  ./linux/install.sh --prefix /opt/audiodedrm
EOF
}

update_caches() {
    if command -v update-desktop-database >/dev/null 2>&1; then
        update-desktop-database "$PREFIX/share/applications" >/dev/null 2>&1 || true
    fi
    if command -v gtk-update-icon-cache >/dev/null 2>&1; then
        gtk-update-icon-cache -q -t "$PREFIX/share/icons/hicolor" >/dev/null 2>&1 || true
    fi
}

while [ "$#" -gt 0 ]; do
    case "$1" in
        -p|--prefix)
            [ "$#" -ge 2 ] || { echo "错误：--prefix 需要一个目录" >&2; exit 2; }
            PREFIX="$2"
            shift 2
            ;;
        --system)
            SYSTEM=1
            shift
            ;;
        --build)
            BUILD_MODE=1
            shift
            ;;
        --no-build)
            BUILD_MODE=0
            shift
            ;;
        -u|--uninstall)
            UNINSTALL=1
            shift
            ;;
        -h|--help)
            usage
            exit 0
            ;;
        *)
            echo "错误：未知参数 $1" >&2
            usage
            exit 2
            ;;
    esac
done

if [ "$(id -u)" -eq 0 ] && [ -z "$PREFIX" ]; then
    SYSTEM=1
fi
if [ "$SYSTEM" -eq 1 ]; then
    if [ "$(id -u)" -ne 0 ]; then
        echo "错误：--system 需要 root，请使用: sudo $0 --system" >&2
        exit 1
    fi
    [ -n "$PREFIX" ] || PREFIX="/usr/local"
else
    [ -n "$PREFIX" ] || PREFIX="${HOME}/.local"
fi
PREFIX="${PREFIX%/}"
[ -n "$PREFIX" ] || PREFIX="/"

BIN="$PREFIX/bin/$APP"
DESKTOP="$PREFIX/share/applications/$APP.desktop"
DOCDIR="$PREFIX/share/doc/AudioDeDRM"

if [ "$UNINSTALL" -eq 1 ]; then
    rm -f "$BIN" "$DESKTOP"
    for icon_size in $ICON_SIZES; do
        rm -f "$PREFIX/share/icons/hicolor/${icon_size}x${icon_size}/apps/$APP.png"
    done
    rm -f "$PREFIX/share/icons/hicolor/scalable/apps/$APP.svg"
    rm -rf "$DOCDIR"
    update_caches
    echo "已卸载 AudioDeDRM（$PREFIX）"
    exit 0
fi

# Source tree vs. packaged dist.
if [ -x "$SCRIPT_DIR/build/$APP" ]; then
    BINARY="$SCRIPT_DIR/build/$APP"
    PROJECT_ROOT="$SCRIPT_DIR/.."
    ICON_DIR="$PROJECT_ROOT/resources/icons"
    DOC_ROOT="$PROJECT_ROOT"
elif [ -x "$SCRIPT_DIR/$APP" ]; then
    BINARY="$SCRIPT_DIR/$APP"
    PROJECT_ROOT="$SCRIPT_DIR"
    ICON_DIR="$SCRIPT_DIR/icons"
    DOC_ROOT="$SCRIPT_DIR"
else
    BINARY=""
fi

if [ "$BUILD_MODE" = "auto" ]; then
    if [ -n "$BINARY" ]; then
        BUILD_MODE=0
    elif [ -x "$SCRIPT_DIR/build-linux.sh" ]; then
        BUILD_MODE=1
    else
        echo "错误：找不到可执行文件，请先构建（./linux/build-linux.sh）。" >&2
        exit 1
    fi
fi

if [ "$BUILD_MODE" -eq 1 ]; then
    if [ ! -x "$SCRIPT_DIR/build-linux.sh" ]; then
        echo "错误：当前目录没有 build-linux.sh，无法构建。" >&2
        exit 1
    fi
    "$SCRIPT_DIR/build-linux.sh"
    BINARY="$SCRIPT_DIR/build/$APP"
    PROJECT_ROOT="$SCRIPT_DIR/.."
    ICON_DIR="$PROJECT_ROOT/resources/icons"
    DOC_ROOT="$PROJECT_ROOT"
fi

if [ ! -x "$BINARY" ]; then
    echo "错误：找不到可执行文件 $BINARY" >&2
    exit 1
fi

DESKTOP_SRC="$SCRIPT_DIR/packaging/$APP.desktop"
[ -f "$DESKTOP_SRC" ] || DESKTOP_SRC="$SCRIPT_DIR/$APP.desktop"
if [ ! -f "$DESKTOP_SRC" ]; then
    echo "错误：找不到 $APP.desktop" >&2
    exit 1
fi

echo "==> 安装到 $PREFIX"
install -d "$PREFIX/bin" "$PREFIX/share/applications" "$DOCDIR"
install -m755 "$BINARY" "$BIN"
install -m644 "$DESKTOP_SRC" "$DESKTOP"
for icon_size in $ICON_SIZES; do
    install -d "$PREFIX/share/icons/hicolor/${icon_size}x${icon_size}/apps"
    install -m644 "$ICON_DIR/$APP-${icon_size}.png" \
        "$PREFIX/share/icons/hicolor/${icon_size}x${icon_size}/apps/$APP.png"
done
install -m644 "$DOC_ROOT/LICENSE" "$DOC_ROOT/README.md" \
    "$DOC_ROOT/THIRD_PARTY_NOTICES.md" "$DOCDIR/"

update_caches
echo "==> 完成：$BIN"
case ":${PATH}:" in
    *":$PREFIX/bin:"*) ;;
    *) echo "提示：$PREFIX/bin 不在 PATH 中，请将其加入 PATH。" ;;
esac
echo "提示：若刚替换了同名可执行文件，请执行 hash -r 刷新命令缓存。"
