#!/usr/bin/env bash
# Enable IOMMU for single-GPU passthrough. Run as root; does not reboot.
set -euo pipefail

if [[ ${EUID} -ne 0 ]]; then
    echo "请用 root 运行：sudo $0" >&2
    exit 1
fi
if [[ ! -f /sys/firmware/acpi/tables/DMAR ]]; then
    echo "没有找到 DMAR：请先在 BIOS 打开 VT-d / Intel Virtualization Technology for Directed I/O。" >&2
    exit 1
fi

ARGS="intel_iommu=on iommu=pt"
BACKUP="/root/audiodedrm-igpu-backup-$(date +%Y%m%d-%H%M%S)"
mkdir -p "$BACKUP"
cp -a /etc/default/grub "$BACKUP/grub.default" 2>/dev/null || true
cp -a /etc/dracut.conf.d "$BACKUP/dracut.conf.d" 2>/dev/null || true

if command -v grubby >/dev/null 2>&1; then
    grubby --update-kernel=ALL --args="$ARGS"
else
    if ! grep -q 'intel_iommu=on' /etc/default/grub; then
        sed -i "s/^GRUB_CMDLINE_LINUX=\"\\(.*\\)\"/GRUB_CMDLINE_LINUX=\"\\1 $ARGS\"/" /etc/default/grub
    fi
    grub2-mkconfig -o /boot/grub2/grub.cfg
fi

cat > /etc/dracut.conf.d/90-vfio-passthrough.conf <<'DRACUT'
# AudioDeDRM iGPU passthrough: vfio modules must be in the initramfs
add_drivers+=" vfio vfio_iommu_type1 vfio_pci "
DRACUT
dracut -f --kver "$(uname -r)"

systemctl enable --now sshd 2>/dev/null || true
if command -v firewall-cmd >/dev/null 2>&1 && firewall-cmd --state >/dev/null 2>&1; then
    firewall-cmd --permanent --add-service=ssh >/dev/null 2>&1 || true
    firewall-cmd --reload >/dev/null 2>&1 || true
fi

echo "已写入内核参数：$ARGS"
echo "备份目录：$BACKUP"
echo "SSH：systemctl status sshd；当前地址：$(hostname -I | awk '{print $1}')"
echo
echo "下一步：sudo reboot"
echo "重启后运行：./check-iommu.sh"
echo "恢复宿主：sudo ./restore-host.sh"
