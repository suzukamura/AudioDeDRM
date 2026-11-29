# AudioDeDRM

<p align="center">
  <img src="docs/pride-nyancat/lesbian.gif?v=2" width="64" alt="Lesbian pride nyancat">
  <img src="docs/pride-nyancat/gay.gif?v=2" width="64" alt="Gay pride nyancat">
  <img src="docs/pride-nyancat/bisexual.gif?v=2" width="64" alt="Bisexual pride nyancat">
  <img src="docs/pride-nyancat/transgender.gif?v=2" width="64" alt="Transgender pride nyancat">
  <img src="docs/pride-nyancat/queer.gif?v=2" width="64" alt="Queer pride nyancat">
  <img src="docs/pride-nyancat/asexual.gif?v=2" width="64" alt="Asexual pride nyancat">
  <img src="docs/pride-nyancat/nonbinary.gif?v=2" width="64" alt="Non-binary pride nyancat">
  <img src="docs/pride-nyancat/pansexual.gif?v=2" width="64" alt="Pansexual pride nyancat">
</p>

<p align="center"><sub>Pride nyancats from <a href="https://github.com/mia1024/pride-nyancat">mia1024/pride-nyancat</a></sub></p>

音频解锁工具 | Audio unlock tool

音频解锁工具，使用 Qt 6 构建。

## 目录

- [macos/](macos/)：macOS 构建与应用包（`build-macos.sh`）
- [linux/](linux/)：Linux 构建、安装与发布（`install.sh`、便携目录、tar.gz）
- [windows/](windows/)：Windows 交叉编译/原生构建与便携 zip
- `src/`、`resources/`、`CMakeLists.txt`：共用的源码与资源
- [docs/FORMATS.md](docs/FORMATS.md)：格式支持状态与实现说明

Linux 与 Windows 的构建、安装和发布物互不混放；平台专属文件只存在于各自目录。

## 构建

依赖 Qt 6.4+（Core/Gui/Widgets）、CMake 、C++20 编译器。

```bash
./linux/build-linux.sh
./windows/build-windows.sh
./macos/build-macos.sh        # 需在 macOS 上运行，依赖 Xcode CLT 与 Qt 6
```

Linux/Windows/macOS 的详细依赖、原生 MSVC/MSYS2 与 Xcode 构建说明见
[linux/README.md](linux/README.md)、[windows/README.md](windows/README.md) 与
[macos/README.md](macos/README.md)。

## 安装

Linux：

```bash
./linux/install.sh                  # 安装到 ~/.local
sudo ./linux/install.sh --system    # 安装到 /usr/local
./linux/install.sh --no-build       # 跳过构建
./linux/install.sh --uninstall      # 卸载
```

Windows：解压 `windows/dist/AudioDeDRM-*-win64.zip`，双击 `audiodedrm.exe`。

macOS：从 [Releases](https://github.com/suzukamura/AudioDeDRM/releases) 下载 universal zip/dmg，或运行 `./macos/build-macos.sh` 后打开 `macos/dist/AudioDeDRM.app`。

安装后运行 `audiodedrm`（图形界面）或 `audiodedrm --cli 文件...`。

## 许可证

本项目以 **GNU GPL v3.0 或更高版本** 发布，全文见 [LICENSE](LICENSE)。

- KGM/NCM/QMC 解密算法、常量表与掩码数据来自 [unlock-music](https://gitee.com/ix64/unlock-music)，MIT License，Copyright © 2019-2021 MengYX；
- Qt 6 以 LGPL-3.0 / GPL-3.0 动态链接；
- README 中的 Pride Nyancat GIF 来自 mia1024/pride-nyancat，BSD-3-Clause 风格许可，见 [docs/pride-nyancat/LICENSE](docs/pride-nyancat/LICENSE)；
- NCM 密钥解密使用 tiny-AES-c（Unlicense / public domain）；
- 汽水音乐 CENC/PlayAuth 算法来自 [qishui-decrypt-tool](https://github.com/520Qiuyu/qishui-decrypt-tool)，MIT License，Copyright © 2026 qiuyu。

完整第三方声明见 [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md)。

## 声明

本软件与酷狗音乐无关，因使用本软件产生的任何后果由使用者自行承担。本软件按“原样”提供，不附带任何担保。

Copyright © 2026 AudioDeDRM contributors.
