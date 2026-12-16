"""The map editor's document on a PC (notes/MAP_EDITOR.md, milestones 3 and 4): MAPLOAD.MOD, MAPIMG.MOD and
MAPSAVE.MOD (modules/mapload.c, mapimg.c, mapsave.c, lib/map*.c) built natively with 16-bit ints and run by
tests/map_doc_host.c.

- Round trip: a v2 map read and saved comes out byte for byte, but MAP_REVISION one higher; the old one is
  its .bak and no .tmp is left. Beisbol's five maps (BEISBOL, default ../beisbol/beisbolgb) and fixtures.
- The image: what the records build is what ASM.MOD and LINK.MOD build from the map (build/asm_host, ASM_LOOSE,
  as MAPVIEW.MOD's cache of a v1 map), bank 1 byte for byte, so the view draws the same.
- Malformed input: unknown macros, wrong field counts, bad collisions, empty fields, a missing CHUNK_END,
  no last line end, CR LF, a line too long, a map too big.
- Saving: failed opens, writes and renames, a short write (the card full): the map as it was, no .tmp; SAVE AS
  to a new name and over another file; the revision raised by each save.

usage: python3 tests/test_map_doc.py
"""
import os
import re
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
BUILD = ROOT / 'build/mapdoc'
HOST = BUILD / 'map_doc_host'
ASM_HOST = ROOT / 'build/asm_host'
BEISBOL = Path(os.environ.get('BEISBOL', ROOT.parent / 'beisbol/beisbolgb'))
STRINGS = {m[1]: int(m[2]) for m in re.finditer(r'#define S_(\w+) (\d+)', (ROOT / 'src/strings.h').read_text())}
failed = 0


def run(cmd, **kw):
  r = subprocess.run(cmd, capture_output=True, text=True, **kw)
  if r.returncode:
    sys.exit(f'{" ".join(map(str, cmd))}: {r.stderr}{r.stdout}')
  return r


def build():
  BUILD.mkdir(parents=True, exist_ok=True)
  objs = []
  for name, entry in (('mapload.c', 'MapLoadMain'), ('mapimg.c', 'MapImgMain'), ('mapsave.c', 'MapSaveMain'), ('mapedit.c', 'MapEditMain'), ('mapchunk.c', 'MapChunkMain'), ('mapdoor.c', 'MapDoorMain'),
                      ('lib/mapdoc.c', None), ('lib/mapread.c', None), ('lib/mapnames.c', None), ('lib/mapobj.c', None), ('lib/mapsym.c', None), ('lib/text.c', None)):
    objs.append(str(BUILD / (Path(name).stem + '.o')))
    run(['gcc', '-O1', '-Wall', '-Werror', '-DHOST_TEST', '-Dint=short'] + ([f'-DModuleMain={entry}'] if entry else []) +
        ['-c', '-o', objs[-1], str(ROOT / 'modules' / name)])
  run(['gcc', '-O1', '-DHOST_TEST', '-o', str(HOST), str(ROOT / 'tests/map_doc_host.c')] + objs)


def check(ok, what):
  global failed
  if not ok:
    failed += 1
  print(f'{"ok" if ok else "FAIL"}: {what}')


def host(root, name, *steps, env=None):
  r = run([str(HOST), '/maps', name] + list(steps), env={**os.environ, 'MAPDOC_ROOT': str(root), **(env or {})})
  return r.stdout


def box(*ids):
  """a box's text as the harness writes it: #id, #id.n for a piece"""
  return '\n'.join(ids)


def card(tmp, files):
  root = Path(tmp)
  (root / 'maps').mkdir()
  (root / 'src').mkdir()
  for name, data in files.items():
    (root / 'maps' / name).write_bytes(data if isinstance(data, bytes) else data.encode())
  return root


def bumped(text):
  return re.sub(r'(?m)^(  MAP_REVISION )(\d+)', lambda m: m[1] + str(int(m[2]) + 1), text, count=1)


