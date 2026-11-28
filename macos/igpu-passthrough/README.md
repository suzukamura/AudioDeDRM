# OSX-KVM 核显直通（单 GPU 热切换）

本目录是针对当前机器的实验性配置，不是通用一键脚本。

## 当前硬件事实

- Intel Core i3-7350K（2 核 4 线程，VT-x、AVX2）
- **只有一块 GPU**：Intel HD 630 `8086:5912`，PCI `0000:00:02.0`
- 宿主当前由 `i915` 驱动这块 iGPU，Plasma 登录管理器正在使用
- ACPI 有 `DMAR`，说明 BIOS 的 VT-d 已打开；但内核当前没有启用 IOMMU
  （`/sys/kernel/iommu_groups` 为空）
- `sshd` 已运行，当前地址 `192.168.31.183`
- USB 无线键鼠：`2717:5055`

因为只有一块 GPU，直通时宿主会失去显示；配置采用“启动 VM 时临时解绑 i915，
VM 退出后重新绑定并重启显示管理器”的方式，避免把系统永久搞成无头。

## ⚠️ 重要限制

1. **必须用 root 执行**。当前会话的 `sudo` 需要密码，因此这些脚本尚未实际应用。
2. 启用 IOMMU 后需要重启；重启会终止当前图形会话/本 agent。
3. macOS 对桌面版 Kaby Lake HD 630 的支持并不保证；可能需要
   WhateverGreen + platform-id spoof，仍可能黑屏。安装阶段建议先用原版
   `OpenCore-Boot.sh`（emulated VGA + VNC）装好系统，再尝试 iGPU 启动。
4. 单 GPU 直通需要从另一台设备 SSH 进来操作；VM 运行时物理显示器接主机 iGPU，
   会显示 macOS，键鼠被直通给 macOS。
5. 在非 Apple 硬件上运行 macOS 请自行确认 Apple EULA。

## 步骤

### 1. 启用 IOMMU（一次性）

```bash
sudo ./setup-host.sh
sudo reboot
```

脚本只添加：

```text
intel_iommu=on iommu=pt
```

并把 `vfio` 驱动加入 initramfs；**不会**在开机时抢走 iGPU，所以宿主仍能正常进桌面。

重启后：

```bash
./check-iommu.sh
```

确认：

- `/sys/kernel/iommu_groups` 非空；
- `0000:00:02.0` 的 group 只包含 iGPU（如果 group 里还有 PCH/USB 控制器，
  单设备直通会很麻烦，需要 ACS override，风险更高）。

### 2. 准备 OSX-KVM

```bash
git clone https://github.com/kholia/OSX-KVM.git ~/OSX-KVM
cd ~/OSX-KVM
./fetch-macOS-v2.py --shortname monterey   # HD 630 兼容性通常比 Sonoma 好
qemu-img create -f qcow2 mac_hdd_ng.img 80G
qemu-img convert BaseSystem.dmg -O raw BaseSystem.img
```

先用原版脚本安装 macOS（VNC/模拟显卡）：

```bash
./OpenCore-Boot.sh
```

装完并能从硬盘启动后，再尝试直通。

### 3. 给 OpenCore 注入 iGPU 属性

```bash
python3 ~/AudioDeDRM/macos/igpu-passthrough/patch-opencore-igpu.py \
  --config ~/OSX-KVM/OpenCore/config.plist --variant kbl
```

默认写入：

- `AAPL,ig-platform-id = 00001259`
- `device-id = 12590000`

如果黑屏，可试 `--variant uhd`，或在 OpenCore boot-args 加 `-igfxvesa` 先确认能出画面。
OpenCore 里需要启用 `Lilu.kext` 与 `WhateverGreen.kext`（OSX-KVM 默认包含）。

### 4. 启动直通 VM

从**另一台电脑** SSH：

```bash
ssh suzuka@192.168.31.183
sudo OSX_KVM_DIR=$HOME/OSX-KVM ~/AudioDeDRM/macos/igpu-passthrough/OpenCore-Boot-igpu.sh
```

脚本会：

1. 停止 `display-manager.service`；
2. 解绑 `i915`，把 `0000:00:02.0` 绑定到 `vfio-pci`；
3. 用 `-vga none -display none` 启动 QEMU，iGPU 输出到物理显示器；
4. 把小米无线键鼠 `2717:5055` 直通给 macOS；
5. QEMU 退出后自动解绑 vfio、重新绑定 i915、重启显示管理器。

可用环境变量：

```bash
USB_DEVICE=2717:5055   # 改成自己的 lsusb 设备，置空则不直通 USB
XVGA=1                 # 尝试 vfio x-vga=on（部分固件需要）
GPU=0000:00:02.0
```

如果 QEMU 启动失败，脚本会恢复宿主显示；如果 SSH 断了，等 30 秒用物理显示器/
键盘重启，GRUB 里可临时删掉 `intel_iommu=on` 进入系统。

## 恢复宿主

```bash
sudo ./restore-host.sh
sudo reboot
```

或直接在 GRUB 里删除 `intel_iommu=on iommu=pt`。

## 故障排查

- `check-iommu.sh` 显示 groups 为空：内核参数未生效，检查 `grubby --info=ALL`、
  是否重启到正确内核。
- `vfio-bind.sh` 报设备忙：Plasma 会话仍占用 iGPU；从 SSH 停止显示管理器/会话后重试，
  不要在图形终端里直接跑。
- QEMU 报 `VFIO_MAP_DMA`/`not a group`：IOMMU 没开或设备不在独立 group。
- macOS 黑屏但有声音/SSH：GPU 驱动没起来，换 platform-id、加 `-igfxvesa`，
  或回退到 emulated VGA。
- 想先验证直通是否工作：用 Linux Live VM + `vfio-pci` 比 macOS 更容易排错。
