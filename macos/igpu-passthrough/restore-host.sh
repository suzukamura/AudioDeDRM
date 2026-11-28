#!/usr/bin/env bash
# Remove the IOMMU/vfio boot settings and restore the host display.
set -euo pipefail
if [[ ${EUID} -ne 0 ]]; then
    echo "请用 root 运行：sudo $0" >&2
    exit 1
fi

ARGS="intel_iommu=on iommu=pt"
if command -v grubby >/dev/null 2>&1; then
    grubby --update-kernel=ALL --remove-args="$ARGS" || true
else
    sed -i 's/ intel_iommu=on//g; s/ iommu=pt//g' /etc/default/grub
    grub2-mkconfig -o /boot/grub2/grub.cfg
fi
rm -f /etc/dracut.conf.d/90-vfio-passthrough.conf
dracut -f --kver "$(uname -r)"
systemctl start display-manager.service 2>/dev/null || true
echo "已移除 IOMMU 参数，请重启使设置生效。"