FIXTURE = '''INCLUDE "src/map_format.inc"

  MAP_BEGIN Test, _TestTiles, _WorldSpritesTiles
  MAP_REVISION 7

''' + ''.join(f'  BG_PALETTE     {i},{i},{i}, 1,2,3, 31,31,31\n' for i in range(8)) + \
  ''.join(f'  SPRITE_PALETTE {i},0,0, 0,{i},0, 0,0,{i}\n' for i in range(8)) + '''
  TEXTS
  TEXT HELLO, "Hello,\\nworld \\"quoted\\""
  ; a comment line, kept

  DOORS
  DOOR MAP_TEST, MAP_TEST_CHUNK_B, 2, 3, 128 ;Way out

  CHUNKS 2

  CHUNK A, 0, 0, 0, A, B, A, A ;First
  TILE_FILL  SOLID, 2, 2, 6, 4, 128, 1 ;Wall, with a comma
  TILE       NONE, 8, 1, 129, 1
  STAMP      TEXT, 10, 5, GBStampBox, MAP_TEST_TEXT_HELLO ;Sign
  STAMP_FILL DOOR, 2, 8, 6, 10, GBStampBox, 0
  COLLISION_FILL WATER, 0, 0, 1, 1 ;
  SPRITES
  AVATAR     TEAM, 16, 24, GBAvatarSomeone, MAP_AVATAR_DOWN | MAP_AVATAR_WANDER, 2
  CHUNK_END

  CHUNK B, 129, 2, MAP_TEST_AREA_FIELD, B, B, B, A
  SPRITES
  CHUNK_END

  SCRIPTS
  SCRIPT SomeScript

  ITEMS
  ITEM POTION_ITEM, 0, %00000001

  AREAS 1
  AREA FIELD ;The field
  ENCOUNTER NUM_PIDGE, 3, THROW_RIGHT | BAT_RIGHT, 108

  TILE_ANIMS
  TILE_ANIM_SINE 60, 1, 0, 1, 0
  TILE_ANIM_TEXTURE 44, _FlowerTiles, 1

  MAP_END
'''
STAMPS = 'GBStamps:: ;7 bytes\nGBStampBox: ;7 bytes\n  DB 2;width\n  DB 2;height\n.tiles\n  DB 128, 129\n  DB 129, 128\n.palette\n  DB 130\n'


def round_trip(name, text, stamps=STAMPS, extra=None):
  with tempfile.TemporaryDirectory() as tmp:
    root = card(tmp, {name: text, 'map_stamps.gbstamp': stamps, **(extra or {})})
    out = host(root, name, 'load', 'save')
    saved = (root / 'maps' / name).read_bytes()
    want = bumped(text.decode() if isinstance(text, bytes) else text).encode()
    check(saved == want, f'{name}: read and saved byte for byte, MAP_REVISION raised')
    check((root / 'maps' / (name + '.bak')).read_bytes() == (text if isinstance(text, bytes) else text.encode()),
          f'{name}: the old file is {name}.bak')
    check(not (root / 'maps' / (name + '.tmp')).exists(), f'{name}: no .tmp left')
    return out


def image(name, text, stamps):
  """the records' image against ASM.MOD's cache of the same map (bank 1, from $4000)"""
  if not ASM_HOST.exists():
    print(f'skip: {name}: no build/asm_host (python3 tests/test_asm.py builds it)')
    return
  with tempfile.TemporaryDirectory() as tmp:
    root = card(tmp, {name: text, 'map_stamps.gbstamp': stamps})
    for inc in ('map_format.inc', 'map_loader.inc'): # (map_loader.inc isn't read: MAPVIEW.INC defines its names)
      src = BEISBOL / 'src' / inc
      (root / 'src' / inc).write_bytes(src.read_bytes() if src.exists() else b'')
    (root / 'GBCSYS').mkdir()
    (root / 'GBCSYS/MAPVIEW.INC').write_bytes((ROOT / 'data/mapview.inc').read_bytes())
    (root / 'wrap.asm').write_text(f'SECTION "FatPak map key", ROM0[0]\n DB 0\nINCLUDE "GBCSYS/MAPVIEW.INC"\n'
                                   f'SECTION "FatPak map", ROMX[$4000], BANK[1]\nINCLUDE "{name}"\nINCLUDE "map_stamps.gbstamp"\n')
    r = run([str(ASM_HOST), str(root / 'wrap.asm'), str(root / 'cache.gb')],
            env={**os.environ, 'ASM_HOST_TEXT': '1', 'ASM_HOST_DIR': str(root / 'maps')})
    if r.stdout.split()[0] != '0':
      check(False, f'{name}: ASM.MOD built its cache ({r.stdout.strip()})')
      return
    host(root, name, 'load', env={'MAPDOC_IMAGE': str(root / 'ours.img')})
    key = (root / 'ours.img').read_bytes()[:64]
    tiles = re.search(r'(?m)^\s*MAP_BEGIN [^,]+, *_(\w+)Tiles', text if isinstance(text, str) else text.decode())[1]
    want = b'img/maps/' + re.sub(r'(?<!^)([A-Z])', r'_\1', tiles).lower().encode() + b'.tiles\0'
    check(key[:5] == b'FPMC\x01' and key[16:16 + len(want)] == want, f'{name}: the key names the tileset ({want[:-1].decode()})')
    cache = (root / 'cache.gb').read_bytes()[0x4000:0x8000]
    ours = (root / 'ours.img').read_bytes()[0x4000:0x8000]
    diffs = [i for i in range(len(cache)) if cache[i] != ours[i]]
    check(not diffs, f'{name}: the records build the image ASM.MOD builds' +
          (f' (first difference at ${0x4000 + diffs[0]:04X}: ASM.MOD {cache[diffs[0]:diffs[0] + 6].hex()}, '
           f'ours {ours[diffs[0]:diffs[0] + 6].hex()}; {len(diffs)} in all)' if diffs else ''))


