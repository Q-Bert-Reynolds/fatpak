#!/usr/bin/env python3
"""modules/lib/png.c against PIL and img2rgbds.py (notes/IMAGE_VIEWER.md, phase 1).

Builds tests/test_png.c natively and runs it on:
- every PNG under beisbolgb's img/ (BEISBOLGB, default
  ~/Projects/beisbol/beisbolgb): the pixels must be PIL's, the tiles and palette map gb_encode's;
- PNGs written here: every filter, depth and colour type it reads, IDAT split into many chunks,
  odd sizes, the largest image; and damaged or unsupported files, which must stop with the right code.
Needs python3 with PIL and a C compiler.
"""
import io
import os
import random
import struct
import subprocess
import sys
import tempfile
import zlib

from PIL import Image

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
BEISBOLGB = os.environ.get("BEISBOLGB", os.path.expanduser("~/Projects/beisbol/beisbolgb"))
OK, BAD, TRUNCATED, UNSUPPORTED, TOO_BIG = "OK", "ERR 1", "ERR 3", "ERR 4", "ERR 5"

failures = []


def check(cond, what):
    if not cond:
        failures.append(what)
        print("FAIL", what)


def build(folder):
    binary = os.path.join(folder, "test_png")
    subprocess.check_call([os.environ.get("CC", "cc"), "-std=c99", "-O1", "-Wall", "-Wextra",
                           "-Wno-unused-parameter", os.path.join(ROOT, "tests/test_png.c"),
                           os.path.join(ROOT, "modules/lib/png.c"), os.path.join(ROOT, "modules/lib/pngpix.c"), os.path.join(ROOT, "modules/lib/pngtile.c"), os.path.join(ROOT, "modules/lib/pngcrc.c"),
                           os.path.join(ROOT, "modules/git/git_inflate.c"), "-o", binary])
    return binary


def run(binary, folder, data):
    path = os.path.join(folder, "in.png")
    with open(path, "wb") as f:
        f.write(data)
    out = subprocess.run([binary, path], capture_output=True, text=True, check=True).stdout
    lines = out.split("\n")
    result = {"status": lines[0] if lines[0].startswith("ERR") else "OK", "head": lines[0]}
    for line in lines[1:]:
        if line[:2] in ("S ", "T ", "P "):
            result[line[0]] = line[2:]
    return result


def expected_samples(img):
    if img.mode in ("LA", "RGB", "RGBA"):
        return "".join("%02x" * len(p) % p for p in img.getdata())
    return "".join("%02x" % p for p in img.getdata())


def expected_tiles(img):
    """gb_encode's tiles and palette map (img2rgbds.py, imported from beisbolgb)."""
    if img.mode == "P" and len(img.getpalette()) < 768:  # (it reads the palette 4 entries at a time)
        img = img.copy()
        img.putpalette((img.getpalette() + [0] * 768)[:768])
    rows, cols, hex_vals, colors, palettemap = gb_encode(img)
    pals = "".join(ch for ch in palettemap.replace("DB", "") if ch.isdigit())
    return "".join(hex_vals).lower(), pals


def compare(binary, folder, name, data, img):
    got = run(binary, folder, data)
    check(got["status"] == OK, "%s: %s" % (name, got["head"]))
    if got["status"] != OK:
        return
    check(got.get("S") == expected_samples(img), name + ": pixels differ from PIL's")
    if img.mode == "1":
        img = img.convert("L")  # (gb_encode reads 0/255 either way)
    tiles, pals = expected_tiles(img)
    check(got.get("T") == tiles, name + ": tiles differ from gb_encode's")
    if img.mode == "P":
        check(got.get("P") == pals, name + ": palette map differs from gb_encode's")


# --- PNGs written here ---------------------------------------------------------------------------

def chunk(kind, body, crc_xor=0):
    return struct.pack(">I", len(body)) + kind + body + struct.pack(">I", zlib.crc32(kind + body) ^ crc_xor)


