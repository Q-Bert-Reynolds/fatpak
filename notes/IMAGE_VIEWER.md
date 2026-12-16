# PNG viewer and editor

[Architecture](ARCHITECTURE.md) · [Modules](MODULES.md) · [Game
development](GAME_ENGINE.md#pixel-palette-and-font-tools) · [Map editor](MAP_EDITOR.md)

Status: plan (2026-12-16); phase 1 (the decoder core) done, phase 2 next. FatPak edits raw 2bpp `.tiles` and Beisbol
`.tilemap` files (TILEVIEW/TILETOOL, TMAPVIEW/TMAPTOOL), but the sources those come from are
PNGs that only `img2rgbds.py` on a PC can convert. This editor opens the PNG itself, edits
it the way the tile and tilemap editors do, saves it as a PNG, and exports the `.tile`,
`.tiles` and `.tilemap` files `img2rgbds.py` would write.

The old plan (before 9f55da9) staged the PNG in cartridge SRAM for a standalone
`VIEWER.GBC`. It is superseded: modules now have file access (`ModLoad`, `ModStream`), PSRAM
holds the history, and GIT.MOD already inflates zlib. See [Standalone
alternative](#standalone-alternative).

## What the reference uses

`~/Projects/beisbol/beisbolgb/img` has 267 PNGs. Phase 1–5 cover the 216 that are
greyscale or indexed (the 51 RGB/RGBA ones come later):

| Colour type | Bit depth | Files | Examples |
| --- | --- | --- | --- |
| 0 greyscale | 8 | 92 | `players/*.png` (most) |
| 4 grey + alpha | 8 | 69 | `players/*`, `title/intro/*`, `version.png` |
| 3 indexed | 8 | 47 | `ui_font.png`, `maps/*.png`, SGB borders |
| 3 indexed | 4 | 5 | |
| 3 indexed | 2 | 3 | |

Measured on all 216 (scratch script, 2026-12-16):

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
byte, alpha ignored), as Game Boy colour 0–3 (0 white).

## Design

### The image in PSRAM

The decoded image is kept as PNG scanlines, each row still headed by its filter byte (set
to 0 once unfiltered), in the colour type and bit depth of the file. This is lossless for
every reference image: unedited pixels, stray greys, alpha and mixed-palette cells all
save back as they were. Pixel reads and writes go through one function pair that knows
the format (1/2/4/8 bits, 1 or 2 bytes a pixel). Saving is these rows as they are.

Painting writes the shade's value in the image's own terms: indexed `cell palette × 4 +
(3 - colour)`, greyscale the value the image already uses for that shade (else 0, 85, 170,
255), alpha left as it was. The cell's palette is the majority `index / 4` in it, as
`img2rgbds.py` computes its palette map.

The editors' view of it is derived: the image's cells deduplicated into at most 256 tiles
(key: the 16 tile bytes and, on GBC, the cell's palette) and a map of tile numbers, as
TMAPVIEW draws a `.tilemap`. An edit updates the image rows, then the edited cell's tile
(a new tile number if it no longer matches a shared tile).

PSRAM (the viewers' blocks, `$0200-$03ff`, one viewer at a time):

| Blocks | Use |
| --- | --- |
| `$0200` | State across modules and the menu (`PngState`) |
| `$0201-$0202` | PLTE (up to 256 RGB entries) |
| `$0203-$0207` | tRNS and small chunks kept for saving |
| `$0208-$020f` | Display tiles (256 × 16 bytes) |
| `$0210-$0211` | Cell map: tile number per cell (up to 32×32) |
| `$0212-$023f` | Undo ring |
| `$0240-$029f` | The PNG file as read (`ModLoad`, up to 48 KiB) |
| `$02a0-$03bf` | The image rows (up to 140 KiB: 256×256 grey+alpha with filter bytes) |
| `$03c0-$03fe` | Export and save scratch |

### Modules

A wide module can't read keys (no VBlank), and the inflater alone is about 2.7 KB of the
7,424-byte page plus 1 KB of tables, so the work splits like the map editor's:

| Module | Pages | Job |
| --- | --- | --- |
| `PNGVIEW.MOD` | 1 | The view and A's tools, interactive (TMAPVIEW/TILEVIEW-like) |
| `PNGTOOL.MOD` | 1 | Tool panel, undo/redo, the question when leaving with edits |
| `PNGLOAD.MOD` | 1–2 | Chunks, inflate, unfilter into the image rows; builds the tiles and map |
| `PNGSAVE.MOD` | 1–2 | SAVE / SAVE AS as PNG; EXPORT of `.tile`, `.tiles`, `.tilemap` (and `.asm`) |

Host: `.png` gets `KIND_PNG` in `ViewKind`, and runs through the map editor's chain
(`ViewMap`/`MapModule`, `MapContext.run`, `MAP_RUN`): the PNG modules' run numbers follow
`MAP_DOOR`, their paths are strings after `S_MAPDOOR_PATH`, and their module IDs follow
`MODULE_MAPDOOR`, so `MapModule` needs no new code. The PNG editor uses `MENU_MAP`'s file
menu (SAVE, SAVE AS, REVERT; REBUILD hidden or used as EXPORT). Its state goes in
`MapContext`'s editor union. The host's free bytes on pages 7, 12 and 15 must be measured
before choosing this; ShowFileView's frame can't grow (see the map editor's notes).

Shared code in `modules/lib/png.c` (pixel access, cell palette, shade↔value) and
`modules/git/git_inflate.c` used as is (`GitInByte`/`GitOutByte`/`GitOutBack` read the file
and write/read the image rows in PSRAM, stepping over IDAT chunk boundaries).

### Decoding (PNGLOAD)

1. Signature, then chunks: IHDR first (reject interlaced, colour types 2/6, 16-bit,
   width or height over 256, decoded size over the image blocks); PLTE and tRNS kept;
   unknown critical chunks rejected; ancillary chunks skipped (their offsets noted for
   saving). CRC-32 checked on IHDR/PLTE/IDAT.
2. IDAT data, across any number of IDAT chunks, inflated straight into the image rows
   (the output is exactly `height × (1 + stride)` bytes; more or less is an error).
   `GitOutBack` reads the rows already written, so no separate 32 KiB history.
3. Unfilter in place, row by row, through two WRAM row buffers (up to 513 bytes each).
4. Build the display tiles and map; report a cell count over 256 tiles as view-only
   (later: stream the visible cells).

Speed: GIT's inflater decodes a bit at a time. Estimate a few seconds for the largest
reference file on CGB; ModProgress during it. An asm `Decode` is the first optimisation if
needed.

### Viewing (PNGVIEW)

The image on the BG map (`ModBackground`), its deduplicated tiles loaded once and scrolled
like TMAPVIEW: GBC with the PNG's PLTE colours (BGR555, four a palette, a cell's palette
from its majority index; greys for greyscale), DMG and SGB at 160×144 in greys. A cursor
sprite on a cell, the d-pad moving it (B held: four cells), the view following.
SGB fullscreen: TMAPVIEW's SNES map path, view only at first.

### Editing

Two views of one image, toggled from the tool panel:

- **Pixel view** (TILEVIEW's layout): the cursor's cell 8× with its 2× and 1× copies, the
  image below as the sheet (its own width, not 16 a row). Pencil, fill (within the cell),
  picker, colour 0–3; flips, rotate, shifts, copy/paste on the cell. A tile shared by
  several cells is edited only where the cursor is (the image is pixels, not a tileset).
- **Cell view** (TMAPVIEW's): the image whole, a cell at a time: stamp a copied cell,
  fill same cells, picker, flip a cell; on indexed images, the cell's palette (shifts its
  indices by a multiple of 4).

Undo steps hold a cell's rows before the change (8 rows × up to 4 bytes for ≤8-bit, 8 for
grey+alpha), as TILETOOL's hold a tile.

### Saving (PNGSAVE)

The same IHDR (type, depth, size), the kept chunks in their original order (tIME dropped:
it would be wrong), one IDAT of zlib stored blocks (GIT's `GitStoredHeader`/Adler-32, rows
with filter 0), IEND. CRC-32 with a 16-entry nibble table. A stored file is about the size
of the decoded image (≤ 74 KB for the reference); compression (fixed Huffman with run
lengths) can come later and must still round-trip.

### Exporting (PNGSAVE, FILE > EXPORT)

Bytes identical to `img2rgbds.py`'s for the same image, beside the PNG:

| Image | Outputs |
| --- | --- |
| `ui_font`, `simulation`, `baseball_fx`, anything under `maps/` | `<name>.tiles`, every cell in order, no map |
| Other images in `img/`, `players/`, `coaches/`, `maps/` | Deduplicated `<name>.tiles`, `<name>.tilemap` (`_2x` expanded), `<name>.asm` (TILE_COUNT, ROWS/COLUMNS, Colors and PaletteMap for indexed outside `players/`) |
| Images in other folders | Folder sets: one tileset for the folder's PNGs, or a `<name>.tile` each when every image there is one cell (`play/count/`); later, since it needs each PNG of the folder decoded in turn |

`avatar`, GIF and `sgb_border` rules stay on the PC for now.

## Phases

1. **Decoder core, PC-tested.** Done: `modules/lib/png.c` (chunks, CRC-32, IDAT through
   GIT's inflater, unfilter, `PngSample`/`PngTileLine`), checked by `python3
   tests/test_png.py`. All 216 greyscale/indexed reference PNGs decode to PIL's pixels and
   `gb_encode`'s tiles and palette map. Every depth and colour type it reads, each filter
   alone, IDAT a byte a chunk, ancillary chunks and 256×256 also pass. Truncated, bad-CRC,
   bad-zlib, wrong-length, filter-5, RGB, 16-bit, interlaced, oversized and
   unknown-critical inputs stop with the right code. It compiles for sm83 without runtime
   helpers. Chunks are limited to 64 KiB (16-bit lengths).
2. **PNGLOAD + PNGVIEW, read-only.** Host `KIND_PNG` through the map chain. Gearboy test:
   open `ui_font.png` and a player, compare VRAM tiles and palettes against the PC decode.
3. **Saving and pixel editing.** PNGSAVE's PNG writer (re-read by PIL in tests; an
   unedited save decodes to identical pixels), pixel view, PNGTOOL panel and undo,
   leave-with-edits question.
4. **Export.** FILE > EXPORT writes `.tile`/`.tiles`/`.tilemap`/`.asm`; Gearboy test diffs
   them against `img2rgbds.py`'s on a card image.
5. **Cell view** tools and palettes.
6. Later: folder sets, SGB fullscreen editing, compressed saving, an asm inflater, RGB/RGBA
   (quantised to the nearest shade) and GIF.

## Standalone alternative

A separate viewer ROM could exchange data through MBC5 cartridge RAM, but it would lose
normal OS file access and need a dedicated launch/return protocol. The ordinary game
launcher loads saves, so staging an image in SRAM and then calling `LaunchGame` would
risk overwriting it. No `VIEWER.GBC` is planned; the
[standalone application plan](GAME_ENGINE.md#standalone-applications-only-if-needed)
applies only if a measured module limitation requires it.