def malformed():
  base = FIXTURE
  def load(text, name='Bad.gbmap'):
    with tempfile.TemporaryDirectory() as tmp:
      root = card(tmp, {name: text, 'map_stamps.gbstamp': STAMPS})
      out = host(root, name, 'load', 'save')
      return out, (root / 'maps' / name).read_bytes()
  # unknown records in a chunk: kept, that chunk read only, the file the same
  text = base.replace('  TILE       NONE, 8, 1, 129, 1\n', '  TILE       NONE, 8, 1, 129, 1\n  SPLINE 1, 2, 3 ;new\n  TILE NONE, 1, 2\n'
                      '  TILE BOGUS, 1, 2, 3, 4\n  TILE NONE, 1, , 3, 4\n  TILE NONE, 1, 2, 3, 4,\n')
  out, saved = load(text)
  check(out.count('unknown line') == 5 and 'read-only chunks 1 map read-only 0' in out and saved == bumped(text).encode(),
        'an unknown macro, too few fields, a bad collision, an empty field and a trailing comma: kept as they are, the chunk read only')
  text = base.replace('  DOORS\n', '  DOORS\n  WHATEVER\n')
  out, saved = load(text)
  check('map read-only 1' in out and saved == bumped(text).encode(), 'an unknown line outside the chunks: the map read only')
  # a chunk without its end, a map without MAP_END, no last line end
  text = base[:base.index('  CHUNK B')].rstrip('\n')
  out, saved = load(text)
  check(out.startswith('load status 2 state 4') and 'eol 0' in out and saved == bumped(text).encode(),
        'a map cut off mid-chunk, without a last line end: read, built, saved as it was')
  text = base.replace('\n', '\r\n')
  out, saved = load(text)
  check('crlf 1' in out and saved == bumped(text).encode(), 'CR LF line ends kept')
  # spacing that isn't the editor's: understood, and written its way
  text = base.replace('  TILE       NONE, 8, 1, 129, 1\n', '\tTILE NONE,8 ,  1,129,1   \n')
  out, saved = load(text)
  check('unknown' not in out and saved == bumped(base).encode(), 'other spacing: understood, written in the editor\'s layout')
  # a line too long, a map too big: not opened, a box says which line
  out, _ = load(base.replace('  ITEMS\n', '  ITEMS ;' + 'x' * 300 + '\n'))
  n = base[:base.index('  ITEMS\n')].count('\n') + 1
  check(f'load status 0 state 0 box #{STRINGS["MAP_LINE_N"]}{n}#{STRINGS["MAP_LINE_N"]}.1\n#{STRINGS["MAP_LONG_LINE"]}' in out,
        'a line over 255 characters: the line number and LINE TOO LONG')
  out, _ = load(base.replace('  MAP_END\n', '  ; filler\n' * 2100 + '  MAP_END\n'))
  check(f'load status 0 state 0 box #{STRINGS["MAP_LINE_N"]}' in out and f'#{STRINGS["MAP_TOO_BIG"]}' in out, 'over 2,048 lines: MAP TOO BIG')
  out, _ = load(base.replace('  MAP_END\n', ''.join(f'  ; filler {i:0200d}\n' for i in range(170)) + '  MAP_END\n'))
  check(f'#{STRINGS["MAP_TOO_BIG"]}' in out, 'over 32 KiB of strings: MAP TOO BIG')
  with tempfile.TemporaryDirectory() as tmp: # (the host opens it first: REVERT after it's gone)
    root = card(tmp, {'Gone.gbmap': base, 'map_stamps.gbstamp': STAMPS})
    r = subprocess.Popen([str(HOST), '/maps', 'Gone.gbmap', 'load', 'revert'], stdout=subprocess.PIPE, stdin=subprocess.PIPE,
                         text=True, env={**os.environ, 'MAPDOC_ROOT': str(root), 'MAPDOC_PAUSE': '1'})
    r.stdout.readline()
    (root / 'maps' / 'Gone.gbmap').unlink()
    r.stdin.write('\n')
    r.stdin.close()
    out = r.stdout.read()
    r.wait()
    check(f'revert status 0 state 16 box #{STRINGS["MAP_UNREADABLE"]}' in out, 'a map that isn\'t there: CAN\'T READ IT')


