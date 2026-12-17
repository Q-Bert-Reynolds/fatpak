# Rendering

- SGB resolutions: 512×224, and shared tiles in the 256×224 renderer ([roadmap](notes/SGB.md#resolution-roadmap)).
- 8X8 TILES font: tile-mapped drawing (GB: font tiles in VRAM; SNES 256×224: map entries, not rasters). More fonts (Tiny5 Mono in `img/fonts/tiny5mono_font.png`), separately for text and code.
- 512×448 text: the screen is blank after a map closes until the app redraws; Gearboy's half-size render skips the OSK; check legibility on hardware ([SGB_HIRES_TEXT.md](notes/SGB_HIRES_TEXT.md)).
- Redraw the accented/UI glyphs in `vwf_font.png` and touch up the derived styled fonts.
- DMG row draw waits ~18K cycles on 40 HBlanks: interleave glyph drawing with the waits.
- Page up/down redraws every row (~0.9M cycles); page up also rescans 17 rows from PSRAM.
- Draw tabs as tabs, not one space.
- Encodings: UTF-8 in large documents, CP437/CP1252, and a way to see or change a file's encoding.
- `tb_Load` scans up to 64 KB at boot (~0.9 s on DMG): tighten the loop; profile large gap moves.

# Find / Replace
- B should close the find menu when there's no text
- Start should submit text 
- Selecting the search type shouldn't immediately trigger the search
- wildcards: `*` and `?` in a name (`*.gb`), matched whole rather than as a part of the name; no wildcard keeps "name contains".
- paths and `**`: `beisbolgb/**/*.asm` walks the folders under the one it names; results are listed with their paths relative to where the search started, and opening one opens it there.
- exclusions: patterns to leave out (`!*.o`, `!build/**`), typed after the pattern, and maybe a saved default list (hidden files and `.git` out unless HIDDEN FILES shows them).
- test Find and replace, Ctrl+D on hardware (Ctrl+D loads FIND.MOD each press: check it feels quick enough). Search a large document beyond its loaded window; whole-word and match-case options; REPLACE ALL as one undo step; a pad has to open the on-screen keyboard (Select) to type and confirm the text.

# Window Layer

- Test the iGKB's Menu key (HID Application, mapped but untested); it can't send Super.
- Status bar messages too wide beside the clock are only cut at build time (`strings.py`'s `fit`): a message's numbers can still run under the clock. Cut them at runtime.
- `img/ui_font.png`: ⌫ (8) and ⌦ (127) have light grey pixels the 1 bpp fonts don't draw.

# Text Editor

- test Multiple selections on hardware (Alt+click, Alt+drag with a real Alt and mouse); SGB fullscreen draws only 2 extra selections a row (also test it on hardware); check NAME.MOD's load for SAVE AS and RENAME isn't slow.
- Column selection: test on hardware with a real Alt+Shift and the mouse; a block of no width shows only the cursor's caret; make Enter work in it.
- Save As into another folder.
- Closing a document briefly shows its rows unstyled.
- A shared JSON reader/writer for modules (THEME.MOD has its own).
- `ScrollX` ignores bold widths.
- Fixed-width code: bold keywords widen cells (needs a 4 px bold font); registers share keyword blue; the preprocessor colours only the directive; lex RGBDS string interpolation.
- Syntax definitions: read the text form on the device; markers over 2 chars (Lua's `--[[`), nested comments, HTML/YAML rules; one file per extension.
- First scan after an edit near the top of a big C file is slow (~0.5 frame/KB on GBC).
- Test code highlighting on DMG and italics on screen.
- SGB colours at 160x144: test on hardware; the bars' own palette; a map's palettes 4-7 and colour 0; the tile viewer's rows; theme the in-game menu; themes beyond colours in fullscreen (needs kernel space).
- Rebalance PSRAM between the clipboard, undo log and piece table.
- Ctrl+End restarts its line count from the file start.
- Keep unsaved edits across a reset (persist the piece table and add buffer).
- Large-file window: keep undo when it moves; let selection and Ctrl+A cross its edge; see comments/fences opened before it; lines over 8 KB with wrap off.
- 96 pieces max ("TOO MANY EDITS"): merge adjacent add-buffer pieces.
- Save is slow (~9 s for 320 KB) with no progress: no busy polling, CMD25, no partial-sector copies.
- Window load via `tb_Append` (0.37 s): drop CRs in the SD loop and write the buffer directly.

# Game Launcher

- SD ERROR on SGB after loading finishes (DMG/GBC fine; worked 2026-11-24). Check whether it's now ERROR 2 (copy doesn't match the file) or still 1 (read or save/registry failure).
- Loading bar in the launch box.
- Cheat editing/toggles in the game UI.
- 8 MiB ROMs: snapshot staging at `$3c00` caps ROMs at 7.5 MiB.
- In-game tools: memory dump, VRAM viewer, BMP/PNG export, screenshots from the snapshot.

# File Browser

- Keep the last searches (FIND_BLOCK-style history) and the filter between browser sessions.
- File > Create > folder, text, tileset, map.
- Move FatFs helpers out of ROM0.
- Delete to trash (unless deleting from trash).

# Spreadsheet

- edit a long UTF-8 field row with the OSK, Apply/Cancel, undo, edits in PSRAM, a host save through a temporary file (byte-identical when unchanged); an empty `.csv` opens here (it opens as text now); probably a wide module.
- clipboard ranges, fill/clear, insert/delete rows and columns, Go To, Find, column width, header source (record 4 for `learned_moves.csv`).
- temporary sort/filter, selection sums, Beisbol profiles (team groups).

# Map Editor

Status in [MAP_EDITOR.md](notes/MAP_EDITOR.md): v2 format, Unity both ways, model, save, editor shell and first edits done; milestone 7 has collision, chunks, new maps and doors.

- Milestone 6's end check: a map edited with the joypad on hardware, imported into Unity, exported unchanged, and built into Beisbol.
- Milestone 7: text records chosen by name; the end check (a new connected room made on the device and walked into in Beisbol).
- Chunk box: rename a chunk, its area, its comment. Chunk and door edits aren't undone.
- File names with spaces (`New Room.gbmap`) give a MAP_BEGIN that maps.py won't match: refuse or warn.
- Milestone 8, sprites: draw placed avatars and metasprites, place them, edit their fields, open a clip in `ANIM.MOD` and come back.
- Milestone 9: visible text as stamps (the game's charmap), palette/area/tile-animation editors, multi-chunk selection, splitting fills, stamp library editing, zoom (1/4, 1/16, 1/64).
- Space: MAPTOOL.MOD 127 bytes free, MAPLOAD.MOD 158, MAPEDIT.MOD 199.
- Viewer: SGB fullscreen on hardware (flicker, the HDMA switch), a SNES-side loader, an assembler log while a map builds; 512x448: over 383 tile pairs, horizontal scroll moves 2 px, HDMA plus ICD2 DMA can crash the first 5A22 revision; GBC bars use the map's palette 0, not the theme's; the menu after Start reruns the viewer (DMG redraws the map).
- Share the loader with Beisbol's SNES version.

# PNG Editor

Built and PC-tested ([IMAGE_VIEWER.md](notes/IMAGE_VIEWER.md)); PNGVIEW/PNGEDIT/PNGTOOL/PNGLOAD/PNGSAVE/PNGEXP/PNGDO/PNGSGB run through the map editor's chain.

- Gearboy and device tests of the cell view, pixel view, panel, save and REBUILD (PNGLOAD is wide: check its load time).
- SGB fullscreen editing (PNGSGB is view only).
- REBUILD for folder sets and `sgb_border` (a box says to rebuild on a PC).
- RGB/RGBA PNGs (51 in Beisbol), quantised to the nearest shade; GIF.
- An asm inflater if loading is slow.

# Animation Editor

- `.gbms` v2 (in `beisbolgb`): `metasprite_format.inc` with full poses per frame, `FRAME_END` emitting the deltas; a v1 to v2 converter; both libraries assemble to the same bytes, checked by a PC decoder against `CopyMetaSpriteToOAMBuffer`.
- Unity: v2 exporter and importer, import then export byte-identical.
- Shared metasprite decoder in `modules/lib`, used by `ANIM.MOD` and the map editor.
- Viewer (`ANIMVIEW.MOD`): SGB fullscreen (the SNES map, so the module goes wide); playback skips poses on DMG (~3 frames a raw row: make `ModTiles` cheaper or draw fewer rows); GBC palettes from a map.
- Static pose editing, then frames/timeline. Done when the ball's cutter clip is made on the joypad and thrown in Beisbol.

# Tilemap Viewer

- Try SGB fullscreen (written like MAPVIEW's SNES path, not run in a test yet).
- The image's palettes replace the bars' on GBC (as MAPVIEW's do): keep the bars' palette.
- SGB at 160x144 colours (MAPVIEW's attribute packets).
- SGB borders (`sgb_border.py`'s 4bpp tiles and 2-byte map: no size in their `.asm`, 32x28).

# Tile Editor

- SGB fullscreen (the SNES's map): try it on hardware; the tool panel there (TILETOOL draws GB rows only; Select does nothing in fullscreen).
- TILEVIEW.MOD has 6 bytes left: `SnesCell` (1 KB of C) and `ModuleMain` (1.3 KB) in asm before adding anything.
- Opening and closing the panel swaps modules (TILEVIEW, TILETOOL): measure it on hardware; Ctrl+Z redraws the whole view.
- Selection (A held: a rectangle across tiles), lines and rectangles, more than one tile copied; GBC palettes from a tilemap's .asm.
- Save As, a `.bak`, new files (File > Create > tileset).
- FULL SCREEN doesn't hide its bars.
- The menu after Start redraws the page.

# Tilemap Editor

- Edit in SGB fullscreen (the SNES's map: cells sent as they change, a cursor there).
- Edit the palette map (GBC colours a cell) and save the .asm's `_<Name>PaletteMap`.
- Selections: copy, paste and fill an area of cells.
- Open the cursor's tile in the tile editor.

# Hex Editor

- FULL SCREEN doesn't hide its bars.
- The menu after Start redraws the page.

# Super Game Boy

- Boot time (Gearboy, to the browser reading keys: DMG 3.0 s, CGB 1.5 s, SGB 13.7 s). On SGB: stream EDITOR.DAT with multi-block reads (CMD18) once the game launch through the same reads works (above); fullscreen startup 6.3 s (reading SGB.DAT 1.5 s, streamable once SGB reads are trusted; its CRC 1.3 s; the 49 KB upload 1.9 s); each packet's fixed 67 ms wait (`src/sgb/packet.asm`), most of the first 1.7 s and the theme's palettes: try shorter on hardware (the BIOS drops packets sent too close); each module's load and page swaps about 1 s (three at SGB boot). Check Gearboy's SD timing against a real card.
- Retest on hardware: left Shift and Shift + arrows; OSK/menu opening at 160x144; the mouse with NONE and iGKB; iGKBv2 with the paced firmware (the timer-driven link poll: TEST and fast typing lose no bytes, also with the mouse moving and on a CGB; the AVR bridge and 00 bytes, mouse motion no longer typing keys, two gamepads at once, typing, the mouse, gamepads, the chatpad, a DualShock 4 or DualSense touchpad, a pen tablet); the pointer over 256x224 menus; the scroll bar at all resolutions (watch for torn lines at 160x144 and flicker in fullscreen); Shift + click; RUN from fullscreen; SGB colours at 160x144; dropped PS/2 keys with the mouse.
- Fullscreen input latency: try fewer `FsSettle` reads; speed up the snapshot compare and the page CRC read-back; the first edit on a long file moves the text gap (~6 frames). Profile with `bin/SGB.DAT`.
- Mouse: the double click is hard to hit (its timing is probably measured late; check SGB.LOG); offer mouse speed in fullscreen; flicker at 160x144.
- Theme looked wrong after 256x224 > 512x448 (not reproduced; suspect FsPalette giving up on a pending page).
- Reset instead of power cycle: blank screen from fullscreen; stock colours and doubled input from 160x144.
- SGB border is off: re-enable, or a new one showing the clock and path.
- `tests/run_geometry.sh` fails at "large document opens in editor" (already at a21c888; was "runtime 64-character limit").
- Flaky: `run_sgb_kernel.sh` golden off by 8 px (cursor not presented before capture); `run_sgb_text_session.sh` failed once.
- `tests/test_sgb_protocol.py`'s `test_rle_random_and_limits` expects a 256 px row to be refused, but `SGBFS_WIDTH` is 256.

# Terminal

- `cc`: quoted includes from outside the source's folder (`../` isn't folded); `-D`/`-I`.
- Tab completion of redirection targets.
- Scripts: arguments, variables, nesting.
- `cp -r`: progress, cancellation, rollback of a partial copy.
- Cancelling a redirected command.
- Build redirection refuses `.gb`/`.gbc` targets and `build.log`/`.cache`/`.obj` beside `project.gbp`; a project whose `output` uses another extension isn't caught. Read `output` from `project.gbp` instead.
- Build and sequence stop checks look only at the head of the keyboard queue: an Escape or Ctrl+C behind other typed keys isn't seen (`KBStopKey` leaves the queue alone unless it pops one of them).
- Spanish browser footer still says `Term` for SELECT; English says `Shell`. Needs a confident translation.
- Move the terminal's remaining English literals to strings.csv: TERMINAL's clipboard messages, termasm.c's source/output errors, termredirect.c's I/O and recovery messages. TERMINAL needs room first (1 byte left).
- `asm`/`cc` lines longer than their 42 bytes of words (`A_WORDS` in the asm block) run as a bare `asm`/`cc` (usage).
- Hardware: verify SD-backed session/history persistence, long scrollback, SGB OSK rendering, 120-character lines (wrapping, the OSK, recall) and replacing an old `FTH1` HISTORY.DAT.
- `git` ([GIT.md](notes/GIT.md#next)): a real index checksum as an option (zeros now, `index.skipHash`); GIT.MOD's load time (about 130 DMG frames before any command); room on its pages 2, 4 and 5; try it on hardware.

# Peripherals

- iGKBv2 on SGB: let the adapter's own mouse be chosen instead of the SNES mouse (not everyone has one), in fullscreen too; SGBIGKB2.DRV's slot is full (0 bytes left), so a separate driver.
- iGKBv2 drivers for what's plugged into the adapter: a pen tablet (pressure, tilt, the eraser) or a touchpad (DualShock 4, DualSense: both fingers, gestures), chosen in DRIVERS so each fits its slot.
- WorkBoy keyboard
- Game Boy Printer output.

# Other

- Find what writes the top of HRAM (a byte at `$FFF5` changed after a BUILD) before using it.
- C compiler ([COMPILER.md](notes/COMPILER.md#status-2026-11-21)): intermittent build crashes on hardware; header changes recompiling units; copy only the runtime helpers used; configurable output; error messages; `#`/`##`; designated initializers; struct arguments; register allocation.
- Document real differences between X-series carts.
- Ports to other cartridges (loader, SD access, memory layout).
