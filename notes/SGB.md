# Super Game Boy fullscreen mode

Fullscreen text, UI, mouse input and BIOS return are implemented and covered by software
tests. The hello probe and channel bench have passed on SGB1; complete fullscreen
editing and the EverDrive launch/return cycle still need hardware validation. Text
supports 256×224 raster rows and 512×448 character cells. See
[SGB_HIRES_TEXT.md](SGB_HIRES_TEXT.md).

## Architecture

The GB keeps files, PSRAM, text buffers, undo, lexing, wrapping, layout and UI logic.
The SNES draws the 256×224 display and reports input. It receives glyphs, styles and
pixel positions, without needing filesystem or editor state. Fullscreen replaces the GB
picture and border with 28 rows of SNES-rendered text. The text area is 248 px wide.
Fonts 1–6 start at x=1, leaving the cursor in the preceding gap; font 0 retains x=0.
Rows are capped at 64 glyphs: 26 text rows with both bars. The five-row on-screen
keyboard (OSK) floats over the document in a centered 168×56 px bordered panel; text
remains visible on both sides. Opening it preserves all document rows and their scroll
position. Fonts and BGR555 colors come from the same assets as the GB/GBC UI.

The GB uploads SNES code/fonts using BIOS `DATA_TRN`, then issues `JUMP` (`$12`). The
uploaded program takes over the PPU, controller ports and ICD2. Subsequent bulk data
travels through LCD capture; replies use the four-player joypad registers. BIOS packets
are only needed during bootstrap.

| ICD2 register (SNES side) | Use |
| --- | --- |
| `$6000` read | Captured LCD row (bits 7–3) and write-buffer index (bits 1–0) |
| `$6001` write / `$7800` read | Select/read one of four 320-byte row buffers |
| `$6002` / `$7000–$700F` read | Packet-ready flag / last 16-byte GB packet |
| `$6003` write | GB reset/run, player count and clock divider |
| `$6004–$6007` write | Four joypad bytes carrying the SNES→GB mailbox |

