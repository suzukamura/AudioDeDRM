# macOS 版

macOS 12+（Apple Silicon / Intel）原生应用包。使用 Qt 6 Widgets，无 QML 依赖。

## 预构建

[Releases](https://github.com/suzukamura/AudioDeDRM/releases) 提供 Universal
（x86_64 + arm64）zip/dmg，可直接下载；也可以按下面的步骤本地构建。

## 本地构建

需要：

- macOS 12 或更高版本
- Xcode Command Line Tools：`xcode-select --install`
- Qt 6：`brew install qt`
- CMake 3.21+、Ninja

```bash
brew install cmake ninja qt
./macos/build-macos.sh
```

脚本会编译、运行单元测试、调用 `macdeployqt` 收集 Qt 依赖并做 ad-hoc 签名，输出：

```text
macos/dist/AudioDeDRM-0.3.0-macos-arm64.zip
```

也可以手动构建：

```bash
cmake -S . -B macos/build -G Ninja \
  -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_PREFIX_PATH="$(brew --prefix qt)" \
  -DCMAKE_OSX_DEPLOYMENT_TARGET=12.0
cmake --build macos/build --parallel
ctest --test-dir macos/build --output-on-failure
"$(brew --prefix qt)/bin/macdeployqt" macos/build/AudioDeDRM.app -always-overwrite
```

## 核显直通

单 GPU 热切换实验配置见 [igpu-passthrough/](igpu-passthrough/README.md)。

## 使用

- 双击 `AudioDeDRM.app`（也可把 `AudioDeDRM.app` 拖入 `/Applications`）；
- 把 KGM / NCM / QMC 文件拖入窗口，或点击“添加文件”；
- Finder 中右键文件 →“打开方式”→ AudioDeDRM，也会直接加入任务列表；
- 文件夹图标使用 `open -R` 定位输出文件；
- CLI：

```bash
./AudioDeDRM.app/Contents/MacOS/AudioDeDRM --cli --out ~/Music file.ncm
```

## 签名与 Gatekeeper

默认是 ad-hoc 签名，首次打开如被 Gatekeeper 拦截，请右键 →“打开”。正式分发需要
Apple Developer ID 证书并执行 `codesign` / `notarytool` 公证。

## 架构

默认按当前机器架构构建。构建 Universal 版本需要 Universal 的 Qt：

```bash
CMAKE_ARGS='-DCMAKE_OSX_ARCHITECTURES=arm64;x86_64' ./macos/build-macos.sh
```

