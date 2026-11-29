#!/usr/bin/env python3
"""Generate the synthetic Qishui CENC/PlayAuth test fixtures."""
import base64
import pathlib
import subprocess

KEY = "00112233445566778899aabbccddeeff"
KID = "0123456789abcdef0123456789abcdef"
ROOT = pathlib.Path(__file__).resolve().parent / "fixtures" / "qishui"


def popcount(value: int) -> int:
    return bin(value).count("1")


def make_playauth(key: str) -> str:
    # decodeSpade expects [base36 length][32 hex key][ignored bytes].
    plain = bytearray(b"w" + key.encode("ascii") + b"A" * 32)
    padding = 1
    inner = bytearray(len(plain))
    for i, value in enumerate(plain):
        chain = 0xFA if i == 0 else (0x55 if i == 1 else inner[i - 2])
        inner[i] = ((value + popcount(i) + 0x15) % 255) ^ chain
    first = inner[0] ^ inner[1] ^ (48 + padding)
    outer = bytes([first]) + bytes(inner) + bytes(padding)
    return base64.b64encode(outer).decode("ascii")


def main() -> int:
    ROOT.mkdir(parents=True, exist_ok=True)
    encrypted = ROOT / "sample-encrypted.mp4"
    subprocess.run(
        [
            "ffmpeg", "-hide_banner", "-loglevel", "error", "-y",
            "-f", "lavfi", "-i", "sine=frequency=440:duration=1",
            "-c:a", "aac", "-b:a", "64k",
            "-encryption_scheme", "cenc-aes-ctr",
            "-encryption_key", KEY, "-encryption_kid", KID,
            str(encrypted),
        ],
        check=True,
    )
    (ROOT / "sample.playauth").write_text(make_playauth(KEY) + "\n", encoding="ascii")
    print(f"wrote {encrypted} and sample.playauth")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