Register behavior is exercised in Mesen; complete hardware transport validation is still
pending. See [Pan Docs](https://gbdev.io/pandocs/SGB_Command_System.html) and
[fullsnes](https://problemkaputt.de/fullsnes.htm) for hardware references.

### Game Boy frontend

SGB startup attempts fullscreen automatically after loading settings and restoring the
session, unless **SETTINGS → RESOLUTION** is 160x144. If takeover fails, **SETTINGS →
RESOLUTION → 256x224** remains available in BIOS mode to retry. Remove or rename
`SGB.DAT` to boot in BIOS mode for test ROMs. Startup, editing/saving, timeout recovery
and missing/corrupt/no-HELLO fallback checks are covered by the client test.

`SGBBOOT.MOD` loads and validates `/GBCSYS/SGB.DAT`, backs up video, installs the
host-bound renderer overlay, uploads SNES code/fonts, issues JUMP and waits for HELLO.
Missing/corrupt data or startup HELLO timeout restores the renderer and video. DMG/CGB
startup keeps its normal path. The short-lived bootstrap is a **module**; the renderer
is a persistent **overlay**, which remains callable while other modules borrow OS pages.
See [OVERLAYS.md](OVERLAYS.md) and [MODULES.md](MODULES.md) for their separate loading
contracts.

| Source | Role |
| --- | --- |
| `src/sgb/commands.asm`, `packet.asm` | BIOS commands and packet transport, shared with probes |
| `modules/sgb_boot.c` | Bootstrap, BIOS upload and rollback |
| `src/sgb/client.c`, `client.asm` | Startup dispatch, resident state and UI helpers |
| `src/sgb/display.asm` | Independently linked terminal renderer, STAT-safe LCD writes, mailbox, VBlank status and palettes |
| `src/sgb/protocol.asm` | Canonical protocol constants |
| `src/keyboard/driver_mouse.asm`, `src/editor/view.c` | Shared hit testing and editor/browser/menu mouse actions |

Render dispatch checks `SYS_INFO_SGBFS`; content/layout code remains shared. Row hashes
cover glyphs, attributes, font and selection. Dirty rows stream from
`tile_buffer`/`tile_attrs` to VRAM. Keyboard input enters the existing event queue; pad
state uses the shared DMG/CGB button handlers, including repeat and editor modifiers;
queue pressure defers publication rather than losing keys or reusing an unacknowledged
page. A runtime transport fault stops publication and preserves the GB document.
Automatic visual recovery after SNES takeover is unproven.

`GeometryGB` selects 18 rows, stride 40 and 160 px. `GeometryWide` uses stride 64 and
248 horizontal units: 28 rows at 256×224, 56 at 512×448. Fullscreen rows are staged from
PSRAM; per-row tables support 56 rows. Geometry changes require stopped rendering,
masked interrupts and rebuilt rows/layout. The normal OS and suspended-game menu
initialize GB geometry. Shared lexer/string buffers retain their addresses; wide modules
save/borrow the first 3072 bytes of WRAMX.

Menus store up to 19 fixed-stride lines in PSRAM sector `$3BA0`, staging one line
through `wide_scratch` and restoring the window mapping after access. Legacy module
title/status rows are translated to the active geometry; unused rows are cleared. Raw
tile graphics cannot be represented by v1 and show a GB-mode notice. Game launch first
returns to the BIOS through EXIT when supported.

The BIOS fallback uses `src/sgb/sgb.asm` for detection, palettes and the border from
`EDITOR.DAT`. Border upload saves `$8800–$9FFF` in PSRAM `$3C00–$3C0B`, masks interrupts
during transfer, and restores tiles/maps/registers before unmasking. `gbdk_DisplayOff`
waits for VBlank before disabling the LCD.

### SNES kernel

`snes/kernel.c` implements protocol validation and the display model using cc65's native
65816 8-bit accumulator/index ABI. `hardware.s` owns startup, ICD2 DMA, mailbox, pad
sampling and PPU writes; `raster.s` composes glyphs; `overlay.s` draws UI layers.
Code/fonts run in bank `$7F`; model state is in `$7E`. `cache.s` retains unselected rows
in `$7E:6000–9FFF` (slots 0–15) and `$7F:C000–FFFF` (slots 16–31). The linker caps model
storage below `$7E:6000` and the uploaded image below `$7F:C000`, reserving both cache
ranges. Stack, ICD2 buffers and snapshot storage remain outside these ranges. `fixed.s`
uses `$7E:DC00–DFFF` for 128 composed-tile keys and `$7E:E000–EFFF` for their 4bpp data
(5 KiB total), above the snapshot ending at `$D87F`.

`shared.s` is an experimental shared-map backend, built with `SGB_SHARED_RENDER=1`. The
standard 256×224 build keeps identity-mapped row uploads: the shared backend reduces DMA
but its code-row CPU cost is still higher. Do not enable it by default until code
redraw/scroll timing improves. `SGB_SHARED_RENDER=1 make assemble` packages the
experimental backend; omit the flag for the standard build.

In shared builds, completed tiles are published through a shared BG1 map. A 128-entry
WRAM lookup compares all 32 bitmap bytes; hash collisions only reduce reuse. Reference
counts pin every mapped tile. Released IDs can be reused only for new tiles committed
with their map during VBlank. Even 1,024 distinct mapped tiles fit, so code and
proportional/italic Markdown keep identical pixels. Blank paper shares a canonical tile,
and unchanged blank rows need no upload.

Shared metadata and fixed-font VRAM IDs occupy `$7E:A000–B67F`; the software stack
retains `$B680–BFFF`. Lookup bitmaps use `$7E:F000–FFFF`. Fixed code rows build map
references while composing each tile, using the already-validated character/style key.
Existing VRAM tiles skip raster copies, and only new glyph tiles are composed. Key
replacements and slot ownership invalidate old IDs. Direct code rows do not populate the
unselected raster cache; selection rebuilds one full raster when needed. Other rows
retain that cache. UI layers are unchanged.

Fixed-width styled rows with four-pixel cells compose directly into tile planes, reusing
tiles keyed by three neighboring character/style pairs. Three fragments are needed
because of the one-pixel text inset. Spaces share a blank key; complete keys are checked
after hashing. Normal/bold bitmaps must fit their cells (the build checks this).
`plain.s` packs ordinary text directly into planes 0/1 across all seven fonts, including
proportional widths and overlapping normal glyphs. Both direct compositors clear only
the 1 KiB tile buffer, leaving shade scratch untouched. Icons, right-aligned clocks and
unsupported text styles fall back before changing the output. Standard paths retain
unselected row rasters; shared code uses map references until selection needs a bitmap.

Capture drains up to four completed ICD2 buffers between bounded work slices. A separate
1920-byte snapshot protects validation from concurrent capture. The whole command stream
is validated before any model changes. Mailbox backpressure, sequence ordering and
duplicate suppression protect transactions.

BG1 uses a 32-row ring. Text/style changes rasterize and refresh its tile cache;
selection changes restore cached tiles and recolor their bitplanes. Cache slots follow
physical rows during scrolling; revealed rows and fixed bars invalidate the affected
slots. Scrolling waits for DMA and the smooth flag requests 2 px steps. Glyph overhangs
are ORed; selection uses pixel boundaries. BG3 draws bars, boxes, dialogs and OSK over a
high-priority BG2 paper mask. Closing a menu restores the underlying text without BG1
redraw. Uploads use VBlank. Shared graphics always get a fresh blank; map-only commits
may reuse the current blank after checking the latched scanline. OBJs draw the text
cursor and mouse pointer; input is described below. L+R+Select toggles capture/page
diagnostics.

| SNES VRAM byte range | Use |
| --- | --- |
| `$0000–$7FFF` | BG1 4bpp rows, or 1,024 shared tiles in experimental builds |
| `$8000–$BFFF` | BG3 2bpp UI tiles |
| `$C000–$C7FF` | OBJ tiles |
| `$C800–$C9FF` | BG2 clipped paper-mask tiles |
| `$E000` / `$E800` / `$F000` | BG1 / BG3 / BG2 maps |
| `$0000–$1FFF`, `$2000–$2FFF` | In map mode: the map's 256 tiles (4bpp) and BG1's 64x32 map, over the text rows' |
| `$0000–$5FFF`, `$6000–$7FFF` | 512x448 map mode: 383 tile pairs (pair 0 blank) and BG1's 64x64 map of pairs |

Palette roles are paper/highlight/dim/ink at 0–3, syntax accents at 4–7, and selected
variants at 8–15. Accent ink becomes normal ink when selected, matching the GBC style
rules. The GB owns OSK content, shift/symbol state and actions; SNES keyboard input
queues logical keys; gamepad state goes to the shared editor/menu input handlers.

## Wire protocol v1

Constants live in `src/sgb/protocol.asm`. `make sgb-protocol` generates the C, ca65 and
C++ headers; `make test-sgb-protocol` checks freshness, all language consumers, codecs
and malformed inputs. `scripts/sgb_protocol.py` is the strict reference codec. The Phase
0b benchmark uses a separate additive-checksum format; the BIOS mouse bridge is also
separate from this protocol.

### LCD map and page publication

The GB uses unsigned tile addressing (`LCDC=$91`), `BGP=$E4`, zero scroll, no
window/sprites, and a fixed 20-column map. No LCDC/STAT raster switching is needed.

| Rows | Tiles / VRAM | Meaning |
| --- | --- | --- |
| 0–5 | 0–119, `$8000–$877F` | Page A, 1920 bytes |
| 6–11 | 120–239, `$8780–$8EFF` | Page B, 1920 bytes |
| 12 | 240–255, `$8F00–$8FFF` | 16 status tiles; final tile stays zero |
| Row 12 columns 16–19, rows 13–17 | tile 255 | Blank |

All multibyte integers are little endian. A page is:

| Offset | Size | Meaning |
| --- | --- | --- |
| 0 | 1 | Global sequence, 1–255; 0 means unpublished/in progress |
| 1 | 2 | Command-stream byte length, 0–1915 |
| 3 | length | Complete TLV commands |
| 3 + length | 2 | CRC-16/CCITT-FALSE over sequence, length and commands |
| Remaining | — | Padding, ignored by the receiver |

CRC polynomial `$1021`, initial value `$FFFF`, no reflection and no final XOR; check
value for ASCII `123456789` is `$29B1`. Neither a command nor its RLE may cross a page
boundary. Empty pages are valid.

The writer owns a free page until publication: write sequence 0, then length, payload
and CRC, then commit the nonzero sequence **last**. It must not refill that page until
an `ACK(page, sequence)` arrives. The SNES captures completed ICD2 rows, rejects
invalid/torn pages, and retries on later LCD frames. Capture storage must not be
overwritten during validation: use a second capture image, or abandon an unfinished
validation when capture of that same page restarts.

Sequence numbers are global across A/B; they wrap 255 → 1, skipping 0. After HELLO/RESET
the first page is sequence 1. The SNES validates every command before applying any, then
applies only the next expected sequence. A later page waits unacknowledged for the
missing earlier page. A duplicate must never reapply commands such as SCROLL; its
previous acceptance can be acknowledged again. There are at most two unacknowledged
pages, so modular ordering is unambiguous: `(new-old) mod 255` in 1–127 means newer.

### Command framing

Each command is `[opcode:u8][payload_length:u16][payload]`. The IDs below follow the
`SGBFS_CMD_*` constants; unknown opcodes, invalid lengths/ranges and unknown flag bits
reject the **whole page**. No partial display changes or ACK occur. Version/profile
mismatch requires a new handshake, not guessing at a schema.

Rows are 0–27, fonts use the existing GB IDs 0–6, and strings are counted GB glyph bytes
(including UI glyphs), never NUL terminated or UTF-8. Counts are at most

64. Screen x is 0–255. Selection/cursor coordinates start at x=0; fonts 1–6
have a one-pixel glyph inset and occupy up to 248 px.

| Command | Payload |
| --- | --- |
| ROW | `row, font, flags, sel_start, sel_end, n, run_count`, then `chars[n]`, then `(count, attribute)[run_count]` |
| ROW_SAME | `destination_row, source_row` |
| SCROLL | signed 8-bit nonzero delta −27…27, `smooth` (0/1) |
| LAYOUT | `text_top, text_rows, bars, osk_rows` |
| CURSOR | `row, screen_x, look` (0 hidden, 1 normal, 2 white) |
| BOX | `screen_x:u8, width:u16, top_row:u8, rows:u8`; all zero closes the box |
| BOX_LINE | `relative_line, font, n, chars[n]` |
| BOX_HI | highlighted relative line; `$FF` means none |
| BAR | `which` (0 top / 1 bottom), `font, n, chars[n]` |
| OSK | `layer` (0–3, OR `$10` for terminal Tab/Up/Down actions), `key` (0–49 or `$FF` none) |
| PALETTE | `first, count`, then `BGR555:u16[count]`; indices 0–15, bit 15 clear |
| BUSY | 0/1: a module works (`module_busy` 1). The kernel keeps it but draws nothing: no busy indicator, as on the GB (266f1d7; its 4x4 mark went 2026-12-02) |
| PROGRESS | `loaded_KiB:u32, total_KiB:u32`, loaded ≤ total |
| LAUNCH | mode 1: `RESET_REQUIRED` (see launch policy) |
| HELLO / RESET | `version` (1), `profile` (0) |
| MAP | `mode`: 0 the text, 1 a module's map under the bars, 2 the map full screen; `\| $10` (`SGBFS_MAP_HIRES`) for 512x448 |
| MAP_TILES | `first, count` (1–64, `first + count <= 256`), then `count` GB 2bpp tiles of 16 bytes |
| MAP_COLORS | `first` palette, `count` (`first + count <= 8`), then `BGR555:u16[count * 4]`, bit 15 clear |
| MAP_CELLS | `x` (0–127), `y` (0–63), `vertical` (0/1), `n` (1–128), then `(tile, palette 0–7)[n]`, wrapping in the map (256x224 keeps `x & 63`, `y & 31`) |
| MAP_SCROLL | `x:u16` (0–1023), `y:u16` (0–511): the map's top left pixel (256x224 keeps `x & 511`, `y & 255`) |
| CODE | `last` (0/1), `offset:u16`, then 1–1024 bytes of the kernel extension (within `$2400`); ignored with a map open or in TEXT 1 |
| TEXT | `mode`: 0 the 256x224 raster text, 1 512x448 character tiles (needs the extension, no map open) |
| SCROLLBAR | `top, lines, thumb`: the view's scroll bar in 256x224 lines (either text mode), `lines` 0 for none, else `top + lines <= 224` and the thumb's 5 lines within the track; drawn at the right edge only while the kernel's mouse pointer shows (`snes/mouse.s`) |
| EXIT | no body, alone in its page, only if HELLO offered `SGBFS_FEATURE_BIOS` (8) and the extension is loaded: back to the BIOS (see "Returning to the BIOS: EXIT") |

ROW flag bit 0 means styled text; other bits are zero. An attribute contains width 1–15
in its low nibble and the existing `STYLE_*` 0–14 in its high nibble. RLE counts are
1–255 and must expand to exactly n attributes; zero runs, overrun/underrun and odd
encodings are invalid. Sum of widths must be ≤256 px: the text wraps at 248, a module's
rows may fill the width (HEXVIEW's 16 bytes, 64 columns of 4; since 2026-12-02).
Selection is in text-relative pixels: start 0–248, end start–248, or end `$FF` for the
right edge. Equal start/end means no selection. The reference encoder coalesces adjacent
identical attributes; equivalent noncanonical runs decode.

LAYOUT bars is bit 0 top / bit 1 bottom; OSK rows is 0 or 5. Text rows must be nonempty
and `top + text_rows + bottom_bar <= 28`. OSK rows describe its five key rows; its panel
overlays the bottom seven screen rows above the footer. BOX width is at least 8 px, its
right edge cannot exceed 256, and its rows must fit the screen. Stateful constraints
(BOX_LINE within the open box, SCROLL within the text ring, OSK layer contents) are
checked by the receiver model. ROW_SAME copies the model row, not a VRAM address.
BOX/BAR/OSK do not erase the underlying SNES text model.

### 512x448 character text (TEXT 1)

TEXT 1 switches the text to character tiles (`snes/char.s`, in the kernel extension):
mode 5 with interlace, 64 columns × 56 rows, each character an 8×8 hi-res cell from the
mono font. Nothing is drawn: a row is map entries. Mode 5 shows an entry's tiles N and
N+1 side by side, so BG1 holds the even columns and BG2 the odd ones (scrolled 8
pixels), each glyph tile followed by a blank one the other layer shows through. A glyph
tile has the glyph in plane 0 on paper in plane 1, so the entry's palette gives the cell
its paper and ink. There are 8 colour classes (text, dim, keyword, string, number,
label, selected, inverse): BG2's palette q is class q, and BG1 uses palettes 0 and 1 for
classes 0 and 4 (the same CGRAM words as BG2's palettes 0 and 4) and 2–7 for the rest,
so one tile set a layer does.

In TEXT 1:

- rows, ROW_SAME, LAYOUT, CURSOR and a box's rows go to 56, SCROLL to ±55; BOX_LINE
  stays under 28 lines;
- a row is a character a column, its widths ignored; ROW's selection is in columns
  (0–64, end `$FF` to the right edge); the 127 marker in an unstyled row puts the rest
  against column 63;
- the cursor's x and a box's x and width stay 256x224 pixels, 4 a column;
- the bars, a box and the OSK are composed into the same cells: bars and the selection
  in the selected class, a box and the OSK framed by box-drawing tiles (a frame line
  fills the spaces of the first and last lines) and PROGRESS the footer's first cells in
  the inverse class;
- the cursor is OBJ tile 1, 4 lines tall (8 hi-res lines).

VRAM: BG1's tiles at word `$0000`, BG2's at `$3000`, the two 32×64 maps at `$4400` and
`$4C00` (to byte `$A7FF`): the raster ring's and BG3's tiles in 256x224, which come back
when TEXT 0 draws every row again. WRAM: the 56 rows at `$7E:6000`, the maps as written
at `$8000` and `$9000` (the row cache's). Rows waiting are composed together and sent up
to 8 map rows a VBlank, each only while the VBlank lasts; a SCROLL moves the ring (64
rows) and sets the new vertical scroll after the last.

Each TEXT switch clears the rows (the GB sends them again), the box and the scroll. A
map opens only in TEXT 0: the map's overlay is 28 rows'. From a CODE to the TEXT or MAP
that uses it, raster text rows wait: drawing one would rebuild the 4 px cache over the
extension. The GB sends TEXT 1 when SETTINGS > RESOLUTION is 512x448, whatever the font
(at boot, or from those menus: `SGBCells`), with the extension just before it, and lays
its text out in 56 rows of 4-pixel columns (notes/SGB_HIRES_TEXT.md). A map drops it to
TEXT 0 and 28 rows while the map is open (`_SGBCellsMap` from `FsBackground`).
`tests/run_sgb_text_kernel.sh` replays pages made by `tests/sgb/text_replay.py` on the
real kernel in Mesen and checks each 512x448 picture against a reference drawn from the
same model, pixel for pixel, then TEXT 0 against the raster text before it.

### A module's map (MAPVIEW)

The MAP commands give BG1 to a module's background: `MAPVIEW.MOD` shows a Beisbol
`.gbmap` there. In map mode the kernel's extension (`snes/map.s`, see SGB.DAT container)
points BG1 at a 64x32 map at VRAM byte `$2000` (cleared on entry) with the 256 map tiles
at `$0000`: each GB 2bpp tile becomes 4bpp with plane 2 set, so its pixels are 4–7 and
never transparent, and GB palette `p` is CGRAM `p*16+4…7` (palette 0 lands on the syntax
accents, which the map view doesn't use; they come back when it ends). BG2/BG3 still
draw the bars, boxes and the OSK over it; mode 2 hides the bars. Text rows aren't drawn
meanwhile (the model keeps them); MAP 0 points BG1 back at `$E000`, restores its scroll,
marks every row dirty and the palette, so the text comes back whole. MAP_SCROLL sets a
target the scroll glides to, half the remaining way each SNES frame: a page's few pixels
of movement show smoothly, lagging under 12 pixels, inside the 3 rows the 32-row map
keeps past the 29 in view. A map's first MAP_SCROLL puts BG1 there at once (no glide);
the overlay sends one each time a map opens from the text, even unchanged (it otherwise
sends one only when it changes), since BG1 still has the text's scroll until then:
512x448's character text leaves it 256 lines down, which showed a module's map wrapped
(2026-12-02).

**512x448** (`SGBFS_MAP_HIRES`, MAPVIEW's Hi-res): BG mode 5 with interlace, a GB pixel
a hi-res one, 64x56 GB tiles on screen. Mode 5 draws a map entry's tiles N and N+1 side
by side, so each of BG1's 64x64 entries (VRAM word `$3000`) is a pair of GB cells, and
the GB's 128x64 cells map onto it by column pairs. The kernel keeps the GB's cells
(`$7F:C000`, the row cache's), its 256 2bpp tiles and a cache of pairs (`$7E:6000–9FFF`,
the row cache's too: leaving, the cache is emptied and every text row drawn again): a
pair is found by hashing its two cells (128 chains), counted by the entries using it,
and reused (the next one no entry uses) once none do; 383 fit (tiles 2–767), past that
an entry gets the blank pair 0. Its two cells may have different palettes: CGRAM
palettes 1–7 each hold three GB palettes (slots 1–3, colours 4–15), given out as pairs
need them (one no pair uses is emptied when none has room), and a pair's tiles take its
palette's slots in planes 2–3. Composed pairs (16) and entry writes (64) go out together
in a VBlank. HDMA (channels 6 and 7: BGMODE and TM) switches the rows with the bars, a
box or the OSK (`PresentOverlay` records them) to mode 1 with BG2/BG3 and no BG1, so the
text UI is drawn as always and the map is hidden across those rows. Horizontal scroll in
mode 5 counts 2 pixels, so the map moves 2 at a time sideways; vertical scroll is per
line of 448. Interlace flickers on 1-pixel horizontal lines (CRT; upscalers vary).
Untried on hardware; the first 5A22 revision can crash when general DMA (the ICD2
capture) meets HDMA.

On the GB the module never touches VRAM in fullscreen (it's the transport).
`ModBackground` jumps to the overlay's `FsBackground` (entry 9): modes 0–2 send MAP and
MAP_SCROLL (`| $10` 512x448; bits 6–7 of the mode are x's 256s, bit 5 y's) and flush; 4
starts a row or column of cells (33 or 29, the 256x224 view's; 65 or 57 at 512x448), 5
adds one, 6 sends the PSRAM window's 32 tiles, 7 the 8 palettes. Those are added to the
page, whole (flushed first if one can't fit), and go with the next mode 0–2 call, which
the module makes before anything else draws (`FsDraw` starts a page). A map's commands
can't wait for a full key queue, so `FsMapReady` empties it. Each pass of the view waits
for its page's ACK, so the view counts the frames it took (up to 16) and skips
`ModFrame`'s idle page while it moves. Tests: `tests/run_sgb_map.sh` (the frontend and
Gearboy's protocol model: every cell checked, at both sizes) and
`tests/run_sgb_map_kernel.sh` (its recorded pages on the real kernel in Mesen: the map
pixel for pixel at 256x224 and, sampled, at 512x448, the rows its menu turns to mode 1,
the text after it).

### Mailbox and input acknowledgement

SNES sets `$6003=$B1` (four players, GB running, normal clock) and publishes:

| ICD2 register | Byte |
| --- | --- |
| `$6004` | Event commit sequence, 1–127, bit 7 busy |
| `$6005` | Event type |
| `$6006` | Payload A |
| `$6007` | Payload B |

The writer first sets `sequence|$80`, writes bytes 1–3, then commits sequence with bit 7
clear. The GB reads byte 0 before and after all four bytes; accept only equal, nonzero,
nonbusy commits. Idle 0 is not an event. Sequence wraps 127 → 1. This is separate from
the 8-bit page sequence space.

| Event | A | B |
| --- | --- | --- |
| KEY | Existing GB ASCII/`KEY_*` code (nonzero) | Shift=1, Ctrl=2, Alt=4 |
| PAD (`$09`) | Held GB pad bits | Newly pressed bits (subset of A) |
| MOUSE_DOWN / MOUSE_DRAG / MOUSE_UP / MOUSE_MOVE | `(buttons << 6) \| screen_row` | Screen pixel x |
| HELLO | Protocol version | Color=1, mouse=2, pad 2=4, BIOS (EXIT)=8 |
| ACK | Page 0=A / 1=B | Applied page sequence, 1–255 |
| LAUNCH_READY | Mode 1 RESET_REQUIRED | 0 |
| DIAG_GOOD…DIAG_BIOS (`$20–$29`) | Low byte | High byte of counter/time |

Diagnostic IDs are GOOD, BAD, MISS, ROWS, DRAW, UI, PAGE, MAIL, FRAME, BIOS in order
(BIOS: the SGB BIOS ROM's header checksum, `$00:FFDE`; `scripts/sgb_log.py` names the
known ones). They are optional, queued behind input/control, and use the ordinary event
echo.

Mouse buttons are left=1/right=2 and represent the state **after** the event. DOWN/DRAG
require a held button; MOVE is hover with no buttons. UP may leave another button held.
Motion is needed for GB menu hover even though SNES draws the pointer itself. The row is
the screen's: 0–27, or 0–55 in TEXT 1 (y / 4); x is in 256x224 pixels in both.

The SNES holds an event until the GB echoes its sequence in a CRC-valid status record.
The GB processes a duplicate only once, but continues echoing its ACK. The kernel
republishes the unchanged held event once per observed SNES frame; losing a commit must
not strand later page ACKs behind it. Do not overwrite an unacknowledged mailbox even
for a page ACK. Queue up to 64 events; reserve three entries for two page ACKs and
launch completion. Coalesce motion within the same button state; preserve press/release
and key edges. Page ACK/control events have priority. On reset, discard the old event
queue, exchange HELLO, and restart event/page sequence spaces. Gamepad repeat uses the
shared GB input handlers; extra SNES button bindings and complete physical input
validation remain open.

### Status record

The GB VBlank handler writes this 16-byte record at `$8F00`; the remainder of the status
tiles stays zero, including blank tile 255. The SNES ignores a bad status CRC, retaining
its previous acknowledged event and state.

| Offset | Size | Meaning |
| --- | --- | --- |
| 0 | 1 | `$53` magic |
| 1 | 1 | Protocol version 1 |
| 2 | 2 | GB frame heartbeat (wraps at 65536) |
| 4 | 1 | Last consumed event sequence, 0 before the first event |
| 5 | 1 | Busy flag bit 0; other bits zero |
| 6 | 1 | Last committed page A sequence (0 if none) |
| 7 | 1 | Last committed page B sequence (0 if none) |
| 8 | 6 | Reserved zero |
| 14 | 2 | CRC over bytes 0–13 |

HELLO wait budget is 180 GB frames after JUMP, page ACK budget 120. Busy status suspends
ordinary inactivity checks while a build or filesystem operation runs. A timeout pauses
publication without resetting the GB or discarding the page or unsaved text. A matching
late ACK clears the timeout; other ACKs cannot release the pending page. This recovery
passes emulation; hardware confirmation is pending.

### Launch policy

FatPak returns through EXIT before launching a game, then uses the ordinary EverDrive
handoff. BIOS revisions without EXIT support require a reset. LAUNCH/LAUNCH_READY and
`RESET_REQUIRED` remain protocol definitions, but are not the normal launch path. The
complete hardware cycle remains unverified.

### Returning to the BIOS: EXIT (2026-11-20)

SETTINGS > RESOLUTION > 160x144 in fullscreen, and a game's launch from it, hand the
SNES back to the BIOS with the GB still running: its 160x144 picture, border, menu and
command loop as they were at JUMP. Only for a BIOS whose header checksum is known: SGB1
1.0 (`$BAD3`), 1.1 (`$BF92`), 1.2 (`$F632`) and SGB2 (`$7DD5`); on any other the kernel
doesn't offer it and 160x144 waits for the next boot, a game for a reset, as before.

The revisions share the return strategy. SGB1 1.0 needs NMI address `$00:B50D`; the
others use `$00:B50A`. EXIT returns through the common RTS at `$00:80B8`.
`tests/run_sgb_bios_return.sh` checks available BIOS dumps in Mesen, including CPU/PPU
state, restored memory, border pixels and the BIOS menu.

**At JUMP** (`snes/bios.s` BiosSave, first thing in Boot, on the BIOS's stack with its
registers pushed there): forced blank; the sound driver to the IPL ROM (`$00`, then
`$FE` on port 0 once it has seen a change: its `$FF`, SOU_TRN's, is the driver's own
loader, which returns to the driver); a 160-byte SPC700 transfer server through the IPL
at ARAM `$EE40`; then the snapshot into ARAM from `$4DB0`, over the driver's samples (at
JUMP ARAM is exactly the BIOS ROM's two upload streams). The snapshot, in groups of 3
bytes a port handshake (the server echoes before storing, so the SNES prepares the next
group meanwhile): VRAM `$0000–1FFF` (border tiles), `$7000–7FFF` (BG1 and border maps),
`$8000–9FFF` (sprites), `$C000–DFFF` (BG1, the menu's tiles), `$F800–FFFF` (the GB
screen's map), CGRAM, OAM, all DMA'd through `$7E:6000`; WRAM `$0000–00FF`,
`$1000–11FF`, `$1F00–1FFF`, `$5000–53FF`, `$C000–C0FF`, `$CB00–CCFF` (what the kernel
overwrites of the BIOS's measured live state, with margins; a link check keeps the
kernel's BSS below `$5400`). About 36 KB, 74 SNES frames (1.2 s); the server then waits,
the DSP muted. HELLO offers `SGBFS_FEATURE_BIOS`.

**EXIT** (alone in its page; the extension loaded, as the return code is the extension's
for want of image space): the kernel ACKs the page, waits for the echo, then the
extension's FarBiosReturn: VRAM cleared, the snapshot read back (DMA'd to the PPU, WRAM
in place), the samples rewritten from the BIOS ROM (`$06:A999` on), the server's area
through the IPL, the driver restarted at `$0400`, the BIOS's NMI pointer (`$00BB` =
`$00B50A`, 1.0's `$00B50D`) and registers (Mesen's values at JUMP: mode 1, BG and OBJ
bases, TM `$17`, CGWSEL `$02`, COLDATA, H/V IRQ at 64/223, FastROM, `$4200 = $31`),
`$6003 = $81` (one player), INIDISP last; then its registers pulled, I cleared (its JUMP
handler at `$C738` sets it just before jumping; the loop waits on IRQs), and RTS through
`$00:80B8`. 119 SNES frames (2 s). `tests/run_sgb_bios_return.sh` replays a 512x448
session and EXIT in Mesen on the real BIOS: VRAM, CGRAM, OAM, the saved WRAM, ARAM
(driver and samples) and the NMI pointer equal JUMP's, the border pixel for pixel, the
GB sees one player and unfreezes it, L+R opens the menu.

**The GB** (`src/sgb/client.c` SGBLeave): the overlay's FsExit (the extension, then EXIT
alone, its ACK); SGBBOOT.MOD's exit mode (`module_context` set): waits until the joypad
ID stops cycling players (the BIOS's one; up to 10 s), restores the GB renderer
(OverlayRestore), clears `SYS_INFO_SGBFS`, MASK_EN 0; then GeometryGB, the map rows and
ring reset, EditorSetup (the display as at boot), Layout, the keyboard driver again as
at boot (`SGBLeave(1)`: `KeyboardSetup`, the SGB's driver and its BIOS bridge for PS/2).
Choosing 256x224 or 512x448 then JUMPs again. LaunchGame leaves fullscreen this way
first (`SGBLeave(0)`: no driver load, as the launch would stop its bridge at once) and
launches as from 160x144 (the setting stays, so FatPak comes back to fullscreen after
the game). The bridge is only stopped where it runs (`SYS_INFO_BRIDGE`, sys_info bit 3,
set once keydriver.c's upload is in, cleared by its stop in `KBDriverStop` and SGBBOOT):
its stop jumps into the bridge's code at `$1803`, which after EXIT is the kernel's
leftovers (2026-11-26: a build's RUN from fullscreen froze the picture on hardware while
loading, the SNES crashed by that jump). `tests/run_sgb_text.sh` covers EXIT, fullscreen
again from the BIOS and a game's launch from fullscreen (Gearboy's host offers EXIT and
drops to its own SGB).

Remaining hardware checks include IPL handshakes and VRAM reads by DMA. The snapshot
covers the BIOS's measured live state, not arbitrary state a game might have installed
with PAL_TRN/ATTR_TRN or a custom border.

Probes behind it: `tests/sgb/biosram.lua` (on the handoff probe:
`SGB_TEST_SCRIPT=$PWD/tests/sgb/biosram.lua bash tests/sgb/run.sh handoff`) measures the
BIOS's live WRAM after a return and checks it resumes with the kernel's footprint
overwritten (`BIOSRAM_CLOBBER=1`; `BIOSRAM_VIDEO=0` shows it never rebuilds its video;
`BIOSRAM_MENU=1` opens its menu). A soft reset (`tests/sgb/reset.s`, `python3
tests/sgb/build.py reset`, `bash tests/sgb/run.sh reset`; still failing) gets the driver
to the IPL but the BIOS never releases the GB from reset: with WRAM untouched it takes
its warm path (`$81FE`'s signatures at `$7E:1700`, `$66FC`, `$7EFC`), zeroed its cold
one but the ICD2 row (`$6000`, read at `$B9BE`) keeps the GB's last line, so the intro
step that releases it (`$B88F`) never runs.

### Colours at 160x144 (2026-11-26)

In the BIOS's 160x144 the SGB colours the GB's 4 shades with 4 palettes, colour 0
shared, and a palette per 8x8 screen cell (20x18). `SGBThemePalettes`
(`src/ui/theme.asm`, ThemeApply) sends PAL01 and PAL23: palette 0 the text's, 1-3 the
theme's palettes the most looks use among those with its paper; the others draw in
palette 0, their accent ink as ink (`sgb_pal_map`). The GB renderer records each block's
tiles' palettes as GBC's map attributes have them (`SGBRecordRow`, `src/ui/render.asm`;
accents get colour 1 as on GBC), 2 bits a tile in `sgb_attr_rows` (WRAMX, in the
editor's buffers). `SGBAttrFlush` (`src/sgb/attributes.asm`, each WaitFrame) lays them
out as the screen shows them (`_render_row_blocks`), hashes each pair of rows and sends
one pair that changed since it was sent: a single-packet ATTR_CHR, at most every 2
frames, so a scroll's colours settle within 18 frames. While a module has the BG map,
`sgb_attr_rows` are the screen's rows and the module's: MAPVIEW.MOD sends its map's
palettes 0-3 (`ModBackground` mode 8: PAL01 and PAL23) and each cell's palette as the
view crosses a tile (mode 9), at most every 4 frames while it moves; `BackgroundText`
applies the theme again.

The BIOS's pace (`tests/run_sgb_attr.sh`, Mesen on SGB1 1.0, 1.1, 1.2 and SGB2): it
takes a packet a SNES frame, and the SGB's GB frame is 2.4% shorter, so packets back to
back are lost (the 6 of one ATTR_CHR), a GB frame apart within a command arrive, and two
commands a GB frame apart sometimes don't (both in one SNES frame); 9 single-packet
commands 2 frames apart always do. A packet in the same SNES frame as another replaces
it, and the SNES mouse driver's ACK (DATA_SND at 160x144) must never be the one lost
(the bridge would wait for it for good): the ACK goes through `SGBPacketAck`, which
waits until 2 frames after the last attribute packet, and attribute packets wait 2
frames after an ACK (`sgb_packet_frame`, HRAM).

`sgb_SetPal` used to write its packet's last 0 through the source palette's pointer:
every SGB ThemeApply zeroed the low byte of the next theme palette's paper (palette
1's), which the swap file kept.

### SGB.DAT container

The reference codec packs/validates this format. The normal build now emits
`bin/SGB.DAT` containing the production SNES kernel/fonts and the host-bound GB renderer
overlay (Phases 4–8).

| Offset | Size | Meaning |
| --- | --- | --- |
| 0 | 4 | ASCII `SGB1` |
| 4 | 1 | Protocol version 1 |
| 5 | 1 | Header size 32 |
| 6 | 2 | Kernel extension length, 0–`$2400` (only with an overlay) |
| 8 | 3 | SNES load address, 4 KiB aligned in bank `$7F` |
| 11 | 3 | Entry within the program bytes |
| 14 | 4 | Program byte length (nonzero) |
| 18 | 4 | Font byte length |
| 22 | 4 | Overlay length, 0 or one `$1D00`-byte container page |
| 26 | 2 | CRC of entire header+body, treating these two bytes as zero |
| 28 | 2 | Host OS header checksum bytes (`GBCOS.BIN[$14E:$150]`) |
| 30 | 1 | Overlay ABI 1 |
| 31 | 1 | Overlay kind 1: fixed renderer replacement |

Body = program, fonts, overlay, extension. Program+fonts must fit bank `$7F`; exact
length must match the header. With no overlay, bytes 28–31 must all be zero. With an
overlay, the decoder requires the expected OS checksum and matching ABI/kind. Binding
metadata is covered by CRC too. The overlay container reserves one page; the resident
replacement must fit the audited renderer interval, not all `$1D00` bytes. Validate the
entire file before overwriting host code or launching the SNES program.

**The kernel extension** is code linked with the kernel (`snes/kernel.cfg`'s `EXT` area,
its own file `build/sgb/ext.bin`) that runs at `$7E:DC00–FFFF` (`$EFFF` in shared-render
builds): the 4 px fixed cache's WRAM, which only text rows use. It isn't uploaded at
boot; the GB overlay sends it in CODE commands (offset, up to 1 KiB each, the last
flagged) whenever a map starts from the text (`FsSendExt`). It reads it from SGB.DAT's
PSRAM copy, past the overlay page that `overlay_request` still points into, because the
SGB log reuses the file's first blocks and its header. The extension's first word is its
own length for the same reason. The kernel (`snes/ext.s`) calls it through stubs (`jsl
$7E:…`, the extension's `Far*` entries `jsr` then `rtl`) and it calls back through
`Far*` trampolines in bank `$7F`; its BSS stays in the kernel's. A CODE command clears
`fixed_ready`, and the last one sets `ext_ready`. The fixed cache's rebuild clears
`ext_ready`, and MAP stays on the text without it. It holds the map engine
(`snes/map.s`, 2 KiB) and 512×448 character text (`snes/char.s`, 2.2 KiB): 4,277 bytes.

## Memory budget

`make sgb-budget` reads the table below, checks it against `build/main.map`, and writes
`build/sgb/budget.json`. Build the OS first if the map is absent. The WRAM0 render-union
entries are feasibility caps; the shared `Render Vars` section actually occupies 241
bytes, with 14-byte `Geometry Vars` separate. Fullscreen transport uses HRAM rather than
allocating that provisional union.

<!-- sgb-budget:start -->
| Region | Item | Bytes | Basis |
| --- | --- | ---: | --- |
| WRAMX | characters | 1792 | 28 rows * 64 bytes |
| WRAMX | attributes | 1792 | 28 rows * 64 bytes |
| WRAMX | lexer row states | 58 | 29 boundaries * 2 bytes |
| WRAMX | row offsets | 64 | 32 * 2 including range sentinels; both bases use these |
| WRAMX | row hashes | 56 | 28 * 2 |
| WRAMX | PSRAM staging | 32 | wide_scratch; runtime copy chunk limit |
| WRAMX | union padding | 8 | common row states begin at DEA0 in either layout |
| WRAMX | lexer scratch | 100 | tb_state through tb_check_state inclusive |
| WRAMX | string buffer | 64 | preserved |
| WRAMX | name buffer | 16 | preserved |
| WRAMX | localized string slots | 48 | preserved |
| WRAMX | mouse state | 18 | preserved budget; fullscreen replacement must fit |
| WRAMX | palette scratch | 8 | preserved |
| WRAMX | module state | 5 | preserved |
| WRAMX | overlay loader state | 21 | request, saved interval/CRC, entry, live flag |
| WRAM0_RENDER_UNION | fullscreen render state | 160 | budget cap including 28-row metadata and selection; Geometry Vars stays separate |
| WRAM0_RENDER_UNION | control queue | 64 | protocol constant |
| WRAM0_RENDER_UNION | transport state | 16 | provisional feasibility cap; actual transport uses HRAM |
| HRAM | fullscreen transport | 67 | Phase 8 actual allocation; includes UI caches and progress state |
<!-- sgb-budget:end -->

The persistent renderer must stay outside page 13, which modules borrow. PSRAM
`$3B00–$3B8F` stages `SGB.DAT`, `$3B90–$3B9F` backs up the renderer, `$3BA0` holds menu
lines, `$3BB0–$3BBD` holds rows and `$3BBE` holds row hashes. The added-text cap is
`$6E0000`, below these allocations. Exact code and RAM headroom comes from the current
linker map.

## Controls

Gamepad in port 1, mouse in port 2. PAD events report held/pressed GB button bits,
including short presses latched while drawing. The GB uses the same `PadKey`/`MenuKey`
handlers as DMG/CGB, so context, repeat and modifiers agree.

| Button | Editor, keyboard hidden | Keyboard open |
| --- | --- | --- |
| D-pad | Move cursor | Move key highlight |
| B + D-pad | Page up/down, line start/end | Move key highlight |
| A + D-pad | Select text | Move key highlight |
| A | No text insertion | Press highlighted key |
| B | Navigation modifier; never delete | Backspace |
| Select | Open keyboard | Close keyboard |
| Start | Open menu | Open menu |

Menus/browser retain their shared A=accept, B=back, Start=menu/close and Select=terminal
behavior. L/R/X/Y bindings are deferred. L+R+Select still toggles diagnostics. The
centered keyboard uses BG3 over the BG2 paper mask; BG1 keeps the full document. Its
bounds are x=44–211, first key x=52; dialogs retain the GB renderer's four-pixel text
inset inside their border.

### Resolution

SETTINGS > RESOLUTION selects 160×144, 256×224 or 512×448. Header/footer visibility is a
separate FULL SCREEN setting. TEXT 0 renders 256×224 raster text; TEXT 1 uses a 64×56
character grid with 62 usable columns. Maps temporarily use TEXT 0's frontend geometry,
even when the map itself is 512×448.

512×224 text and a wider proportional-text mode are not implemented. The experimental
shared-map raster backend still needs performance work before it can replace the
standard backend.

**Mouse:** left click places the cursor, chooses menu items/browser rows and presses OSK
keys; double-click opens a browser entry. Drag selects text and can auto-scroll at the
view edges. Right click opens the menu. The SCROLLBAR command carries the view's
scrollbar state; see [KEYBOARD.md](KEYBOARD.md). Mouse sensitivity controls are not
implemented.

PS/2 requires the SGB2 link port.

### SNES mouse in fullscreen

Every SGB driver choice enables the port-2 mouse. SGBMOUSE.DRV combines it with PS/2 or
no keyboard; the iGKB variants combine it with their USB driver. The kernel reads it
(`snes/mouse.s`, the resident part): `Capture` samples the pads (not before line 229: at
VBlank's very start automatic reading may not have begun, its busy bit still clear) and
calls MouseRead, which reads once per NMI frame (Capture's pad sample can come twice a
frame, and a second clocking of `$4017` gives all 1s), checks the signature in JOY2,
clocks the 16 motion bits, moves a 256x224 pointer and appends DOWN/UP on button changes
and DRAG/MOVE on motion (merged into a tail event of the same kind and buttons) to the
input queue. PresentCursor draws the arrow as OAM entry 1 (OBJ tile 2 at VRAM word
`$6020`, OBJ palette 2: black outline, white; rewritten each time, as modes rewrite
VRAM). On the GB the overlay turns each mouse event into a report shaped like the BIOS
bridge's (`fs_mouse`: commit with buttons and an activity count, x, row × 8 or × 4 in
TEXT 1), which the SNES mouse driver reads in fullscreen instead of P1 (no bridge ACK,
no GB pointer sprite: VRAM is the transport's); `MouseRow` gives the shared mouse code
its rows in both geometries. SGBBOOT stops only the BIOS bridge at JUMP (its stop
packets, if `SYS_INFO_BRIDGE` says it runs), so the driver stays; EXIT's KeyboardSetup
uploads the bridge again (about 9 s in Gearboy, the picture frozen meanwhile), a game's
launch doesn't. `tests/run_sgb_mouse.sh` (Mesen, the real BIOS and kernel, Mesen's mouse
in port 2) checks the events and the pointer; `tests/run_sgb_text.sh` (Gearboy) installs
the driver in fullscreen and clicks a browser row.

**Resident part** (`snes/mouse.s`, segment RES): uploaded after the image at `$7F:C000`,
then copied by Boot to `$7E:A000` after BiosSave. It is assembly called through JSL/RTL
and has a 4 KiB limit. Its address conflicts with the experimental shared backend; that
combination fails to assemble.

## Build and tests

```sh
make assemble SD_MOUNT=/tmp/fatpak-no-sd  # Build without copying to the card
make test-sgb-protocol
make sgb-budget
make test-geometry
make test-overlays
make test-sgb-client  # Optional Gearboy host branch
make test-sgb-kernel  # Real SNES text kernel in Mesen
make test-sgb-ui      # Real SNES kernel + UI replay
```

The OS needs EverDrive/SD emulation in the Gearboy fork; the SNES kernel needs Mesen's
real BIOS/ICD2. Tests meet at recorded LCD streams and reference images:

1. Python checks protocol, RLE, CRC, containers and generated-header freshness.
2. Gearboy runs the real GB OS against an optional protocol test double, recording
   bootstrap packets, LCD frames and reference pixels in `build/sgb/client.fph`.
3. A plain MBC5 harness uploads the real kernel and replays those transactions through
   ICD2 in Mesen. Committed fixtures in `tests/sgb/fixtures/` make kernel tests
   independent of the optional Gearboy host.
4. Hardware covers the complete OS/cart/SGB stack, input timing and launch/reset. A
   bsnes/ares timing cross-check is useful but has not replaced these checks.

The committed `tests/sgb/fixtures/client.pages.gz` contains 102 accepted transactions
from the real-OS client test: bootstrap, browser, C editing/saving, a 30-key scrolling
burst and selection. Gzip uses a zero timestamp; `client.png` is that run's final
reference raster. `tests/sgb/kernel_build.py:recording()` can extract the original
`client.fph`. These compact fixtures replace the 117 MB recording for standalone kernel
tests. The Mesen runner uploads through the BIOS and replays through LCD capture; Lua
never injects SNES code, registers, protocol replies or pixels.

Geometry checks cover row addresses/sentinels, wrapping, layout, cursor, scrolling,
clipboard/undo staging and GB-mode return. Client checks cover actual menu text,
hover/highlight/close, help/module return, OSK typing, numeric progress and exact
startup rollback. Overlay checks cover interval bounds, host/CRC mismatch,
interrupt/nesting refusal, backup corruption and exact restoration. Existing DMG/CGB
browser/editor, module, build, input, session and return tests remain the compatibility
gate.

| Tool | Setup |
| --- | --- |
| cc65 | `ca65`/`ld65` plus `cc65` for native SNES code |
| RGBDS, SDCC | Existing GB build toolchain |
| MesenCE | Default `dotnet ../MesenCE/bin/linux-x64/Release/Mesen.dll`; override `MESEN_DLL` |
| SGB BIOS | `~/Desktop/sgb/` (`SGB_DUMPS`): `sgb1v0.sfc`, `sgb1v1.sfc`, `sgb1v2.sfc` (the default, override `SGB_BIOS`), `sgb2.sfc`, named as ISSOtm's SGB disassembly expects |
| GB-side SGB boot ROM | Default `~/Downloads/sgb_boot.bin`; override `SGB_BOOT` |
| Gearboy fork | GB/EverDrive tests; optional host on its separate `fatpak` branch |

Mesen runners use temporary firmware/settings directories. SameBoy's high-level SGB
emulation cannot execute this SNES kernel. No production emulator feature is required by
fullscreen mode. The standalone probe runner configures SGB1 with a gamepad in port 1
and mouse in port 2, matching the reported hardware setup.

## Optional Gearboy host

This software-specific test double is kept on Gearboy's `fatpak` branch. It is optional
validation infrastructure, not an SGB hardware implementation or a production
dependency. The real SNES program is tested separately in Mesen.

Build the sibling Gearboy fork with `make -C ../Gearboy/platforms/linux all`. Run the
protocol/model, font-image and real GB bench checks with:

```sh
make test-sgb-host
# Optional override for a separate Gearboy checkout:
GEARBOY_ROOT=/path/to/Gearboy make test-sgb-host
# After a desktop build, also exercise the public MCP interface:
python3 tests/sgb/host_mcp.py ../Gearboy/platforms/linux/gearboy
```

The MCP check uses the bench capture generated by the first command and the v1 capture
generated by Gearboy's standalone unit suite. Unit outputs use `/tmp`; run both commands
in the same environment. Tests use isolated `Gearboy/tests/.objects` core objects so
test feature flags do not replace the desktop emulator's objects.

Protocol/constants and fonts come from FatPak. Regenerate after changing them:

```sh
python3 scripts/sgb_protocol.py
python3 tests/sgb/host_assets.py --gearboy ../Gearboy
# Check without modifying Gearboy:
python3 tests/sgb/host_assets.py --check --gearboy ../Gearboy
```

### MCP

Use `fatpak_sgb_host` in the `hardware_sgb` tool category. Its default action is
`inspect`; it returns the terminal rows/styles, layout, palette, overlay state, mailbox,
upload/decoder counters and last diagnostic. Examples of tool arguments:

```json
{"action":"configure","profile":"bench"}
{"action":"record","path":"/absolute/path/bench.fph"}
{"action":"replay","path":"/absolute/path/bench.fph"}
{"action":"verify_upload","path":"/absolute/path/SGB.DAT"}
{"action":"configure","profile":"v1"}
{"action":"key","key":65,"modifiers":1}
{"action":"snes_press","button":"down"}
{"action":"mouse_click","row":4,"x":120,"buttons":1}
{"action":"mouse_move","row":5,"x":100,"buttons":0}
{"action":"image","path":"/absolute/path/reference.ppm"}
{"action":"configure","profile":"disabled"}
```

Configure before reset/upload. Recording starts before the first captured frame; an
empty recording path stops it. A normal ROM load/reset keeps the configured profile and
clears the host's emulated state. In v1, injection only succeeds after upload/JUMP
activates the host. `snes_press` emits a single logical key event: d-pad arrows,
A/Start=Enter, B=Escape, X=Menu, Y=Backspace, Select=Terminal, L/R=Page Up/Down. Mouse
buttons use left=1/right=2; up/move default to no held buttons. A click reserves room
for both down/up edges.

`verify_upload` validates the container and compares uploaded SNES program/fonts; GB
overlay binding is checked by the OS overlay loader. The reference image uses palette
roles paper/highlight/dim/ink at indices 0–3, then blue/red/purple/orange syntax inks at
4–7. Remaining palette entries are available to later UI work. PPM files can be opened
by Pillow or converted to PNG.

### Capture format (FPH1)

All lengths are little endian. The header is `FPH1` followed by one profile byte (1=v1,
2=bench). Each record is `[type:u8][length:u32][payload]`:

| Type | Payload |
| --- | --- |
| 1 | One 16-byte DATA_SND, DATA_TRN or JUMP packet |
| 2 | 160×144 LCD shade bytes (0–3), before SGB masking/border |
| 3 | Three bytes: injected event, payload A, payload B |
| 4 | Empty payload: host reset; profile is retained |

The stream includes frames before JUMP, upload frames, duplicates, invalid pages and
status echoes. Replay reuses the actual upload/page/status/input paths. It rejects
unknown record types, invalid lengths and truncated records. Changing profile stops
recording; replay stops any current recorder. The Mesen harness reconstructs LCD
tiles/pages while preserving publication order and status echoes.

### Limits

This host executes no SNES code and captures complete GB frames rather than ICD2 rows.
It supplies deterministic protocol/model/raster evidence, not SNES timing or hardware
ACK evidence. Bench and v1 use separate wire formats and mailboxes. The v1 raster is a
reference for kernel comparisons; physical controls and pointer timing require separate
real-kernel and hardware checks. Loading a Gearboy save state clears the optional host;
resume fullscreen tests from a new upload/JUMP.

## Hardware status and diagnostics

The SGB1 hello probe and channel bench passed. Fullscreen hardware reports progressed
from startup stalls to a working browser/editor with severe latency (5–10 seconds for
input, roughly a second per row). Editing and saving were not confirmed in that run.
Later compositor, scrolling and startup optimizations passed emulator checks; their
hardware effect remains unmeasured. SGB2 needs the same end-to-end checks.

Known fixes covered by regressions:

- Publish ICD2 slot 1 correctly and settle P1 reads before sampling nibbles.
- Retransmit unacknowledged mailbox events. A matching late ACK clears a page timeout
  and resumes publication; an unrelated ACK cannot release it.
- Publish status when an interrupt-masked frame wait cannot advance its counter.
- Skip unchanged ROW commands, reuse composed glyph tiles, and rotate row hashes on
  scroll so only exposed rows are sent.
- Keep diagnostics manual (L+R+Select); a watchdog must not reopen them.

Replay tests check pixels, menu restoration and dropped/late ACK recovery. Recovered
overwritten captures are expected in these tests; passing a replay is not proof of
zero-loss transport or acceptable hardware latency.

### Flight recorder

Fullscreen records a bounded binary trace in `/GBCSYS/SGB.LOG`. Decode it with:

```sh
python3 scripts/sgb_log.py /path/to/GBCSYS/SGB.LOG
```

The header identifies the OS checksum and SGB.DAT CRC. Twelve-byte records cover GB
frame times, page publication/ACK/timeout, keys, pad transitions, SD write cost/errors
and sampled SNES timing counters. Pre-wait records include LCDC, LY, IE and IF. Control
replies take priority over telemetry.

The recorder reuses upload staging after bootstrap, bounded before the overlay and
extension. It flushes about every four GB seconds outside active module work and
pending-page waits; startup timeouts can flush before the first input callback. SD
errors are retried. At capacity it keeps the beginning of the session; partial final
records are ignored. The last interval may be absent. GB timestamps exclude frames lost
during interrupt-masked writes.

To isolate logging, build SGB.DAT with `scripts/sgb_data.py --no-log` and its usual
SNES/font arguments. Check with `SGB_CLIENT_NO_LOG=1 SGB_CLIENT_DATA=bin/SGB.DAT make
test-sgb-client`. This intentionally leaves the previous log unchanged. A
logging-disabled hardware build also stalled, so SD logging alone does not explain the
failures.

### Remaining hardware checks

Record console/SGB revision, cart and OS build, controller/keyboard setup and last
action with each result. Use gamepad port 1 and mouse port 2.

- Cold boot on SGB1 and SGB2: readable bars, browser list and responsive input.
- Open C and Markdown files, scroll, select, type with pad/OSK, save and reopen.
- Open/close menus, help, dialogs and OSK; underlying text must return intact.
- Check mouse clicks, dragging, scrollbar and repeated input during file work.
- Check missing/corrupt/mismatched SGB.DAT fallback using disposable copies.
- Exercise transport timeouts and matching late ACK recovery without losing edits.
- Return to 160×144, re-enter fullscreen, launch DMG/SGB/CGB-dual games, use the cart
  menu and return to FatPak. Emulator BIOS-return probes do not prove this full
  EverDrive cycle.

Measure first usable screen and key-to-display latency separately from ACK latency. Save
before stress tests and retain the decoded log when a check fails.
