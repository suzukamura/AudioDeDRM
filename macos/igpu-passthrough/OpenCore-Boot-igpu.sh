#!/usr/bin/env bash
# Boot OSX-KVM with the host's only Intel iGPU passed through via VFIO.
# The host display manager is stopped for the VM's lifetime and restarted on exit.
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
OSX_KVM_DIR="${OSX_KVM_DIR:-$HOME/OSX-KVM}"
GPU="${GPU:-0000:00:02.0}"
USB_DEVICE="${USB_DEVICE:-2717:5055}"   # Xiaomi wireless keyboard/mouse combo
XVGA="${XVGA:-0}"

if [[ ${EUID} -ne 0 ]]; then
    echo "请用 root 运行：sudo OSX_KVM_DIR=$OSX_KVM_DIR $0" >&2
    exit 1
fi
for f in OpenCore/OpenCore.qcow2 OVMF_CODE_4M.fd OVMF_VARS-1920x1080.fd mac_hdd_ng.img; do
    if [[ ! -e "$OSX_KVM_DIR/$f" ]]; then
        echo "缺少 $OSX_KVM_DIR/$f；先按 OSX-KVM 文档准备安装盘/磁盘。" >&2
        exit 1
    fi
done

"$SCRIPT_DIR/vfio-bind.sh"
cleanup() {
    "$SCRIPT_DIR/vfio-unbind.sh" || true
}
trap cleanup EXIT INT TERM

ARGS=(
  -enable-kvm -m 8192
  -cpu host,kvm=on,+invtsc,vmware-cpuid-freq=on
  -machine q35,accel=kvm,kernel_irqchip=on
  -smp 4,cores=2,sockets=1
  -device qemu-xhci,id=xhci
  -device usb-kbd,bus=xhci.0
  -device usb-tablet,bus=xhci.0
  -device isa-applesmc,osk="ourhardworkbythesewordsguardedpleasedontsteal(c)AppleComputerInc"
  -drive if=pflash,format=raw,readonly=on,file="$OSX_KVM_DIR/OVMF_CODE_4M.fd"
  -drive if=pflash,format=raw,file="$OSX_KVM_DIR/OVMF_VARS-1920x1080.fd"
  -smbios type=2
  -device ich9-intel-hda -device hda-duplex
  -device ich9-ahci,id=sata
  -drive id=OpenCoreBoot,if=none,snapshot=on,format=qcow2,file="$OSX_KVM_DIR/OpenCore/OpenCore.qcow2"
  -device ide-hd,bus=sata.2,drive=OpenCoreBoot
  -drive id=MacHDD,if=none,file="$OSX_KVM_DIR/mac_hdd_ng.img",format=qcow2
  -device ide-hd,bus=sata.4,drive=MacHDD
  -netdev user,id=net0,hostfwd=tcp::2222-:22
  -device virtio-net-pci,netdev=net0,mac=52:54:00:c9:18:27
  -vga none
  -display none
  -monitor unix:/tmp/audiodedrm-osx-monitor.sock,server=on,wait=off
)

if [[ -f "$OSX_KVM_DIR/BaseSystem.img" ]]; then
    ARGS+=(
      -drive id=InstallMedia,if=none,file="$OSX_KVM_DIR/BaseSystem.img",format=raw
      -device ide-hd,bus=sata.3,drive=InstallMedia
    )
fi

if [[ -n "$USB_DEVICE" ]]; then
    VID="${USB_DEVICE%%:*}"
    PID="${USB_DEVICE##*:}"
    ARGS+=(-device "usb-host,bus=xhci.0,vendorid=0x${VID},productid=0x${PID}")
fi

if [[ "$XVGA" == "1" ]]; then
    ARGS+=(-device "vfio-pci,host=${GPU},x-vga=on")
else
    ARGS+=(-device "vfio-pci,host=${GPU}")
fi

echo "iGPU: $GPU  USB: ${USB_DEVICE:-none}  x-vga: $XVGA"
echo "宿主显示管理器已停止；VM 退出后自动恢复。"
qemu-system-x86_64 "${ARGS[@]}"
