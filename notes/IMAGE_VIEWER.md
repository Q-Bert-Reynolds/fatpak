# PNG viewer and editor

[Architecture](ARCHITECTURE.md) · [Modules](MODULES.md) · [Game
development](GAME_ENGINE.md#pixel-palette-and-font-tools) · [Map editor](MAP_EDITOR.md)

Status (2026-12-16): built and PC-tested (phases 1–5); device testing next. FatPak edits raw 2bpp `.tiles` and Beisbol
`.tilemap` files (TILEVIEW/TILETOOL, TMAPVIEW/TMAPTOOL), but the sources those come from are
PNGs that only `img2rgbds.py` on a PC can convert. This editor opens the PNG itself, edits
it the way the tile and tilemap editors do, saves it as a PNG, and exports the `.tile`,
`.tiles` and `.tilemap` files `img2rgbds.py` would write.

The old plan (before 9f55da9) staged the PNG in cartridge SRAM for a standalone
`VIEWER.GBC`. It is superseded: modules now have file access (`ModLoad`, `ModStream`), PSRAM
holds the history, and GIT.MOD already inflates zlib. See [Standalone
alternative](#standalone-alternative).

## What the reference uses

`~/Projects/beisbol/beisbolgb/img` has 267 PNGs, all of them read:

| Colour type | Bit depth | Files | Examples |
| --- | --- | --- | --- |
| 0 greyscale | 8 | 92 | `players/*.png` (most) |
| 4 grey + alpha | 8 | 69 | `players/*`, `title/intro/*`, `version.png` |
| 3 indexed | 8 | 47 | `ui_font.png`, `maps/*.png`, SGB borders |
| 3 indexed | 4 | 5 | |
| 3 indexed | 2 | 3 | |
| 6 RGBA | 8 | 47 | `play/*`, version sprites, `field.png` and two SGB borders (256×256) |
| 2 RGB | 8 | 4 | `health_bar.png`, `simulation.png`, `maps/businesses.png`, `intro_baseball.png` |

The RGB/RGBA ones are grey (R = G = B) but for `baseball_fx.png` and the two RGBA SGB
borders; their alpha is always 255.

Measured on the 216 greyscale and indexed ones (scratch script, 2026-12-16):

- None interlaced, each has one IDAT, all start with a dynamic Huffman block, zlib windows
  256 B–32 KiB. Filters 0–4 all occur (Average once).
- Largest file 21,304 bytes (`players/110Smokey.png`), largest image 256×256 (SGB
  borders), largest decoded size 256×144 grey+alpha (73,872 bytes with filter bytes).
- Every width and height is a multiple of 8.
- Greys are 0, 85, 170, 255 apart from 98 stray pixels (78, 156, 213, 254). Alpha is
  always 255.
- Indexed images use `index / 4` as the cell's GBC palette and `index % 4` as the shade
  (`img2rgbds.py`'s `gb_encode`). Eight of them mix palettes inside a cell (players 001–003,
  three coaches, both SGB borders), so the editor can't keep only 2bpp tiles and a palette
  per cell without losing data.
- The most distinct 8×8 cells in one image is 151 (`home_version_sgb_border.png`): every
  image's deduplicated tiles fit the BG's tile slots at once.
- Chunks besides IHDR/PLTE/IDAT/IEND: pHYs and tIME in all, zTXt, iCCP, sRGB/gAMA/cHRM,
  bKGD, iTXt, tEXt.

`img2rgbds.py`'s shade: indexed `3 - index % 4`, grey `3 - (grey >> 6)` (LA: the grey
byte, alpha ignored; RGB/RGBA: `px[0]`, the red byte), as Game Boy colour 0–3 (0 white).

## Design

### The image in PSRAM

The decoded image is kept as PNG scanlines, each row still headed by its filter byte (set
to 0 once unfiltered), in the colour type and bit depth of the file. This is lossless for
every reference image: unedited pixels, stray greys, alpha and mixed-palette cells all
save back as they were. Pixel reads and writes go through one function pair that knows
the format (1/2/4/8 bits, 1 or 2 bytes a pixel). Saving is these rows as they are.

Painting writes the shade's value in the image's own terms: indexed `cell palette × 4 +
(3 - colour)`, greyscale the value the image already uses for that shade (else 0, 85, 170,
255), RGB/RGBA that grey in R, G and B; alpha left as it was.

An RGB/RGBA pixel, as the edits pass it around (16 bits, like grey + alpha's grey and
alpha), is its red byte (the shade) and its colour's entry in `PNG_COLOURS` (R, G, B, A).
The table is made as cells are read, not at loading: 254 colours, past which a cell read
takes the first entry of the same shade (so only an image with more colours than that,
edited, loses colour; unedited cells are never rewritten).

Rows over `PNG_ROWS` (a 256×256 RGBA image's 262,400 bytes: `field.png`, the RGBA SGB
borders) go to the large-file add buffer (`ADD_BLOCK`, `$0400`), which nothing else uses
unless a large file is open; `ModStat(MODULE_STAT_LARGE)` says if one is, and then the PNG
can't open (`PNG_LARGE`), as maps can't. The cell's palette is the majority `index / 4` in it, as
`img2rgbds.py` computes its palette map.

The editors' view of it is derived: the image's cells deduplicated into at most 256 tiles
(key: the 16 tile bytes and, on GBC, the cell's palette) and a map of tile numbers, as
TMAPVIEW draws a `.tilemap`. An edit updates the image rows, then the edited cell's tile
(a new tile number if it no longer matches a shared tile).

PSRAM (the viewers' blocks, one viewer at a time; `modules/lib/pngdoc.h`):

| Blocks | Use |
| --- | --- |
| `$0200` | State across modules and the menu (`PngState`) |
| `$0201-$0208` | Display tiles (256 × 16 bytes) |
| `$0209-$020a` | Cell map: a tile number a cell |
| `$020b-$020c` | A palette a cell (bit 7: the cell fill's mark) |
| `$020d` | The copied cell (64 pixels × 2 bytes) |
| `$020e` | Kept chunks: file offset and length, 4 bytes each (up to 128) |
| `$020f-$0210` | PLTE's RGB bytes |
| `$0211-$0214` | The cell fill's queue |
| `$0215-$0216` | RGB/RGBA colours: 4 bytes an entry, entry 0's first byte the next free |
| `$0217` | A GIF's frame delays: centiseconds, 2 bytes a frame |
| `$0220-$023f` | Undo ring: 64 steps of 256 bytes (a cell's 64 pixels before the change, its place, joined to the step before) |
| `$0240-$029f` | The PNG file as read (`ModLoad`, up to 48 KiB) |
| `$02a0-$03bf` | The image rows (up to 144 KiB: 256×256 grey+alpha with filter bytes); bigger ones at `$0400-$0601` |
| `$03c0-$03fe` | Scratch: REBUILD's (its tileset, hashes, map, palettes), the LZW tables, GIFPLAY's tiles and frames |

### Modules

Each fits one 7,424-byte page but PNGLOAD, which is wide (no keys or frame waits: it reports
errors through `PngState.error` for PNGVIEW to show):

| Module | Run | Job |
| --- | --- | --- |
| `PNGVIEW.MOD` | 18 | The cell view, A's cell tools (stamp, fill, picker), PngDispatch of the menu's choices |
| `PNGEDIT.MOD` | 19 | The pixel view (TILEVIEW's layout), A's pixel tools (pencil, fill in the cell, picker) |
| `PNGTOOL.MOD` | 20 | The tool panel (Select), the question when leaving with edits |
| `PNGLOAD.MOD` | 21 | Chunks, inflate, unfilter into the image rows (a GIF: LZW); the tiles, map and palettes (3 pages) |
| `PNGSAVE.MOD` | 22 | SAVE / SAVE AS as a PNG |
| `PNGEXP.MOD` | 23 | FILE > REBUILD: `.tiles`, `.tilemap`, `.asm` as `img2rgbds.py` writes them |
| `PNGDO.MOD` | 24 | The edits: undo, redo, delete, flips, rotate, shifts, next palette |
| `PNGSGB.MOD` | 25 | The cell view in SGB fullscreen (scrolling, view only) |
| `GIFSAVE.MOD` | 26 | SAVE / SAVE AS for a GIF (PNGSAVE forwards it) |
| `GIFPLAY.MOD` | 27 | A GIF's frames played (the panel's PLAY, through PNGDO); the frame to edit |

Host: `ViewKind` gives `.png` and `.gif` `KIND_MAP` (ShowFileView's page 12 has no room for more), and
MAPVIEW.MOD, the map's first module, hands them to PNGLOAD, so it runs through the map
editor's chain (`ViewMap`/`MapModule`, `MAP_RUN`): the run numbers follow `MAP_DOOR`, the paths are strings after
`S_MAPDOOR_PATH`, the module IDs follow `MODULE_MAPDOOR`. The menu is `MENU_MAP`'s: REBUILD
rebuilds the game's files, SAVE, SAVE AS, REVERT, EDIT's UNDO, REDO, DELETE (PngDispatch
routes them).

Shared code: `lib/png.c` (chunks, inflate through `git/git_inflate.c`, unfilter, tile
lines), `lib/pngpix.c` (`png`, `PngSample`), `lib/pngcrc.c`, `lib/pngdoc.c` (the state, PSRAM
access), `lib/pngcell.c` (a cell's pixels in and out, paint, palette, tile), `lib/pngundo.c`
(a cell's tile again after an edit, undo steps), `lib/pngredo.c` (undo and redo),
`lib/pngshow.c` (the cell view on the BG map), `lib/pngscan.c` and `lib/pngtile.c` (the cells' tiles from the rows:
PNGLOAD for an image, GIFPLAY for every frame together and the frame it stops on), `lib/gifread.c` (a GIF's frames, PNGLOAD), `lib/pngfile.c` (the save's file:
PNGSAVE and GIFSAVE).

### Decoding (PNGLOAD)

IHDR first (no interlacing or 16 bits; up to 256 a side); PLTE kept (RGB's suggested one too, unused);
unknown critical chunks rejected; ancillary chunks kept for saving (but tIME). CRC-32
checked. IDAT inflated straight into the image rows (`GitOutBack` reads the rows already
written), unfiltered in place, then the cells deduplicated into display tiles. Sizes not a
multiple of 8, or over 256 different cells, are refused with a reason.

### GIFs

A GIF (`GIF87a`/`GIF89a`) opens like an indexed PNG: its global palette as PLTE, each pixel its index (a
GIF's pixel value: the palette entry's red, the index above it). Every frame is LZW-decoded into the image
rows (`PNG_GIF`, a byte a pixel, each row's filter byte 0), one after another; frame 1 shown. The panel's
last button is PLAY (GIFPLAY, through PNGDO); the footer says `k/n`. GIFPLAY builds every frame's tiles together
(up to 256, in `PNG_SCRATCH`: the tiles, then each frame's tile numbers) and plays the frames in the cell view at
the camera, each for its delay (`PNG_DELAYS`, from the graphic control extensions; under 2 cs, 10 as browsers do),
writing the BG map cells that change; timed by `MODULE_STAT_FRAMES` (a frame is 5/3 cs; behind, frames are
skipped). A pauses and plays, left and right step a frame (paused), Select goes back to the panel on the frame
shown (its own tiles made; undo cleared if it isn't the one edited), Start to the menu. Frames needing over 256
tiles together: a box, the panel again.
Painting uses, for each shade, the first palette index of that shade no frame makes transparent. Refused:
frames not the whole image, local palettes, interlacing, more frames than `PNG_CHUNK_MAX - 1`. Disposal and
transparency aren't shown (a frame is its own indices, as `img2rgbds.py` reads every reference GIF).

GIFSAVE copies the file as it came (extensions, delays, loop, transparency) but each frame's image data,
which it LZW-encodes again (a trie in PSRAM scratch). REBUILD writes what `img2rgbds.py`'s `gif_to_asm`
does: one shared `<name>.tiles`, `<name><k>.tilemap` for each frame, `<name>.asm`; a still GIF is refused
as `img2rgbds.py` skips it.

### Viewing and editing

- **Cell view** (PNGVIEW, TMAPVIEW's): the image on the BG map in its PLTE colours (GBC;
  greys on DMG and SGB), a cursor sprite on a cell; d-pad moves (B held: 4 cells). A: the
  pencil stamps the copied cell (held while moving: a stroke, one undo), the fill stamps
  over the matching cells joined to it (up to 64), the picker copies a cell. With nothing
  copied, the pencil opens the pixel view.
- **Pixel view** (PNGEDIT, TILEVIEW's): the cell 8× and the image around it below. Pencil,
  fill within the cell, picker; colours 0–3 painted in the cell's palette (greys: the
  image's own grey for the shade).
- **Panel** (Select, PNGTOOL): colours, tools, undo/redo, flips, rotate, shifts, the other
  view, next palette. Over the cell view an edit runs PNGDO and comes back to the panel.
- **SGB fullscreen** (PNGSGB): the SNES map, scrolled a pixel a frame; no editing.

### Saving (PNGSAVE)

The same IHDR, the kept chunks before and after IDAT as they came, IDAT compressed with
fixed Huffman codes (matches with the row above, 1–2 bytes or an RGB(A) pixel back) in chunks of 388
bytes, IEND. Written to `.tmp`, then swapped in through `.bak`: a failed save leaves the
PNG as it was.

### Rebuilding (PNGEXP, FILE > REBUILD)

Bytes identical to `img2rgbds.py`'s for the same image, beside the PNG:

| Image | Outputs |
| --- | --- |
| `ui_font`, `simulation`, `baseball_fx`, anything under `maps/` | `<name>.tiles` (every cell in order), `<name>.asm` |
| Other images in `img/`, `players/`, `coaches/`, `maps/` | Deduplicated `<name>.tiles`, `<name>.tilemap` (`_2x` expanded), `<name>.asm` (TILE_COUNT, ROWS/COLUMNS, Colors and PaletteMap for indexed outside `players/`) |
| Animated GIFs | `<name>.tiles` (shared), `<name><k>.tilemap` for each frame, `<name>.asm` |
| Folder sets (other folders), `sgb_border` | Not yet: a box says to rebuild on a PC |

## Tests

- `python3 tests/test_png.py`: the decoder against PIL and `gb_encode` (267 reference PNGs,
  every format and filter, damaged and unsupported inputs).
- `python3 tests/test_png_doc.py`: PNGLOAD, PNGSAVE, PNGEXP and PNGDO built natively with
  16-bit ints (`tests/png_host.c`). Every reference PNG loads to `gb_encode`'s tiles and
  palettes and saves to the same pixels, palette and chunks (PIL reads it); failed writes
  and renames leave the PNG; REBUILD matches `img2rgbds.py` byte for byte for all 212
  images it covers; each edit changes just its cell as PIL says (RGB/RGBA: colours and
  alpha kept), undo and redo restore it; a full colour table keeps shades; a 256×256 RGBA
  image loads and saves, and is refused while a large file is open (`PNGDOC_LARGE=1`). The 44 reference
  GIFs: every frame loads to `gif_to_asm`'s tiles, saves to the same frames, delays, loop and
  transparency as PIL reads them, and REBUILDs byte for byte; a frame's edits, undo and redo.
- `FATPAK_ONLY=pngedit` and `FATPAK_ONLY=gifedit` `tests/run_browser_menu.sh`: the editor in Gearboy (a GIF
  played: its frames in turn, paused, stepped, edited from the frame shown).

## Phases

1. **Decoder core.** Done.
2. **PNGLOAD + PNGVIEW, read-only.** Built, PC-tested; device test next.
3. **Saving and pixel editing.** Built, PC-tested (save, edits, undo).
4. **Rebuild.** Built, PC-tested byte for byte.
5. **Cell view** tools and palettes. Built.
6. Next: Gearboy and device tests of the views and panel. Later: folder sets, SGB
   fullscreen editing, an asm inflater. RGB/RGBA: done. GIF: done (frames, playback, editing, saving, REBUILD).

## Standalone alternative

A separate viewer ROM could exchange data through MBC5 cartridge RAM, but it would lose
normal OS file access and need a dedicated launch/return protocol. The ordinary game
launcher loads saves, so staging an image in SRAM and then calling `LaunchGame` would
risk overwriting it. No `VIEWER.GBC` is planned; the
[standalone application plan](GAME_ENGINE.md#standalone-applications-only-if-needed)
applies only if a measured module limitation requires it.
