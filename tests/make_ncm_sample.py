#!/usr/bin/env python3
"""Create a synthetic NCM file for tests (no copyrighted audio).

Uses openssl for AES-128-ECB.  The layout and key stream follow
unlock-music's ncm.ts; the audio is passed in as a plain file.
"""
import pathlib
import struct
import subprocess
import sys

CORE_KEY = bytes.fromhex("687a4852416d736f356b496e62617857")
MAGIC = b"CTENFDAM"

def key_stream(key: bytes) -> bytes:
    box = bytearray(range(256))
    j = 0
    for i in range(256):
        j = (box[i] + j + key[i % len(key)]) & 0xFF
        box[i], box[j] = box[j], box[i]
    out = bytearray(256)
    for i in range(256):
        idx = (i + 1) & 0xFF
        si = box[idx]
        sj = box[(idx + si) & 0xFF]
        out[i] = box[(si + sj) & 0xFF]
    return bytes(out)

def main() -> int:
    src, dst = pathlib.Path(sys.argv[1]), pathlib.Path(sys.argv[2])
    audio = src.read_bytes()
    key = bytes((i * 7 + 3) & 0xFF for i in range(32))
    plain = b"neteasecloudmusic" + key
    cipher = subprocess.run(
        ["openssl", "enc", "-aes-128-ecb", "-nosalt", "-K", CORE_KEY.hex()],
        input=plain, capture_output=True, check=True).stdout
    cipher = bytes(b ^ 0x64 for b in cipher)

    stream = key_stream(key)
    encrypted_audio = bytes(b ^ stream[i & 0xFF] for i, b in enumerate(audio))

    out = bytearray(MAGIC)
    out += b"\x00\x00"
    out += struct.pack("<I", len(cipher)) + cipher
    out += struct.pack("<I", 0)          # metadata length
    out += b"\x00" * 5                   # CRC32 + image version
    out += struct.pack("<I", 0)          # cover frame length
    out += struct.pack("<I", 0)          # image length
    out += encrypted_audio
    dst.write_bytes(out)
    print(f"wrote {dst} ({len(out)} bytes)")
    return 0

if __name__ == "__main__":
    raise SystemExit(main())
