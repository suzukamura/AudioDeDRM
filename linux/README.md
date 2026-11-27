# AudioDeDRM — Linux 版

本目录负责 Linux 构建、安装与发布；源码与资源在项目根目录共享。

## 构建

依赖：Qt 6.4+（Core/Gui/Widgets）、CMake 3.21+、C++20 编译器。

```bash
./linux/build-linux.sh
```

产物：

- 可执行文件：`linux/build/audiodedrm`
- 便携发布目录：`linux/dist/AudioDeDRM-<version>-linux-x86_64/`
- 压缩包：`linux/dist/AudioDeDRM-<version>-linux-x86_64.tar.gz`

## 安装

```bash
./linux/install.sh                  # 安装到 ~/.local
sudo ./linux/install.sh --system    # 安装到 /usr/local
./linux/install.sh --no-build       # 跳过构建，安装现有二进制
./linux/install.sh --uninstall      # 卸载
```

安装后运行 `audiodedrm`；命令行模式为 `audiodedrm --cli 文件...`。

Linux 版依赖系统 Qt 6 运行库；发布目录/压缩包适合在已安装 Qt 6 的桌面环境使用。