def unfiltered_rows(width, height, ctype, depth, rng):
    channels = {2: 3, 4: 2, 6: 4}.get(ctype, 1)
    stride = (width * depth * channels + 7) // 8
    rows = []
    for y in range(height):
        # runs and noise, so every filter has something to do
        row = bytearray(rng.randrange(256) if rng.random() < 0.5 else (y * 7 + x // 3) & 255 for x in range(stride))
        rows.append(bytes(row))
    return rows, stride, channels if depth == 8 else 1


def filter_row(kind, row, prev, bpp):
    out = bytearray([kind])
    for i, x in enumerate(row):
        a = row[i - bpp] if i >= bpp else 0
        b = prev[i]
        c = prev[i - bpp] if i >= bpp else 0
        if kind == 0: p = 0
        elif kind == 1: p = a
        elif kind == 2: p = b
        elif kind == 3: p = (a + b) // 2
        else:
            pa, pb, pc = abs(b - c), abs(a - c), abs(a + b - 2 * c)
            p = a if pa <= pb and pa <= pc else b if pb <= pc else c
        out.append((x - p) & 255)
    return bytes(out)


def write_png(width, height, ctype, depth, rng, filters=(0, 1, 2, 3, 4), split=0, palette=None, before=(),
              ihdr_extra=None, rows=None, data_hook=None, crc_ihdr=0, crc_idat=0, end=True):
    made, stride, bpp = unfiltered_rows(width, height, ctype, depth, rng)
    rows = made if rows is None else rows
    if ctype == 3 and depth == 8 and palette:  # keep indices inside the palette (PIL checks them)
        n = len(palette) // 3
        rows = [bytes(v % n for v in r) for r in rows]
    raw = b""
    prev = bytes(stride)
    for y, row in enumerate(rows):
        raw += filter_row(filters[y % len(filters)], row, prev, bpp)
        prev = row
    data = zlib.compress(raw, 9)
    if data_hook:
        data = data_hook(data)
    ihdr = struct.pack(">IIBBBBB", width, height, depth, ctype, 0, 0, 0) if ihdr_extra is None else ihdr_extra
    out = b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", ihdr, crc_ihdr)
    for c in before:
        out += c
    if palette:
        out += chunk(b"PLTE", palette)
    if split:
        parts = [data[i:i + split] for i in range(0, len(data), split)]
        for i, p in enumerate(parts):
            out += chunk(b"IDAT", p, crc_idat if i == len(parts) - 1 else 0)
    else:
        out += chunk(b"IDAT", data, crc_idat)
    if end:
        out += chunk(b"IEND", b"")
    return out


def palette_of(n):
    return bytes(random.Random(n).randrange(256) for _ in range(3 * n))


def test_written(binary, folder):
    rng = random.Random(1)
    formats = [(0, 1), (0, 2), (0, 4), (0, 8), (3, 1), (3, 2), (3, 4), (3, 8), (4, 8), (2, 8), (6, 8)]
    for ctype, depth in formats:
        for width, height in [(8, 8), (16, 24), (13, 5), (256, 16)]:
            pal = palette_of(min(1 << depth, 32)) if ctype == 3 else None
            data = write_png(width, height, ctype, depth, rng, palette=pal)
            img = Image.open(io.BytesIO(data))
            img.load()
            compare(binary, folder, "written %d/%d %dx%d" % (ctype, depth, width, height), data, img)
    for f in range(5):  # each filter on every row
        for ctype in (4, 2, 6):
            data = write_png(64, 16, ctype, 8, rng, filters=(f,))
            compare(binary, folder, "filter %d, type %d" % (f, ctype), data, Image.open(io.BytesIO(data)))
    data = write_png(256, 256, 6, 8, rng, split=8192)
    compare(binary, folder, "256x256 RGBA", data, Image.open(io.BytesIO(data)))
    data = write_png(16, 8, 2, 8, rng, palette=palette_of(7))
    compare(binary, folder, "RGB with a suggested palette", data, Image.open(io.BytesIO(data)))
    data = write_png(40, 40, 0, 8, rng, split=1)
    compare(binary, folder, "IDAT a byte a chunk", data, Image.open(io.BytesIO(data)))
    data = write_png(40, 40, 3, 4, rng, split=7, palette=palette_of(16), before=[chunk(b"tEXt", b"Comment\0hi"), chunk(b"abCd", b"xyz")])
    compare(binary, folder, "ancillary chunks, split IDAT", data, Image.open(io.BytesIO(data)))
    data = write_png(256, 256, 4, 8, rng, split=8192)
    compare(binary, folder, "256x256 grey + alpha", data, Image.open(io.BytesIO(data)))
    big = write_png(256, 256, 4, 8, rng)
    check(len(big) > 65536, "the noise compressed too well")
    expect_status = run(binary, folder, big)["status"]
    check(expect_status == UNSUPPORTED, "a chunk of 64 KiB or more: %s" % expect_status)

    def expect(name, status, data):
        got = run(binary, folder, data)
        check(got["status"] == status, "%s: %s, not %s" % (name, got["head"], status))

    good = write_png(24, 16, 0, 8, rng)
    expect("not a PNG", BAD, b"GIF89a" + good[6:])
    for cut in [4, 20, 40, len(good) // 2, len(good) - 13, len(good) - 1]:
        expect("cut at %d" % cut, TRUNCATED, good[:cut])
    expect("no IEND", TRUNCATED, write_png(24, 16, 0, 8, rng, end=False))
    expect("IHDR CRC", BAD, write_png(24, 16, 0, 8, rng, crc_ihdr=1))
    expect("IDAT CRC", BAD, write_png(24, 16, 0, 8, rng, crc_idat=0x100))
    expect("split IDAT's last CRC", BAD, write_png(24, 16, 0, 8, rng, split=5, crc_idat=1))
    expect("ancillary CRC", BAD, write_png(24, 16, 0, 8, rng, before=[chunk(b"tEXt", b"a\0b", 4)]))
    expect("RGB 16 bits", UNSUPPORTED, write_png(8, 8, 2, 16, rng))
    expect("RGBA 4 bits", BAD, write_png(8, 8, 6, 4, rng))
    expect("16 bits", UNSUPPORTED, write_png(8, 8, 0, 16, rng))
    expect("interlaced", UNSUPPORTED, write_png(8, 8, 0, 8, rng, ihdr_extra=struct.pack(">IIBBBBB", 8, 8, 8, 0, 0, 0, 1)))
    expect("257 wide", UNSUPPORTED, write_png(257, 8, 0, 8, rng))
    expect("unknown critical chunk", UNSUPPORTED, write_png(8, 8, 0, 8, rng, before=[chunk(b"ABCD", b"")]))
    expect("bad depth", BAD, write_png(8, 8, 3, 3, rng, ihdr_extra=struct.pack(">IIBBBBB", 8, 8, 3, 3, 0, 0, 0)))
    expect("indexed without PLTE", BAD, write_png(8, 8, 3, 8, rng))
    expect("PLTE in a grey image", BAD, write_png(8, 8, 0, 8, rng, palette=palette_of(4)))
    expect("too many palette entries", BAD, write_png(8, 8, 3, 2, rng, palette=palette_of(5)))
    rows, _, _ = unfiltered_rows(24, 16, 0, 8, rng)
    expect("a row short", BAD, write_png(24, 16, 0, 8, rng, rows=rows[:-1]))
    expect("a row over", TOO_BIG, write_png(24, 16, 0, 8, rng, rows=rows + rows[:1]))
    expect("filter 5", BAD, write_png(24, 16, 0, 8, rng, data_hook=lambda d: zlib.compress(b"\x05" + zlib.decompress(d)[1:])))
    expect("bad zlib", BAD, write_png(24, 16, 0, 8, rng, data_hook=lambda d: d[:2] + bytes(b ^ 0x55 for b in d[2:])))
    expect("bad Adler-32", BAD, write_png(24, 16, 0, 8, rng, data_hook=lambda d: d[:-1] + bytes([d[-1] ^ 1])))


def test_reference(binary, folder):
    count = 0
    for top, _, names in os.walk(os.path.join(BEISBOLGB, "img")):
        for name in sorted(names):
            if not name.endswith(".png"):
                continue
            path = os.path.join(top, name)
            img = Image.open(path)
            if img.mode not in ("L", "LA", "P", "RGB", "RGBA"):
                continue
            img.load()
            with open(path, "rb") as f:
                compare(binary, folder, os.path.relpath(path, BEISBOLGB), f.read(), img)
            count += 1
    check(count >= 200, "only %d reference PNGs found under %s" % (count, BEISBOLGB))
    print("%d reference PNGs" % count)


if __name__ == "__main__":
    # img2rgbds.py's gb_encode, as the game's build uses it (it reads its helpers relative to beisbolgb)
    sys.path.insert(0, BEISBOLGB)
    here = os.getcwd()
    os.chdir(BEISBOLGB)
    from img2rgbds import gb_encode
    os.chdir(here)
    with tempfile.TemporaryDirectory() as folder:
        binary = build(folder)
        test_written(binary, folder)
        test_reference(binary, folder)
    print("%d failures" % len(failures) if failures else "png: all passed")
    sys.exit(1 if failures else 0)
