# AudioDeDRM — Windows 版

本目录存放 Windows x86_64 的构建脚本与产物。所有 Windows 相关文件都限制在
`windows/` 和本地 SDK `.toolchain-win/` 中，不会影响 Linux 构建。

![Windows 界面](screenshot-windows.png)

## 产物

一次 `windows/build-windows.sh` 会生成：

```text
windows/dist/AudioDeDRM-0.2.0-win64/
├── audiodedrm.exe
├── Qt6Core.dll / Qt6Gui.dll / Qt6Widgets.dll
├── platforms/qwindows.dll
├── styles/qmodernwindowsstyle.dll
├── imageformats/qico.dll / qjpeg.dll / qgif.dll
├── qt.conf
├── lib*.dll（MinGW / ICU / FreeType / HarfBuzz 等）
└── LICENSE / README.md / THIRD_PARTY_NOTICES.md
windows/dist/AudioDeDRM-0.2.0-win64.zip
```

解压后双击 `audiodedrm.exe` 即可运行，不需要预装 Qt 或 MinGW 运行库。

## 从 Fedora Linux 交叉编译

适用：Fedora 45+，x86_64；宿主 Qt 6.11.2（用于 moc/rcc）。

```bash
# 1. 下载 MinGW GCC 16 + mingw64-qt6-qtbase 6.11.2 到 .toolchain-win/
./windows/setup-cross-sdk.sh

# 2. 交叉编译 + 收集依赖 + 打包
./windows/build-windows.sh
```

默认使用以下路径，可通过环境变量覆盖：

| 变量 | 默认值 | 用途 |
| --- | --- | --- |
| `MINGW_ROOT` | `.toolchain-win/sysroot` | MinGW 交叉编译器与目标 sysroot |
| `HOST_QT_PREFIX` | `.toolchain/sysroot/usr`，否则 `/usr` | 宿主 Qt 6（moc/rcc/uic） |
| `QT_HOST_PATH` | `windows/host-qt` | 传给 CMake 的宿主 Qt 前缀 |
| `CMAKE` | PATH 中或 `.toolchain/sysroot/usr/bin/cmake` | CMake 可执行文件 |
| `BUILD_DIR` | `windows/build` | 交叉构建目录 |
| `DIST_ROOT` | `windows/dist` | 打包输出目录 |

示例：

```bash
HOST_QT_PREFIX=/usr ./windows/build-windows.sh
```

`setup-cross-sdk.sh` 依赖 Fedora 的 `dnf`；其他发行版请使用下面的原生构建。

## Windows 原生构建

### MSVC 2022

安装 Visual Studio 2022（C++ 桌面开发）与 Qt 6.11.2 MSVC 2022 x64，然后在项目根目录：

```powershell
cmake -S . -B windows/build-msvc -G "Visual Studio 17 2022" -A x64 `
  -DCMAKE_PREFIX_PATH=C:/Qt/6.11.2/msvc2022_64
cmake --build windows/build-msvc --config Release
C:\Qt\6.11.2\msvc2022_64\bin\windeployqt.exe --release --no-translations `
  windows\build-msvc\Release\audiodedrm.exe
```

### MSYS2 MinGW-w64

```bash
pacman -S mingw-w64-x86_64-qt6-base mingw-w64-x86_64-cmake mingw-w64-x86_64-ninja
cmake -S . -B windows/build-mingw -G Ninja -DCMAKE_PREFIX_PATH=C:/msys64/mingw64
cmake --build windows/build-mingw
```

Windows 资源脚本 `windows/packaging/audiodedrm.rc` 会嵌入 `packaging/audiodedrm.ico`
（exe 图标 + 版本信息），CMake 在 `WIN32` 下自动编译它。

## 验证

在 Wine 11.21（Fedora）下已验证：

- `audiodedrm.exe --cli` 解密 `.kgm`，输出 MP3 的 MD5 与原始文件一致；
- `--smoke-test --auto-start` 启动 Windows GUI（qwindows 插件），自动解密并写出结果；
- exe 内含 9 个尺寸的图标资源与 VERSIONINFO，版本 0.2.0。

未在实体 Windows 机器上运行测试，发布前建议在 Windows 10/11 x64 上做一次冒烟测试。

## 已知限制

- 便携版，没有安装程序、开始菜单项或文件关联；
- exe 未签名，Windows SmartScreen 可能提示“未知发布者”；
- 程序使用 Windows GUI 子系统，`--cli` 功能正常，但从 `cmd` 启动时控制台输出不保证可见；
- 依赖 Qt 6.11.2 MinGW 构建；压缩包约 40 MB，解压后约 109 MB。
