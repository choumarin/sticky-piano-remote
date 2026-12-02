#!/usr/bin/env python3
"""Convert the render harness's PBM P4 output to the committed mockup PNGs.

stdlib-only (zlib + struct). Upscales 2x nearest like the device previews.
Usage: pbm2png.py <in.pbm> <out.png> [scale]
"""
import struct
import sys
import zlib


def pbm_to_png(src, dst, scale=2):
    data = open(src, "rb").read()
    # parse P4 header (mw: whitespace-separated magic, width, height, single whitespace)
    parts = data.split(b"\n", 2)
    if parts[0].strip() != b"P4":
        sys.exit(f"{src}: not PBM P4")
    # width/height may share a line or be separate lines; parse tokens generically
    rest = parts[1] + b"\n" + parts[2]
    tokens, pos = [], 0
    while len(tokens) < 2:
        while pos < len(rest) and rest[pos : pos + 1].isspace():
            pos += 1
        start = pos
        while pos < len(rest) and not rest[pos : pos + 1].isspace():
            pos += 1
        tokens.append(int(rest[start:pos]))
    w, h = tokens
    pos += 1  # exactly one whitespace after height
    raster = data[len(data) - (w + 7) // 8 * h :]
    assert len(raster) == (w + 7) // 8 * h, "raster size mismatch"

    # expand to raw rows, upscale 2x nearest (0=black, 255=white in PNG gray);
    # PNG scanlines each start with a filter byte (0 = none)
    ow, oh = w * scale, h * scale
    raw = bytearray()
    stride = w // 8
    for y in range(h):
        row = bytearray()
        for b in raster[y * stride : (y + 1) * stride]:
            for bit in range(7, -1, -1):
                row.extend((0 if (b >> bit) & 1 else 255,) * scale)
        scanline = b"\x00" + bytes(row)  # scanline = filter byte + ow bytes
        raw += scanline * scale          # duplicate vertically, too

    def chunk(tag, payload):
        c = struct.pack(">I", len(payload)) + tag + payload
        return c + struct.pack(">I", zlib.crc32(tag + payload) & 0xFFFFFFFF)

    ihdr = struct.pack(">IIBBBBB", ow, oh, 8, 0, 0, 0, 0)
    idat = zlib.compress(bytes(raw), 9)
    png = (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", ihdr) + chunk(b"IDAT", idat)
           + chunk(b"IEND", b""))
    open(dst, "wb").write(png)
    print(f"{dst}: {ow}x{oh}")


if __name__ == "__main__":
    pbm_to_png(*sys.argv[1:])
