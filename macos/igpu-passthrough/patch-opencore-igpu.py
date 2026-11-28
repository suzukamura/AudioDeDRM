#!/usr/bin/env python3
"""Inject the Intel iGPU platform-id into OSX-KVM's OpenCore config.plist."""
import argparse
import plistlib
import shutil
import sys
from pathlib import Path

VARIANTS = {
    # Kaby Lake-S HD 630 (8086:5912)
    "kbl": (bytes.fromhex("00001259"), bytes.fromhex("12590000")),
    # Coffee Lake UHD 630 (8086:3E9B), fallback if KBL frame buffer is black
    "uhd": (bytes.fromhex("00009B3E"), bytes.fromhex("9B3E0000")),
}


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--config", default="OpenCore/config.plist")
    parser.add_argument("--variant", choices=sorted(VARIANTS), default="kbl")
    args = parser.parse_args()

    path = Path(args.config).expanduser()
    if not path.is_file():
        print(f"not found: {path}", file=sys.stderr)
        return 1

    with path.open("rb") as handle:
        data = plistlib.load(handle)

    platform_id, device_id = VARIANTS[args.variant]
    props = data.setdefault("DeviceProperties", {}).setdefault("Add", {})
    entry = props.setdefault("PciRoot(0x0)/Pci(0x2,0x0)", {})
    entry["AAPL,ig-platform-id"] = platform_id
    entry["device-id"] = device_id

    backup = path.with_suffix(path.suffix + ".before-igpu")
    if not backup.exists():
        shutil.copy2(path, backup)
    with path.open("wb") as handle:
        plistlib.dump(data, handle, sort_keys=False)
    print(f"patched {path} ({args.variant})")
    print(f"backup: {backup}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
