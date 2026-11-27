#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Create a synthetic KGM / KGMA / VPR file from a plain audio file.

This is the inverse of the decryption implemented in AudioDeDRM.  It exists so
the app and its unit tests can be exercised without shipping any real encrypted
material.  The constants are parsed from src/core/kgmtables.h so there is only
one source of truth.

Usage:
    python3 tests/make_sample.py track.mp3 track.kgm
    python3 tests/make_sample.py track.ogg track.vpr --vpr
"""

from __future__ import annotations

import argparse
import pathlib
import re
import struct
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
TABLES = ROOT / "src" / "core" / "kgmtables.h"
MASK = ROOT / "resources" / "kgm.mask"

HEADER_LENGTH = 0x400


def parse_array(text: str, name: str) -> bytes:
    start = text.index(name)
    brace = text.index("{", start)
    end = text.index("}", brace)
    block = text[brace:end]
    values = [int(value, 16) for value in re.findall(r"0x[0-9A-Fa-f]+", block)]
    return bytes(values)


def fold(value: int) -> int:
    return (value ^ ((value & 0x0F) << 4)) & 0xFF


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("input", type=pathlib.Path, help="plain audio file (mp3/flac/ogg/...)")
    parser.add_argument("output", type=pathlib.Path, help="encrypted output file")
    parser.add_argument("--vpr", action="store_true", help="produce a VPR container")
    args = parser.parse_args()

    tables = TABLES.read_text(encoding="utf-8")
    kgm_header = parse_array(tables, "kKgmHeader")
    vpr_header = parse_array(tables, "kVprHeader")
    vpr_mask_diff = parse_array(tables, "kVprMaskDiff")
    predefined = parse_array(tables, "kMaskPredefined")
    mask = MASK.read_bytes()

    audio = args.input.read_bytes()
    if not audio:
        print("error: empty input", file=sys.stderr)
        return 2
    if len(audio) > len(mask) * 16:
        print(f"error: audio too large ({len(audio)} bytes, max {len(mask) * 16})", file=sys.stderr)
        return 2

    # The container stores 16 key bytes at 0x1c; the reference decoder uses a
    # 17-byte buffer whose last byte remains zero.
    key = bytes((0x40 + 7 * i) & 0xFF for i in range(16)) + b"\x00"
    header = bytearray(HEADER_LENGTH)
    header[:16] = vpr_header if args.vpr else kgm_header
    struct.pack_into("<I", header, 0x10, HEADER_LENGTH)
    header[0x1C:0x2C] = key[:16]

    out = bytearray(header)
    append = out.append
    for i, byte in enumerate(audio):
        mask_byte = fold(predefined[i % 272] ^ mask[i >> 4])
        plain = byte ^ (vpr_mask_diff[i % 17] if args.vpr else 0)
        med = fold(plain ^ mask_byte)
        append(key[i % 17] ^ med)

    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_bytes(out)
    print(f"wrote {args.output} ({len(out)} bytes, audio {len(audio)} bytes)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
