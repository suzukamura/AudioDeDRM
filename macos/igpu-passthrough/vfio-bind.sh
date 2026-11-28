#!/usr/bin/env bash
# Temporarily hand the only GPU to vfio-pci. Run as root from SSH.
set -euo pipefail
if [[ ${EUID} -ne 0 ]]; then
    echo "请用 root 运行：sudo $0" >&2
    exit 1
fi
GPU="${GPU:-0000:00:02.0}"
GPU_ID="${GPU_ID:-8086:5912}"
GROUP_LINK="$(readlink -f "/sys/bus/pci/devices/$GPU/iommu_group" 2>/dev/null || true)"
if [[ -z "$GROUP_LINK" || ! -d "$GROUP_LINK" ]]; then
    echo "iGPU 没有 IOMMU group：先运行 setup-host.sh 并重启。" >&2
    exit 1
fi

systemctl stop display-manager.service 2>/dev/null || true
sleep 2
modprobe vfio-pci
modprobe vfio_iommu_type1

CURRENT="$(basename "$(readlink -f "/sys/bus/pci/devices/$GPU/driver" 2>/dev/null)" 2>/dev/null || true)"
if [[ -n "$CURRENT" && "$CURRENT" != "vfio-pci" ]]; then
    echo "解绑 $CURRENT ..."
    echo "$GPU" > "/sys/bus/pci/drivers/$CURRENT/unbind" 2>/dev/null || true
fi

echo "$GPU_ID" > /sys/bus/pci/drivers/vfio-pci/new_id 2>/dev/null || true
echo "$GPU" > /sys/bus/pci/drivers/vfio-pci/bind 2>/dev/null || true
sleep 1

NOW="$(basename "$(readlink -f "/sys/bus/pci/devices/$GPU/driver" 2>/dev/null)" 2>/dev/null || true)"
if [[ "$NOW" != "vfio-pci" ]]; then
    echo "绑定失败，当前驱动：${NOW:-none}" >&2
    echo "如果设备忙，先退出桌面会话/停止显示管理器，再重试。" >&2
    systemctl start display-manager.service 2>/dev/null || true
    exit 1
fi
echo "OK: $GPU -> vfio-pci"
