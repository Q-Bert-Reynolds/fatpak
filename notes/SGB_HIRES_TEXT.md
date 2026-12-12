# 512×448 character text

Status: implemented in the GB frontend and SNES kernel; TV legibility and hardware
performance still need validation. See [SGB.md](SGB.md#512x448-character-text-text-1)
for the wire format.

SETTINGS > RESOLUTION offers 160×144, 256×224 and 512×448 on SGB. At 512×448, text
always uses 8×8 character tiles; the saved FONT choice returns at 256×224. The SNES grid
is 64×56, with 62 usable columns and 54 text rows between bars. The frontend keeps
horizontal positions in 4-pixel units, so its 248-unit text width fits existing
byte-sized coordinates. Each glyph occupies 8×8 hi-res pixels, half the displayed height
of a 256×224 text row.

## Rendering

`snes/char.s` runs in the kernel extension. TEXT 1 selects Mode 5 with interlace:

- BG1 shows even columns; BG2 shows odd columns with an 8-pixel scroll offset. Each
  glyph is followed by a blank tile so the other layer shows through.
- Font upload supplies 524 tiles: glyph/blank pairs for both layers and six box-drawing
  pieces. BG1 is 4bpp, BG2 is 2bpp; their maps are 32×64 entries.
- Eight palette classes cover six ink colours, selected text and inverse text.
- Bars, boxes and the OSK share the character grid. The cursor uses OAM.

Maps use TEXT 0. `_SGBCellsMap` temporarily restores 256×224 text geometry while the map
is open; closing it restores TEXT 1 and redraws the text. The map itself can still use
its 512×448 mode.

## GB row storage

Fullscreen rows live in PSRAM at `SGB_ROWS_BLOCK` (`$3BB0`): four rows per 512-byte
block, each containing 64 characters and 64 styles. One WRAM staging row
(`wide_staging`) serves reads and writes. `RenderRowAddress` writes back its previous
row before staging another; `RenderRowRead` stages read-only data for the sender. Row
layout and scrolling preserve the text buffer's window.

Per-row tables support `MAX_SCREEN_ROWS` (56). GB-only renderer tables remain at
`GB_MAX_ROWS`; the drawn-character cache uses block hashes. These changes avoid a 7 KiB
fullscreen row array in WRAM.

## Verification

- `tests/run_sgb_text_kernel.sh`: real SNES rendering in Mesen, including styled rows,
  selection, alignment, boxes, OSK, progress, cursor and scrolling.
- `tests/run_sgb_text.sh`: GB menus, resolution switching, browser/editor rows,
  scrolling, map entry/exit and return to 256×224 in Gearboy.
- `tests/run_sgb_text_session.sh`: frontend recording replayed on the real kernel.

Remaining checks: 8×8 glyph legibility and interlace flicker on a TV, and editing
latency with PSRAM-backed rows on physical SGB hardware.