def saving():
  name = 'Test.gbmap'
  def card_with(tmp):
    return card(tmp, {name: FIXTURE, 'map_stamps.gbstamp': STAMPS})
  SD_ERROR = f'#{STRINGS["SD_ERROR_N"]}1#{STRINGS["SD_ERROR_N"]}.1' # (FR_DISK_ERR)
  files = lambda root: sorted(p.name for p in (root / 'maps').iterdir())
  for env, what, want in (({'MAPDOC_FAIL_OPEN': '1'}, 'the .tmp can\'t be made', SD_ERROR),
                          ({'MAPDOC_FAIL_WRITE': '1'}, 'a write fails', SD_ERROR),
                          ({'MAPDOC_SHORT_WRITE': '2'}, 'a short write (the card full)', f'#{STRINGS["DISK_FULL"]}'),
                          ({'MAPDOC_FAIL_RENAME': '1'}, 'the map can\'t become the .bak', SD_ERROR),
                          ({'MAPDOC_FAIL_RENAME': '2'}, 'the .tmp can\'t become the map', SD_ERROR)):
    with tempfile.TemporaryDirectory() as tmp:
      root = card_with(tmp)
      out = host(root, name, 'load', 'save', env=env)
      lines = out.splitlines()
      ok = lines[1] == f'save status 2 state 3 box {want}' and files(root) == ['Test.gbmap', 'map_stamps.gbstamp'] and \
        (root / 'maps' / name).read_text() == FIXTURE
      check(ok, f'SAVE when {what}: says so, the map as it was, no .tmp or .bak' + ('' if ok else f'\n{out}{files(root)}'))
      # the document's still there: SAVE again (the counters past the fault; an open always fails) writes it once raised
      if 'OPEN' in str(env):
        continue
      out = host(root, name, 'load', 'save', 'save', env=env)
      check((root / 'maps' / name).read_text() == bumped(FIXTURE) and out.splitlines()[2].endswith(f'#{STRINGS["SAVED"]}'),
            f'after {what}, SAVE again saves the same document, its revision raised once')
  with tempfile.TemporaryDirectory() as tmp:
    root = card_with(tmp)
    host(root, name, 'load', 'save', 'save')
    check((root / 'maps' / name).read_text() == bumped(bumped(FIXTURE)) and (root / 'maps' / (name + '.bak')).read_text() == bumped(FIXTURE),
          'SAVE twice: MAP_REVISION 9, the .bak the first save\'s')
  with tempfile.TemporaryDirectory() as tmp:
    root = card_with(tmp)
    (root / 'maps' / 'Other.gbmap').write_text('old\n')
    out = host(root, name, 'load', 'saveas', 'Copy.gbmap', 'save', 'saveas', 'Other.gbmap')
    check((root / 'maps' / name).read_text() == FIXTURE, 'SAVE AS leaves the map it was')
    check((root / 'maps' / 'Copy.gbmap').read_text() == bumped(bumped(FIXTURE)) and (root / 'maps' / 'Copy.gbmap.bak').read_text() == bumped(FIXTURE),
          'SAVE AS a new name, then SAVE: the new file is the map from then on')
    check((root / 'maps' / 'Other.gbmap').read_text() == bumped(bumped(bumped(FIXTURE))) and (root / 'maps' / 'Other.gbmap.bak').read_text() == 'old\n',
          'SAVE AS over another file: it\'s the .bak')
  with tempfile.TemporaryDirectory() as tmp:
    root = card_with(tmp)
    out = host(root, name, 'load', 'rebuild', 'revert', env={'MAPDOC_IMAGE': str(root / 'img')})
    check(out.splitlines()[1].startswith('rebuild status 2 state 4') and out.splitlines()[2].startswith('revert status 2 state 4'),
          'REBUILD and REVERT: the image again, the map read again')


