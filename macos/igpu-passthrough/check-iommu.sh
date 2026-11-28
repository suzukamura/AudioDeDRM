#!/usr/bin/env bash
set -u
GPU="${GPU:-0000:00:02.0}"
echo "== kernel cmdline =="
cat /proc/cmdline
echo "== IOMMU groups =="
if [[ -d /sys/kernel/iommu_groups ]] && [[ -n "$(ls -A /sys/kernel/iommu_groups 2>/dev/null)" ]]; then
    echo "groups: $(find /sys/kernel/iommu_groups -mindepth 1 -maxdepth 1 -type d | wc -l)"
else
    echo "IOMMU 未启用（没有 iommu_groups）"
fi
echo "== iGPU =="
lspci -nnk -s "$GPU"
GROUP_LINK="$(readlink -f "/sys/bus/pci/devices/$GPU/iommu_group" 2>/dev/null || true)"
echo "iommu_group: ${GROUP_LINK:-none}"
if [[ -n "$GROUP_LINK" && -d "$GROUP_LINK/devices" ]]; then
    echo "group devices:"
    for dev in "$GROUP_LINK"/devices/*; do
        [[ -e "$dev" ]] || continue
        printf '  %s %s\n' "$(basename "$dev")" "$(lspci -n -s "$(basename "$dev")" | cut -d' ' -f3-)"
    done
else
    echo "group 内设备不可读；若 IOMMU 已开，检查 DMAR/BIOS。"
fi
DRIVER="$(basename "$(readlink -f "/sys/bus/pci/devices/$GPU/driver" 2>/dev/null)" 2>/dev/null || true)"
echo "driver: ${DRIVER:-none}"
if [[ "$DRIVER" == "vfio-pci" ]]; then
    echo "OK: iGPU 已绑定 vfio-pci。"
elif [[ "$DRIVER" == "i915" ]]; then
    echo "当前仍由宿主的 i915 占用；运行 OpenCore-Boot-igpu.sh 时会临时解绑。"
else
    echo "警告：iGPU 当前没有驱动或绑定异常。"
fi
