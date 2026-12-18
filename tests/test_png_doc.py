#!/usr/bin/env python3
"""The PNG editor's document on a PC (notes/IMAGE_VIEWER.md): PNGLOAD.MOD, PNGSAVE.MOD, PNGEXP.MOD and PNGDO.MOD
(modules/pngload.c, pngsave.c, pngexp.c, pngdo.c, lib/png*.c) built natively with 16-bit ints and run by
tests/png_host.c, on beisbolgb's PNGs (greyscale, grey + alpha, indexed, RGB, RGBA; BEISBOLGB, default
~/Projects/beisbol/beisbolgb) and some made here.

- Loading: every cell's tile is gb_encode's, each different tile once, the palettes img2rgbds.py's.
- Saving: PIL reads the saved PNG as the original (mode, size, pixels, palette), its other chunks kept; read
  again it loads the same. A failed write or rename leaves the PNG as it was and no .tmp.
- REBUILD: the .tiles, .tilemap and .asm img2rgbds.py writes for an image in img/, players/, coaches/ or maps/,
  byte for byte (run here on a copy).
- Edits: a pixel painted, flips, rotation, shifts, the next palette and delete change the cell as PIL says;
  undo brings it back, redo again. RGB(A): colours and alpha kept through edits, more colours than the table
  holds keep their shades; a 256x256 RGBA image (rows in the add buffer) can't open while a large file is.
Needs python3 with PIL and gcc.
"""
import os
import re
import shutil
import struct
import subprocess
import sys
import tempfile
import zlib
from pathlib import Path

from PIL import Image

ROOT = Path(__file__).resolve().parent.parent
BUILD = ROOT / 'build/pngdoc'
HOST = BUILD / 'png_host'
BEISBOLGB = Path(os.environ.get('BEISBOLGB', os.path.expanduser('~/Projects/beisbol/beisbolgb')))
STRINGS = {m[1]: int(m[2]) for m in re.finditer(r'#define S_(\w+) (\d+)', (ROOT / 'src/strings.h').read_text())}
DO = {m[1]: int(m[2]) for m in re.finditer(r'#define PNG_DO_(\w+) (\d+)', (ROOT / 'modules/lib/pngdoc.h').read_text())}
failed = 0


MAP_PNG_TOOL = 20 # (modules/mapview.h)


def check(ok, what):
  global failed
  if not ok:
    failed += 1
    print(f'FAIL: {what}')
  return ok


def run(cmd, **kw):
  r = subprocess.run(cmd, capture_output=True, text=True, **kw)
  if r.returncode:
    sys.exit(f'{" ".join(map(str, cmd))}: {r.stderr}{r.stdout}')
  return r


def build():
  BUILD.mkdir(parents=True, exist_ok=True)
  objs = []
  for name, entry in (('pngload.c', 'PngLoadMain'), ('pngsave.c', 'PngSaveModule'), ('gifsave.c', 'GifSaveModule'), ('pngexp.c', 'PngExpMain'), ('pngdo.c', 'PngDoMain'), ('gifplay.c', 'GifPlayMain'), ('lib/pngshow.c', None),
                      ('lib/pngdoc.c', None), ('lib/pngcell.c', None), ('lib/pngundo.c', None), ('lib/pngredo.c', None),
                      ('lib/pngpix.c', None), ('lib/pngcrc.c', None), ('lib/pngscan.c', None), ('lib/pngtile.c', None), ('lib/gifread.c', None), ('lib/pngfile.c', None), ('lib/png.c', None), ('lib/text.c', None), ('git/git_inflate.c', None)):
    objs.append(str(BUILD / (Path(name).stem + '.o')))
    run(['gcc', '-O1', '-Wall', '-Werror', '-Wno-unused-function', '-DHOST_TEST', '-include', str(ROOT / 'tests/png_host_int.h')] + ([f'-DModuleMain={entry}'] if entry else []) +
        {'pngsave.c': ['-DPngWrite=PngWritePng'], 'gifsave.c': ['-DPngWrite=PngWriteGif'], 'gifplay.c': ['-Wno-int-to-pointer-cast'],
         'lib/pngshow.c': ['-Wno-int-to-pointer-cast']}.get(name, []) +
        ['-c', '-o', objs[-1], str(ROOT / 'modules' / name)])
  run(['gcc', '-O1', '-Wall', '-DHOST_TEST', '-o', str(HOST), str(ROOT / 'tests/png_host.c')] + objs)