def chunk_bytes(img):
  """each chunk's bytes in an image (32 KiB from address 0): its head, background list and sprite list, a stamp's
  address as its stamp's first bytes (the stamps are after the map: an image built again has them elsewhere)"""
  word = lambda a: img[a] | img[a + 1] << 8
  table = word(0x4007)
  out = []
  for c in range(img[14] - 1): # (MAPIMG.MOD's chunk count in the key)
    a = word(table + 2 * c)
    head = img[a:a + 7]
    a += 7
    objs = []
    while img[a]:
      t, coll = img[a] & 15, img[a] >> 4
      n = {0: 3, 1: 5, 2: 5, 3: 7, 4: 5, 5: 7}.get(t, 5) + (coll in (3, 4, 5, 7))
      o = bytearray(img[a:a + n])
      if t in (4, 5):
        s = word(a + 3)
        o[3:5] = img[s:s + 6]
      objs.append(bytes(o))
      a += n
    s = a + 1
    while img[s]:
      s += [3, 5, 5, 7, 5, 7, 6, 5][img[s] & 7] + (img[s] >> 4 >= 2)
    out.append((head, objs, img[a + 1:s]))
  return out


def editing():
  """MAPEDIT.MOD's edits: what each writes to the file, the image it patches against one built again from the
  document, undo and redo"""
  name = 'Test.gbmap'
  lines = FIXTURE.split('\n')
  def after(line, new):
    i = lines.index(line)
    return '\n'.join(lines[:i + 1] + [new] + lines[i + 1:])
  other = '  MAP_BEGIN Other, _OtherTiles, _WorldSpritesTiles\n  CHUNK HALL, 0, 0, 0, HALL, HALL, HALL, HALL\n  CHUNK ROOM, 0, 0, 0, ROOM, ROOM, ROOM, ROOM ;Room\n'
  def edit(*steps, want=None, what='', text=FIXTURE):
    with tempfile.TemporaryDirectory() as tmp:
      root = card(tmp, {name: text, 'map_stamps.gbstamp': STAMPS, 'Other.gbmap': other})
      out = host(root, name, 'load', *steps, 'dump', str(root / 'a.img'), 'rebuild', 'dump', str(root / 'b.img'), 'save',
                 env={'MAPDOC_CONTEXT': '1'})
      saved = (root / 'maps' / name).read_text()
      a, b = (root / 'a.img').read_bytes(), (root / 'b.img').read_bytes()
      ok = want is None or saved == bumped(want)
      check(ok, f'{what}: the file' + ('' if ok else f'\n{saved}\n{out}'))
      ok = chunk_bytes(a) == chunk_bytes(b)
      check(ok, f'{what}: the image as edited is the one the document builds' + ('' if ok else f'\n{chunk_bytes(a)}\n{chunk_bytes(b)}'))
      return out
  sprites_a = '  COLLISION_FILL WATER, 0, 0, 1, 1 ;'
  edit('cursor', '12', '3', 'tool', '1', 'tile', '130', 'pal', '2', 'apply',
       want=after(sprites_a, '  TILE       NONE, 12, 3, 130, 2'), what='a tile placed')
  edit('anchor', '4', '5', 'cursor', '2', '2', 'tool', '2', 'tile', '131', 'pal', '3', 'apply',
       want=after(sprites_a, '  TILE_FILL  NONE, 2, 2, 5, 6, 131, 3'), what='a rectangle of tiles')
  edit('cursor', '20', '20', 'tool', '3', 'stamp', '1', 'apply',
       want=after(sprites_a, '  STAMP      NONE, 20, 20, GBStampBox'), what='a stamp placed')
  edit('cursor', '31', '20', 'tool', '3', 'stamp', '1', 'apply', what='a stamp past the chunk\'s side: refused', want=FIXTURE)
  edit('anchor', '20', '20', 'cursor', '25', '23', 'tool', '4', 'stamp', '1', 'apply',
       want=after(sprites_a, '  STAMP_FILL NONE, 20, 20, 26, 24, GBStampBox'), what='a stamp over a rectangle')
  moved = FIXTURE.replace('  TILE       NONE, 8, 1, 129, 1\n', '  TILE       NONE, 3, 7, 129, 1\n')
  edit('pick', '1', '0', 'tool', '6', 'cursor', '3', '7', 'apply', want=moved, what='the selection moved')
  edit('pick', '0', '0', 'tool', '7', 'cursor', '10', '12', 'apply',
       want=after(sprites_a, '  TILE_FILL  SOLID, 10, 12, 14, 14, 128, 1 ;Wall, with a comma'), what='the selection copied')
  edit('pick', '2', '0', 'delete', want=FIXTURE.replace('  STAMP      TEXT, 10, 5, GBStampBox, MAP_TEST_TEXT_HELLO ;Sign\n', ''),
       what='the selection deleted')
  swapped = FIXTURE.replace('  TILE       NONE, 8, 1, 129, 1\n  STAMP      TEXT, 10, 5, GBStampBox, MAP_TEST_TEXT_HELLO ;Sign\n',
                            '  STAMP      TEXT, 10, 5, GBStampBox, MAP_TEST_TEXT_HELLO ;Sign\n  TILE       NONE, 8, 1, 129, 1\n')
  out = edit('pick', '1', '0', 'later', want=swapped, what='the selection drawn later')
  check('pick 2 chunk 0' in out.split('later status')[1], 'drawn later: the selection still it')
  edit('pick', '2', '0', 'earlier', want=swapped, what='the selection drawn earlier')
  edit('pick', '0', '0', 'earlier', want=FIXTURE, what='the first drawn earlier: nothing')
  out = edit('cursor', '8', '1', 'tool', '5', 'apply', want=FIXTURE, what='PICK')
  check('pick 255 chunk 0 tool 1 tile 129 pal 1' in out.split('apply status')[1], 'PICK takes the tile and palette on top: the tile tool')
  out = edit('cursor', '11', '6', 'tool', '5', 'apply', want=FIXTURE, what='PICK a stamp')
  check(' tool 3 tile 128 pal 0 stamp 1 ' in out.split('apply status')[1], 'PICK takes the stamp: the stamp tool')
  # collision (milestone 7): the collision tool's cell and rectangle, a number where it has one, Set on the selection
  edit('cursor', '12', '3', 'tool', '8', 'coll', '1', 'apply',
       want=after(sprites_a, '  COLLISION  SOLID, 12, 3'), what='a collision cell')
  edit('anchor', '4', '5', 'cursor', '2', '2', 'tool', '8', 'coll', '2', 'apply',
       want=after(sprites_a, '  COLLISION_FILL WATER, 2, 2, 5, 6'), what='a collision rectangle')
  edit('cursor', '12', '3', 'tool', '8', 'coll', '3', 'extra', '4', 'apply',
       want=after(sprites_a, '  COLLISION  DOOR, 12, 3, 4'), what='a door cell: its number')
  edit('pick', '1', '0', 'coll', '4', 'extra', '7', 'collide',
       want=FIXTURE.replace('  TILE       NONE, 8, 1, 129, 1\n', '  TILE       TEXT, 8, 1, 129, 1, 7\n'), what='Set: a tile given TEXT and its number')
  edit('pick', '3', '0', 'coll', '6', 'collide',
       want=FIXTURE.replace('  STAMP_FILL DOOR, 2, 8, 6, 10, GBStampBox, 0\n', '  STAMP_FILL GRASS, 2, 8, 6, 10, GBStampBox\n'), what='Set: a door made grass, its number dropped')
  edit('pick', '0', '0', 'coll', '0', 'collide', 'undo', want=FIXTURE, what='Set undone')
  # a TEXT's number written as its constant (MAPSAVE.MOD), where there's such a TEXT
  edit('cursor', '12', '3', 'tool', '8', 'coll', '4', 'extra', '0', 'apply',
       want=after(sprites_a, '  COLLISION  TEXT, 12, 3, MAP_TEST_TEXT_HELLO'), what='a text cell: its constant')
  more = FIXTURE.replace('  ; a comment line, kept\n', '  TEXT BYE, "Bye"\n  ; a comment line, kept\n')
  edit('pick', '1', '0', 'coll', '4', 'extra', '1', 'collide', text=more,
       want=more.replace('  TILE       NONE, 8, 1, 129, 1\n', '  TILE       TEXT, 8, 1, 129, 1, MAP_TEST_TEXT_BYE\n'), what='Set: the second TEXT\'s constant')
  # the chunk box (MAPCHUNK.MOD), at the cursor's chunk (A): keys u d l r a b
  chunk_a = '  CHUNK A, 0, 0, 0, A, B, A, A ;First\n'
  chunk_b = '  CHUNK B, 129, 2, MAP_TEST_AREA_FIELD, B, B, B, A\n'
  out = edit('chunk', 'rdra', want=FIXTURE.replace(chunk_a, '  CHUNK A, 1, 1, 0, A, B, A, A ;First\n'), what='the chunk\'s tile and palette')
  check(' dirty 1 ' in out.split('chunk status')[1], 'a chunk edited: dirty')
  edit('chunk', 'dddddraa', want=FIXTURE.replace(chunk_a, '  CHUNK A, 0, 0, 0, A, B, A, B ;First\n')
       .replace(chunk_b, '  CHUNK B, 129, 2, MAP_TEST_AREA_FIELD, B, A, B, A\n'), what='a link west, linked back')
  edit('chunk', 'dddddrada', want=FIXTURE.replace(chunk_a, '  CHUNK A, 0, 0, 0, A, B, A, B ;First\n'), what='a link west, one way')
  edit('chunk', 'ddddddauuuulaa', want=FIXTURE.replace(chunk_a, '  CHUNK A, 0, 0, 0, CHUNK_2, B, A, A ;First\n')
       .replace('  CHUNKS 2\n', '  CHUNKS 3\n')
       .replace('  CHUNK_END\n\n  SCRIPTS', '  CHUNK_END\n\n  CHUNK CHUNK_2, 0, 0, 0, CHUNK_2, CHUNK_2, A, CHUNK_2\n  SPRITES\n  CHUNK_END\n\n  SCRIPTS'),
       what='a new chunk north, linked back')
  edit('chunk', 'rdrddrb', want=FIXTURE, what='the chunk box let go')
  out = edit('chunk', 'rdra', 'cursor', '12', '3', 'tool', '1', 'apply', 'undo',
             want=FIXTURE.replace(chunk_a, '  CHUNK A, 1, 1, 0, A, B, A, A ;First\n'), what='a chunk edit, then an edit undone')
  check(' dirty 1 ' in out.split('undo status')[1], 'a chunk edit isn\'t undone: still dirty')
  # the door box (MAPDOOR.MOD): door 0 (the panel's) changed; a new one to another map's chunk; let go
  door = '  DOOR MAP_TEST, MAP_TEST_CHUNK_B, 2, 3, 128 ;Way out\n'
  edit('coll', '3', 'extra', '0', 'door', 'ddldra', want=FIXTURE.replace(door, '  DOOR MAP_TEST, MAP_TEST_CHUNK_A, 3, 3, 128 ;Way out\n'),
       what='a door\'s chunk and x')
  out = edit('door', 'drdrdddra', 'door', '', want=FIXTURE.replace(door, door + '  DOOR MAP_OTHER, MAP_OTHER_CHUNK_ROOM, 16, 16, 0 ;ROOM\n'),
             what='a new door to another map\'s chunk, facing left')
  shown = out.split('door status')[2].split('\n')[:3]
  check(shown[0].endswith(' 1 ROOM') and shown[1].endswith(' Other') and shown[2].endswith(' ROOM'),
        f'the new door opened again (the panel\'s): named, its map and chunk by name {shown}')
  edit('door', 'drdrb', want=FIXTURE, what='the door box let go')
  # undo and redo
  edit('cursor', '12', '3', 'tool', '1', 'tile', '130', 'apply', 'pick', '2', '0', 'delete', 'undo', 'undo', want=FIXTURE,
       what='two edits undone')
  edit('cursor', '12', '3', 'tool', '1', 'tile', '130', 'apply', 'pick', '2', '0', 'delete', 'undo', 'undo', 'redo', 'redo',
       want=after(sprites_a, '  TILE       NONE, 12, 3, 130, 0').replace('  STAMP      TEXT, 10, 5, GBStampBox, MAP_TEST_TEXT_HELLO ;Sign\n', ''),
       what='two edits undone and done again')
  edit('pick', '1', '0', 'later', 'undo', want=FIXTURE, what='a swap undone')
  edit('pick', '1', '0', 'tool', '6', 'cursor', '3', '7', 'apply', 'undo', want=FIXTURE, what='a move undone')
  out = edit('undo', want=FIXTURE, what='nothing to undo')
  check(f'footer #{STRINGS["MAP_NOTHING"]}' in out, 'nothing to undo: said')
  # a chunk that isn't understood isn't edited
  with tempfile.TemporaryDirectory() as tmp:
    text = FIXTURE.replace('  TILE       NONE, 8, 1, 129, 1\n', '  TILE       NONE, 8, 1, 129, 1\n  SPLINE 1\n')
    root = card(tmp, {name: text, 'map_stamps.gbstamp': STAMPS})
    out = host(root, name, 'load', 'cursor', '12', '3', 'tool', '1', 'apply', 'save')
    check((root / 'maps' / name).read_text() == bumped(text) and f'#{STRINGS["MAP_READ_ONLY_CHUNK"]}' in out,
          'a read only chunk: not edited, said')
  # dirty: an edit, then undone; a save clears undo
  with tempfile.TemporaryDirectory() as tmp:
    root = card(tmp, {name: FIXTURE, 'map_stamps.gbstamp': STAMPS})
    out = host(root, name, 'load', 'cursor', '12', '3', 'tool', '1', 'apply', 'undo', 'redo', 'save', 'undo', env={'MAPDOC_CONTEXT': '1'})
    ctx = [l for l in out.splitlines() if l.startswith('  pick')]
    check([' dirty 1 ' in ctx[1], ' dirty 0 ' in ctx[2], ' dirty 1 ' in ctx[3], ' dirty 0 ' in ctx[4]] == [True] * 4 and
          f'undo status 2 state 3 box footer #{STRINGS["MAP_NOTHING"]}' in out, 'dirty after an edit, not once it\'s undone; SAVE clears undo')


