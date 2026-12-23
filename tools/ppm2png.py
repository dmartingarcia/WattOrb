#!/usr/bin/env python3
"""PPM screenshots from test_render to PNG, cut round like the panel. Usage: ppm2png.py SRC_DIR DST_DIR"""
import struct
import sys
import zlib
from pathlib import Path


def chunk(tag, body):
    return struct.pack(">I", len(body)) + tag + body + struct.pack(">I", zlib.crc32(tag + body))


def round_rows(src: Path):
    _, size, _, pix = src.read_bytes().split(b"\n", 3)
    w, h = (int(v) for v in size.split())
    border = 8
    side = w + 2 * border
    c = (side - 1) / 2
    rows = bytearray()
    for y in range(side):
        rows.append(0)
        for x in range(side):
            d = ((x - c) ** 2 + (y - c) ** 2) ** 0.5
            alpha = max(0.0, min(1.0, side / 2 - d))
            i, j = x - border, y - border
            if d <= w / 2 and 0 <= i < w and 0 <= j < h:
                rgb = pix[(j * w + i) * 3:(j * w + i) * 3 + 3]
            else:
                rgb = b"\x2b\x2d\x33"  # bezel
            rows += rgb + bytes([round(alpha * 255)])
    return side, zlib.compress(bytes(rows), 9)


def write(frames, dst: Path, delay_ms=80):
    """One frame: plain PNG. Several: APNG looping forever."""
    images = [round_rows(f) for f in frames]
    side = images[0][0]
    png = b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", side, side, 8, 6, 0, 0, 0))
    if len(images) > 1:
        png += chunk(b"acTL", struct.pack(">II", len(images), 0))
    seq = 0
    for n, (_, data) in enumerate(images):
        if len(images) > 1:
            png += chunk(b"fcTL", struct.pack(">IIIIIHHBB", seq, side, side, 0, 0, delay_ms, 1000, 0, 0))
            seq += 1
        if n == 0:
            png += chunk(b"IDAT", data)
        else:
            png += chunk(b"fdAT", struct.pack(">I", seq) + data)
            seq += 1
    dst.write_bytes(png + chunk(b"IEND", b""))


if __name__ == "__main__":
    out = Path(sys.argv[2])
    out.mkdir(parents=True, exist_ok=True)
    screens = {}
    for f in sorted(Path(sys.argv[1]).glob("*.ppm")):
        screens.setdefault(f.name.split(".")[0], []).append(f)
    for name, frames in screens.items():
        write(frames, out / (name + ".png"))