def host(root, folder, name, *steps, env=None):
  r = run([str(HOST), folder, name] + [str(s) for s in steps], env={**os.environ, 'PNGDOC_ROOT': str(root), **(env or {})})
  lines = r.stdout.splitlines()
  return lines[:-1], [int(v) for v in lines[-1].split()[1:]]


# --- img2rgbds.py's ---------------------------------------------------------------------------------

def shades(img):
  """a pixel's shade 0-3 and palette, as gb_encode reads it"""
  if img.mode == 'P':
    return [(p & 3, p >> 2) for p in img.getdata()]
  if img.mode in ('RGB', 'RGBA'): # (px[0]: the red)
    return [(p[0] >> 6, 0) for p in img.getdata()]
  grey = img.convert('L') if img.mode == 'LA' else img
  if grey.mode != 'L':
    grey = grey.convert('L')
  return [(p >> 6, 0) for p in grey.getdata()]


def cells(img):
  """each cell's tile (16 bytes) and palette, row by row"""
  w, h = img.size
  px = shades(img)
  out = []
  for cy in range(h // 8):
    for cx in range(w // 8):
      tile = bytearray()
      count = [0] * 8
      for y in range(8):
        lo = hi = 0
        for x in range(8):
          shade, pal = px[(cy * 8 + y) * w + cx * 8 + x]
          colour = 3 - shade
          lo = lo << 1 | (colour & 1)
          hi = hi << 1 | colour >> 1
          count[pal & 7] += 1
        tile += bytes((lo, hi))
      out.append((bytes(tile), max(range(8), key=lambda i: (count[i], -i)) if img.mode == 'P' else 0))
  return out


def gif_frames(path):
  """each frame's cells as img2rgbds.py's gif_to_asm reads it (gb_encode of the frame as RGB)"""
  with Image.open(path) as img:
    out = []
    for k in range(img.n_frames):
      img.seek(k)
      out.append(cells(img.convert('RGB')))
    return out, img.size


def gifs():
  return sorted((BEISBOLGB / 'img').rglob('*.gif'))


def references():
  for path in sorted((BEISBOLGB / 'img').rglob('*.png')):
    with Image.open(path) as img:
      if img.mode in ('P', 'L', 'LA', 'RGB', 'RGBA') and img.size[0] % 8 == 0 and img.size[1] % 8 == 0:
        yield path


def place(root, src, rel):
  to = root / rel
  to.parent.mkdir(parents=True, exist_ok=True)
  shutil.copyfile(src, to)
  return '/' + str(rel.parent), rel.name


# --- Loading ---------------------------------------------------------------------------------------

def test_load(tmp):
  n = 0
  for path in references():
    rel = path.relative_to(BEISBOLGB)
    folder, name = place(tmp, path, rel)
    dump = tmp / 'cells.bin'
    lines, st = host(tmp, folder, name, 'load', 'cells', dump)
    if not check(lines[0].split()[6] == '0', f'{rel} loads: {lines[0]}'):
      continue
    with Image.open(path) as img:
      want = cells(img)
      w, h = img.size
    data = dump.read_bytes()
    k = len(want)
    tmap, attr, tiles = data[:k], data[k:2 * k], data[2 * k:]
    unique = len({t for t, _ in want})
    check(st[:2] == [w, h] and st[5:7] == [w // 8, h // 8], f'{rel} size {st}')
    check(st[7] == unique, f'{rel} tiles {st[7]}, {unique} different')
    bad = [i for i, (t, p) in enumerate(want) if tiles[tmap[i] * 16:tmap[i] * 16 + 16] != t or attr[i] != p]
    check(not bad, f'{rel} cells {bad[:5]}')
    n += 1
  print(f'loaded {n} reference PNGs')


def test_load_gif(tmp):
  n = 0
  for path in gifs():
    rel = path.relative_to(BEISBOLGB)
    folder, name = place(tmp, path, rel)
    want, (w, h) = gif_frames(path)
    for k in range(len(want)):
      dump = tmp / 'cells.bin'
      lines, st = host(tmp, folder, name, 'load', *(['do', DO['PALETTE']] * k), 'cells', dump)
      if not check(lines[0].split()[6] == '0', f'{rel} loads: {lines[0]}'):
        break
      check(st[:3] == [w, h, 8] and st[11:] == [k, len(want)], f'{rel} frame {k}: {st}')
      data = dump.read_bytes()
      c = len(want[k])
      tmap, tiles = data[:c], data[2 * c:]
      check(st[7] == len({t for t, _ in want[k]}), f'{rel} frame {k} tiles {st[7]}')
      bad = [i for i, (t, _) in enumerate(want[k]) if tiles[tmap[i] * 16:tmap[i] * 16 + 16] != t]
      check(not bad, f'{rel} frame {k} cells {bad[:5]}')
    n += 1
  print(f'loaded {n} reference GIFs')


# --- Saving ----------------------------------------------------------------------------------------

def chunks(data):
  out, at = [], 8
  while at < len(data):
    n, kind = struct.unpack('>I4s', data[at:at + 8])
    out.append((kind, data[at + 8:at + 8 + n]))
    at += 12 + n
  return out


def same_image(a, b):
  with Image.open(a) as x, Image.open(b) as y:
    if x.mode != y.mode or x.size != y.size or list(x.getdata()) != list(y.getdata()):
      return False
    return x.mode != 'P' or x.getpalette() == y.getpalette()


def test_save(tmp):
  n = 0
  for path in references():
    rel = path.relative_to(BEISBOLGB)
    folder, name = place(tmp, path, rel)
    before = (tmp / rel).read_bytes()
    lines, st = host(tmp, folder, name, 'load', 'saveas', 'saved.png')
    saved = tmp / rel.parent / 'saved.png'
    if not check(lines[1].endswith(f'#{STRINGS["SAVED"]}') and saved.exists(), f'{rel} saved: {lines[1]}'):
      continue
    check(same_image(path, saved), f'{rel} saved as it was')
    kept = [c for c in chunks(before) if c[0] not in (b'IDAT', b'tIME')]
    check([c for c in chunks(saved.read_bytes()) if c[0] != b'IDAT'] == kept, f'{rel} its chunks kept')
    check((tmp / rel).read_bytes() == before, f'{rel} untouched by SAVE AS')
    a, b = tmp / 'a.bin', tmp / 'b.bin'
    host(tmp, folder, name, 'load', 'cells', a)
    host(tmp, folder, 'saved.png', 'load', 'cells', b)
    check(a.read_bytes() == b.read_bytes(), f'{rel} loads again the same')
    n += 1
  print(f'saved {n} reference PNGs')


def gif_blocks(data):
  """a GIF's bytes but its frames' image data (each LZW code size byte and sub-blocks), and how many frames"""
  flags = data[10]
  at = 13 + (3 << ((flags & 7) + 1) if flags & 0x80 else 0)
  out, frames = bytearray(data[:at]), 0
  def blocks(i):
    while data[i]:
      i += data[i] + 1
    return i + 1
  while at < len(data):
    b = data[at]
    if b == 0x21:
      end = blocks(at + 2)
      out += data[at:end]
      at = end
    elif b == 0x2C:
      out += data[at:at + 10]
      at = blocks(at + 11)
      frames += 1
    else:
      out += data[at:at + 1]
      break
  return bytes(out), frames


def gif_frames_rgba(path):
  with Image.open(path) as img:
    out = []
    for k in range(img.n_frames):
      img.seek(k)
      out.append((list(img.convert('RGBA').getdata()), img.info.get('duration'), img.info.get('loop'), img.info.get('transparency')))
    return out


def test_save_gif(tmp):
  n = 0
  for path in gifs():
    rel = path.relative_to(BEISBOLGB)
    folder, name = place(tmp, path, rel)
    lines, st = host(tmp, folder, name, 'load', 'saveas', 'saved.gif')
    saved = tmp / rel.parent / 'saved.gif'
    if not check(lines[1].endswith(f'#{STRINGS["SAVED"]}') and saved.exists(), f'{rel} saved: {lines[1]}'):
      continue
    check(gif_frames_rgba(saved) == gif_frames_rgba(path), f'{rel} saved: PIL reads the same frames')
    check(gif_blocks(saved.read_bytes()) == gif_blocks(path.read_bytes()), f'{rel} saved: the rest of the file as it was')
    a, b = tmp / 'a.bin', tmp / 'b.bin'
    host(tmp, folder, name, 'load', 'do', DO['PALETTE'], 'cells', a)
    host(tmp, folder, 'saved.gif', 'load', 'do', DO['PALETTE'], 'cells', b)
    check(a.read_bytes() == b.read_bytes(), f'{rel} loads again the same')
    n += 1
  print(f'saved {n} reference GIFs')


def test_save_failures(tmp):
  path = next(references())
  for env in ({'PNGDOC_FAIL_WRITE': '1'}, {'PNGDOC_FAIL_WRITE': '3'}, {'PNGDOC_SHORT_WRITE': '2'}, {'PNGDOC_FAIL_RENAME': '1'}, {'PNGDOC_FAIL_RENAME': '2'}):
    folder, name = place(tmp, path, Path('img/f.png'))
    before = (tmp / 'img/f.png').read_bytes()
    lines, st = host(tmp, folder, name, 'load', 'paint', 0, 0, 0, 'paint', 1, 0, 3, 'save', env=env)
    check(not lines[1].endswith(f'#{STRINGS["SAVED"]}'), f'{env}: says it failed: {lines[1]}')
    check((tmp / 'img/f.png').read_bytes() == before, f'{env}: the PNG as it was')
    check(not (tmp / 'img/f.tmp').exists() and not (tmp / 'img/f.bak').exists(), f'{env}: no .tmp, .bak')
    check(st[10] == 1, f'{env}: still unsaved')
  lines, st = host(tmp, folder, name, 'load', 'paint', 0, 0, 0, 'save')
  check(lines[1].endswith(f'#{STRINGS["SAVED"]}') and st[10] == 0, 'saves after')
  check(sorted(p.name for p in (tmp / 'img').iterdir()) == ['f.png'], 'only the PNG left')


# --- REBUILD ---------------------------------------------------------------------------------------

def img2rgbds(root, rels):
  """beisbolgb's img2rgbds.py on root's copies"""
  code = '''
import os, sys
sys.path.insert(0, sys.argv[1])
os.chdir(sys.argv[1])
import img2rgbds
os.chdir(sys.argv[2])
for rel in sys.argv[3:]:
  img2rgbds.img_to_asm("./" + rel)
'''
  run([sys.executable, '-c', code, str(BEISBOLGB), str(root)] + [str(r) for r in rels])


def test_rebuild(tmp):
  ours, theirs = tmp / 'ours', tmp / 'theirs'
  rels = []
  for path in references():
    rel = path.relative_to(BEISBOLGB)
    if rel.parent.name not in ('img', 'players', 'coaches', 'maps') or 'sgb_border' in rel.name:
      continue
    place(ours, path, rel)
    place(theirs, path, rel)
    rels.append(rel)
  img2rgbds(theirs, rels)
  for rel in rels:
    lines, st = host(ours, '/' + str(rel.parent), rel.name, 'load', 'rebuild')
    check(lines[1].endswith(f'#{STRINGS["PNG_REBUILT"]}'), f'{rel} rebuilt: {lines[1]}')
    for ext in ('.asm', '.tiles', '.tilemap'):
      a, b = ours / rel.with_suffix(ext), theirs / rel.with_suffix(ext)
      if b.exists() or a.exists():
        check(a.exists() and b.exists() and a.read_bytes() == b.read_bytes(), f'{rel.with_suffix(ext)} as img2rgbds.py writes it')
  print(f'rebuilt {len(rels)} reference PNGs')
  grels = [path.relative_to(BEISBOLGB) for path in gifs()]
  for rel in grels:
    place(ours, BEISBOLGB / rel, rel)
    place(theirs, BEISBOLGB / rel, rel)
  img2rgbds(theirs, grels)
  for rel in grels:
    lines, st = host(ours, '/' + str(rel.parent), rel.name, 'load', 'do', DO['PALETTE'], 'rebuild')
    check(lines[2].endswith(f'#{STRINGS["PNG_REBUILT"]}'), f'{rel} rebuilt: {lines[2]}')
    made = sorted(p.name for p in (theirs / rel.parent).iterdir() if p.name.startswith(rel.stem) and p.suffix != '.gif')
    check(len(made) >= 4, f'{rel}: img2rgbds.py wrote {made}')
    for f in made:
      a, b = ours / rel.parent / f, theirs / rel.parent / f
      check(a.exists() and a.read_bytes() == b.read_bytes(), f'{rel.parent / f} as img2rgbds.py writes it')
    check(st[11] == 1, f'{rel}: the frame shown kept')
  print(f'rebuilt {len(grels)} reference GIFs')
  write_gif = Image.new('P', (16, 8))
  write_gif.putpalette([0, 0, 0, 255, 255, 255])
  write_gif.save(ours / 'img/still.gif')
  lines, _ = host(ours, '/img', 'still.gif', 'load', 'rebuild')
  check(lines[1].endswith(f'#{STRINGS["PNG_STILL"]}'), f'a GIF with one frame: {lines[1]}')
  folder, name = place(ours, next(references()), Path('img/ui/set.png'))
  lines, _ = host(ours, folder, name, 'load', 'rebuild')
  check(lines[1].endswith(f'#{STRINGS["PNG_FOLDER_SET"]}'), f'a folder set says to rebuild on a PC: {lines[1]}')
  folder, name = place(ours, next(references()), Path('art/x.png'))
  lines, _ = host(ours, folder, name, 'load', 'rebuild')
  check(lines[1].endswith(f'#{STRINGS["PNG_NOT_IMG"]}'), f'outside img/: {lines[1]}')


# --- Edits -----------------------------------------------------------------------------------------

def write_png(path, mode, size, data, palette=None):
  img = Image.new(mode, size)
  img.putdata(data)
  if palette:
    img.putpalette(palette)
  img.save(path)


def pixels(path):
  with Image.open(path) as img:
    return img.mode, img.size, list(img.getdata())


def cell(px, w, cx, cy):
  return [[px[(cy * 8 + y) * w + cx * 8 + x] for x in range(8)] for y in range(8)]


def test_edits(tmp):
  import random
  rnd = random.Random(5)
  def colour(mode): # (reds the standard greys, so painting writes those)
    r = rnd.choice((0, 85, 170, 255))
    if rnd.randrange(2):
      return (r, r, r) if mode == 'RGB' else (r, r, r, rnd.choice((255, 128)))
    return (r, rnd.randrange(256), rnd.randrange(256)) + (() if mode == 'RGB' else (rnd.randrange(256),))
  for mode, depth, palette in (('P', 8, list(range(48)) * 2), ('L', 8, None), ('RGB', 8, None), ('RGBA', 8, None)):
    w, h = 24, 16
    if mode == 'P':
      data = [rnd.randrange(12) for _ in range(w * h)]
    elif mode == 'L':
      data = [rnd.choice((0, 85, 170, 255)) for _ in range(w * h)]
    else:
      data = [colour(mode) for _ in range(w * h)]
    write_png(tmp / 'e.png', mode, (w, h), data, palette)
    m0, s0, px0 = pixels(tmp / 'e.png')
    c0 = cell(px0, w, 1, 1)

    def after(*steps):
      host(tmp, '/', 'e.png', 'load', 'cursor', 1, 1, *steps, 'saveas', 'out.png')
      return pixels(tmp / 'out.png')[2]

    ops = {
      'FLIP_H': [row[::-1] for row in c0],
      'FLIP_V': c0[::-1],
      'ROTATE': [[c0[7 - x][y] for x in range(8)] for y in range(8)],
      'SHIFT_L': [row[1:] + row[:1] for row in c0],
      'SHIFT_R': [row[-1:] + row[:-1] for row in c0],
      'SHIFT_U': c0[1:] + c0[:1],
      'SHIFT_D': c0[-1:] + c0[:-1],
    }
    if mode == 'P':
      ops['PALETTE'] = [[v + 4 if v + 4 < 32 else v & 3 for v in row] for row in c0]
    for op, want in ops.items():
      px = after('do', DO[op])
      check(cell(px, w, 1, 1) == want, f'{mode} {op}')
      others = [i for i in range(w * h) if not (8 <= i % w < 16 and 8 <= i // w < 16) and px[i] != px0[i]]
      check(not others, f'{mode} {op}: only its cell')
      check(after('do', DO[op], 'undo') == px0, f'{mode} {op} undone')
      check(after('do', DO[op], 'undo', 'redo') == px, f'{mode} {op} redone')
    def grey(v, old): # an RGB(A) pixel painted grey v, its alpha as it was
      return v if mode in ('P', 'L') else (v, v, v) if mode == 'RGB' else (v, v, v, old[3])
    px = after('delete') # colour 0, white: shade 3, an indexed image's first palette
    want = [[3 if mode == 'P' else grey(255, v) for v in row] for row in c0]
    check(cell(px, w, 1, 1) == want, f'{mode} delete')
    if mode == 'P':
      count = [0] * 8
      for row in c0:
        for v in row:
          count[(v >> 2) & 7] += 1
      pal = max(range(8), key=lambda i: (count[i], -i))
      want = (pal << 2 | 3, pal << 2 | 0)
    else:
      want = (grey(255, px0[10 * w + 9]), grey(0, px0[10 * w + 10]))
    px = after('paint', 9, 10, 0, 'paint', 10, 10, 3) # the cell's palette (its most pixels')
    check((px[10 * w + 9], px[10 * w + 10]) == want, f'{mode} painted {px[10 * w + 9]} {px[10 * w + 10]}, not {want}')
    check(after('paint', 9, 10, 0, 'paint', 10, 10, 3, 'undo', 'undo') == px0, f'{mode} paint undone')
  # more colours than PNG_COLOURS holds (254): the cells read past it keep their shades, the rest their colours
  w, h = 40, 8
  data = [(r, g, i, 255) for i in range(w * h) for r, g in [((i * 37) & 255, (i * 11) & 255)]]
  write_png(tmp / 'e.png', 'RGBA', (w, h), data)
  steps = [s for cx in range(5) for s in ('cursor', cx, 0, 'do', DO['FLIP_H'])]
  host(tmp, '/', 'e.png', 'load', *steps, 'saveas', 'out.png')
  px = pixels(tmp / 'out.png')[2]
  flipped = [data[y * w + (x // 8 * 8 + 7 - x % 8)] for y in range(h) for x in range(w)]
  check(all(a[0] >> 6 == b[0] >> 6 for a, b in zip(px, flipped)), 'past the colour table: shades kept')
  check(px[:24] == flipped[:24] and px[w:w + 24] == flipped[w:w + 24], 'the first cells read: colours kept')
  print('edits checked')


def write_gif(w, h, frames):
  """a GIF89a of 2-bit frames (lists of indices), its global palette 4 greys, LZW codes 3 bits (a clear every 2)"""
  out = bytearray(b'GIF89a' + bytes((w & 255, w >> 8, h & 255, h >> 8, 0x81, 0, 0)) + bytes((0, 0, 0, 85, 85, 85, 170, 170, 170, 255, 255, 255)))
  for pixels in frames:
    out += bytes((0x21, 0xF9, 4, 8, 10, 0, 0, 0, 0x2C, 0, 0, 0, 0, w & 255, w >> 8, h & 255, h >> 8, 0, 2))
    codes = []
    for i, v in enumerate(pixels):
      if i % 2 == 0:
        codes.append(4)
      codes.append(v)
    codes.append(5)
    bits = sum(c << (3 * i) for i, c in enumerate(codes))
    data = bits.to_bytes((3 * len(codes) + 7) // 8, 'little')
    for at in range(0, len(data), 255):
      out += bytes((len(data[at:at + 255]),)) + data[at:at + 255]
    out += b'\0'
  return bytes(out + b';')


def test_edit_gif(tmp):
  def reds(path): # each frame's shades (red >> 6), as img2rgbds.py reads them
    with Image.open(path) as img:
      out = []
      for k in range(img.n_frames):
        img.seek(k)
        out.append([p[0] >> 6 for p in img.convert('RGB').getdata()])
      return out, img.size[0]
  for path in gifs():
    f0, w = reds(path)
    c0 = [f0[1][(8 + y) * w + 8:(8 + y) * w + 16] for y in range(8)]
    if [r[::-1] for r in c0] != c0 and c0[2][1] != 0:
      break
  rel = path.relative_to(BEISBOLGB)
  folder, name = place(tmp, path, rel)
  out = tmp / rel.parent / 'out.gif'
  def after(*steps):
    lines, st = host(tmp, folder, name, 'load', 'do', DO['PALETTE'], 'cursor', 1, 1, *steps, 'saveas', 'out.gif')
    check(lines[-1].endswith(f'#{STRINGS["SAVED"]}') or st[11] == 1, f'{rel} {steps}: {lines} {st}')
    return reds(out)[0]
  def only(frames, frame, want, what):
    for k, (a, b) in enumerate(zip(frames, f0)):
      for y in range(len(a) // w):
        for x in range(w):
          v = want[y - 8][x - 8] if k == frame and 8 <= x < 16 and 8 <= y < 16 else b[y * w + x]
          if a[y * w + x] != v:
            return check(False, f'{rel} {what}: frame {k} ({x}, {y}) {a[y * w + x]}, not {v}')
    check(True, what)
  flipped = after('do', DO['FLIP_H'])
  only(flipped, 1, [r[::-1] for r in c0], 'GIF frame 1: its cell flipped')
  check(after('do', DO['FLIP_H'], 'undo') == f0, 'GIF flip undone')
  check(after('do', DO['FLIP_H'], 'undo', 'redo') == flipped, 'GIF flip redone')
  painted = [r[:] for r in c0]
  painted[2][1] = 0 # colour 3: black
  only(after('paint', 9, 10, 3), 1, painted, 'GIF frame 1: a pixel painted')
  lines, st = host(tmp, folder, name, 'load', 'do', DO['PALETTE'], 'cursor', 1, 1, 'do', DO['FLIP_H'], 'do', DO['PALETTE'], 'undo', 'saveas', 'out.gif')
  check(st[11] == 2 % len(f0), f'two frames on: frame {st[11]}')
  only(reds(out)[0], 1, [r[::-1] for r in c0], 'a frame changed: undo starts again')
  import random
  rnd = random.Random(3)
  w, h = 136, 128
  frames = [[0] * (w * h), [rnd.randrange(4) for _ in range(w * h)]]
  (tmp / 'many.gif').write_bytes(write_gif(w, h, frames))
  lines, st = host(tmp, '/', 'many.gif', 'load', 'do', DO['PALETTE'])
  check(lines[1].endswith(f"box #{STRINGS['PNG_MANY_TILES']}") and lines[1].split()[4] == str(MAP_PNG_TOOL) and st[11] == 0 and st[7] == 1,
        f'frames of over 256 tiles together: not played, said why, frame 1 kept, the panel again: {lines} {st}')
  KEY_ENTER, KEY_LEFT, KEY_RIGHT, KEY_INFO = 10, 0x80, 0x81, 0x8C
  lines, st = host(tmp, folder, name, 'load', 'keys', 2, KEY_LEFT, KEY_INFO, 'do', DO['PALETTE'])
  check(st[11] == len(f0) - 1, f'played, left from frame 1: the last ({st[11]})')
  lines, st = host(tmp, folder, name, 'load', 'keys', 4, KEY_ENTER, KEY_RIGHT, KEY_RIGHT, KEY_INFO, 'do', DO['PALETTE'], 'cells', tmp / 'a.bin')
  check(st[11] == 2 % len(f0) and lines[1].split()[4] == str(MAP_PNG_TOOL), f'paused, right twice, Select: frame 3, the panel ({lines[1]} {st[11]})')
  host(tmp, folder, name, 'load', 'do', DO['PALETTE'], 'do', DO['PALETTE'], 'cells', tmp / 'b.bin')
  check((tmp / 'a.bin').read_bytes() == (tmp / 'b.bin').read_bytes(), 'frame 3 played to: its own tiles, as stepped to')
  print(f'GIF edits checked ({rel})')


def test_large(tmp):
  img = Image.new('RGBA', (256, 256))
  img.putdata([(x, y, (x ^ y) & 0xC0, 255) for y in range(256) for x in range(256)])
  img.save(tmp / 'big.png')
  lines, st = host(tmp, '/', 'big.png', 'load', 'cursor', 31, 31, 'do', DO['FLIP_V'], 'saveas', 'out.png', env={'PNGDOC_LARGE': '1'})
  check(lines[0].split()[6] == str(STRINGS['PNG_LARGE']), f'a large file open: {lines[0]}')
  lines, st = host(tmp, '/', 'big.png', 'load', 'cursor', 31, 31, 'do', DO['FLIP_V'], 'saveas', 'out.png')
  check(lines[0].split()[6] == '0' and st[:2] == [256, 256], f'256x256 RGBA loads: {lines[0]} {st}')
  want = list(img.getdata())
  for y in range(8):
    want[(248 + y) * 256 + 248:(249 + y) * 256] = list(img.getdata())[(255 - y) * 256 + 248:(256 - y) * 256]
  check(pixels(tmp / 'out.png')[2] == want, '256x256 RGBA: its last cell flipped, saved')
  print('large image checked')


def main():
  if not BEISBOLGB.is_dir():
    sys.exit(f'no {BEISBOLGB} (set BEISBOLGB)')
  build()
  for test in (test_load, test_load_gif, test_save, test_save_gif, test_save_failures, test_rebuild, test_edits, test_edit_gif, test_large):
    with tempfile.TemporaryDirectory() as tmp:
      test(Path(tmp))
  print('png doc: ' + ('all passed' if not failed else f'{failed} failed'))
  sys.exit(1 if failed else 0)


if __name__ == '__main__':
  main()