def template():
  """an empty .gbmap opened: MAPCHUNK.MOD's template read as the map (dirty), written by the first SAVE"""
  want = ('INCLUDE "src/map_format.inc"\n\n  MAP_BEGIN New_Room, _New_RoomTiles, _WorldSpritesTiles\n  MAP_REVISION 1\n\n' +
          '  BG_PALETTE     31,31,31, 21,21,21, 10,10,10\n' * 8 + '  SPRITE_PALETTE 31,31,31, 21,21,21, 0,0,0\n' * 8 +
          '\n  TEXTS\n\n  DOORS\n\n  CHUNKS 1\n\n  CHUNK CHUNK_0, 128, 0, 0, CHUNK_0, CHUNK_0, CHUNK_0, CHUNK_0\n'
          '  SPRITES\n  CHUNK_END\n\n  SCRIPTS\n\n  ITEMS\n\n  AREAS 0\n\n  TILE_ANIMS\n\n  MAP_END\n')
  with tempfile.TemporaryDirectory() as tmp:
    root = card(tmp, {'New Room.gbmap': '', 'map_stamps.gbstamp': STAMPS})
    out = host(root, 'New Room.gbmap', 'load', 'save', env={'MAPDOC_CONTEXT': '1'})
    ctx = [l for l in out.splitlines() if l.startswith('  pick')]
    check(out.startswith('load status 2 state 4') and ' dirty 1 ' in ctx[0] and ' dirty 0 ' in ctx[1], 'an empty map: the template, dirty till saved' + ('' if ' dirty 1 ' in ctx[0] else out))
    saved = (root / 'maps' / 'New Room.gbmap').read_text()
    check(saved == want, 'the template saved' + ('' if saved == want else f'\n{saved}'))
    out = host(root, 'New Room.gbmap', 'load', 'chunk', 'ddddddauuuulaa', 'save')
    saved = (root / 'maps' / 'New Room.gbmap').read_text()
    check('  CHUNK CHUNK_0, 128, 0, 0, CHUNK_1, CHUNK_0, CHUNK_0, CHUNK_0\n' in saved and
          '  CHUNK CHUNK_1, 128, 0, 0, CHUNK_1, CHUNK_1, CHUNK_0, CHUNK_1\n' in saved and '  CHUNKS 2\n' in saved,
          'the new map: a room added north of its chunk, linked back' + ('' if 'CHUNK_1, CHUNK_1, CHUNK_0' in saved else f'\n{saved}{out}'))
    out = host(root, 'New Room.gbmap', 'load', 'door', 'ddra', 'save')
    saved = (root / 'maps' / 'New Room.gbmap').read_text()
    ok = '  DOORS\n  DOOR MAP_NEW_ROOM, MAP_NEW_ROOM_CHUNK_CHUNK_1, 16, 16, 192 ;CHUNK_1\n\n  CHUNKS 2' in saved
    check(ok, 'the new map\'s first door, to its new room' + ('' if ok else f'\n{saved}{out}'))


