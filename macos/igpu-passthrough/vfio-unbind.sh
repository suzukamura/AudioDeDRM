#!/usr/bin/env bash
# Return the iGPU to i915 and restart the display manager.
set -u
if [[ ${EUID} -ne 0 ]]; then
    echo "请用 root 运行：sudo $0" >&2
    exit 1
fi
GPU="${GPU:-0000:00:02.0}"
GPU_ID="${GPU_ID:-8086:5912}"
if [[ -e "/sys/bus/pci/drivers/vfio-pci/unbind" ]]; then
    echo "$GPU" > /sys/bus/pci/drivers/vfio-pci/unbind 2>/dev/null || true
fi
echo "$GPU_ID" > /sys/bus/pci/drivers/vfio-pci/remove_id 2>/dev/null || true
echo 1 > /sys/bus/pci/rescan 2>/dev/null || true
modprobe i915 2>/dev/null || true
if [[ -e "/sys/bus/pci/drivers/i915/bind" ]]; then
    echo "$GPU" > /sys/bus/pci/drivers/i915/bind 2>/dev/null || true
fi
systemctl start display-manager.service 2>/dev/null || true
echo "iGPU 已尝试归还 i915，显示管理器已启动。"