def main():
  build()
  round_trip('Test.gbmap', FIXTURE)
  round_trip('Areas.gbmap', FIXTURE.replace('  ENCOUNTER NUM_PIDGE, 3, THROW_RIGHT | BAT_RIGHT, 108\n', # (Unity's padding)
             '  ENCOUNTER NUM_PIDGE,    3, THROW_RIGHT | BAT_RIGHT, 108\n  ENCOUNTER NUM_RAT_TAIL, 3, THROW_LEFT, 216\n'))
  image('Test.gbmap', FIXTURE, STAMPS)
  if (BEISBOL / 'maps').exists():
    stamps = (BEISBOL / 'maps/map_stamps.gbstamp').read_text()
    for path in sorted((BEISBOL / 'maps').glob('*.gbmap')):
      text = path.read_bytes()
      if b'map_format.inc' not in text:
        print(f'skip: {path.name} is v1')
        continue
      round_trip(path.name, text, stamps)
      image(path.name, text, stamps)
  else:
    print(f'skip: Beisbol\'s maps ({BEISBOL}/maps isn\'t there)')
  malformed()
  saving()
  editing()
  template()
  print(f'test_map_doc: {"FAILED " + str(failed) if failed else "passed"}')
  return 1 if failed else 0


if __name__ == '__main__':
  sys.exit(main())
