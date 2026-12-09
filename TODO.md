# Rendering

- SGB resolutions: 512×224, and shared tiles in the 256×224 renderer ([roadmap](notes/SGB.md#resolution-roadmap)).
- 8X8 TILES font: tile-mapped drawing (GB: font tiles in VRAM; SNES 256×224: map entries, not rasters). More fonts (Tiny5 Mono in `img/fonts/tiny5mono_font.png`), separately for text and code.
- 512×448 text: blank after a map closes until the app redraws; Gearboy's half-size render skips the OSK; check legibility on hardware ([SGB_HIRES_TEXT.md](notes/SGB_HIRES_TEXT.md)).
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

# Window Layer

- Hints follow the last input (`input_keys`, `FooterCompose`): after a key A shows ↵, B ⌫, Select ⭾ and Start the escape icon. The find bars have their own keyboard hint (`FIND_KEYS_FOOTER`: Escape closes them, Enter finds, Menu or Super opens their menu; `ModPanel`'s `PANEL_INPUT_KEYS`). The Menu and Super keys are `KEY_MENU` everywhere; the iGKB's Menu key (HID Application) is mapped but untested, and it can't send Super.
- Status bar strings too wide beside the clock are cut at build time (`strings.py`'s `fit`, a warning), not at runtime: a message's numbers can still run under the clock.
- `img/ui_font.png`'s layout (2026-12-04, `src/charmap.asm` names every code): ⌫ (8) and ⌦ (127) have light grey pixels the 1 bpp fonts don't draw; 157 is the last free code below 160.

# Text Editor

- Find and replace, Ctrl+D: test on hardware (Ctrl+D loads FIND.MOD each press: check it feels quick enough); a large document's search covers only its loaded window; no whole-word or match-case option; REPLACE ALL is an undo step per replacement; a pad needs the on-screen keyboard (Select) to type and confirm the text.
- Multiple selections (Ctrl+D keeps each): test on hardware (and Alt+click, Alt+drag with a real Alt and mouse); SGB fullscreen draws only 2 extra selections a row (and test it on hardware); NAME.MOD now loads for SAVE AS and RENAME (check it isn't slow).
- Column selection (Alt+Shift+arrows, Alt+Shift+drag): test on hardware, a real Alt+Shift with the mouse; a block of no width shows only the cursor's caret; Enter does nothing in it.
- Save As into another folder.
- Closing a document briefly shows its rows unstyled.
- A shared JSON reader/writer for modules (THEME.MOD has its own).
- `ScrollX` ignores bold widths.
- Fixed-width code: bold keywords widen cells (needs a 4 px bold font); registers share keyword blue; the preprocessor colours only the directive; RGBDS string interpolation isn't lexed.
- Syntax definitions: read the text form on the device; markers over 2 chars (Lua's `--[[`), nested comments, HTML/YAML rules; one file per extension.
- First scan after an edit near the top of a big C file is slow (~0.5 frame/KB on GBC).
- Test code highlighting on DMG and italics on screen.
- SGB colours at 160x144: test on hardware; the bars' own palette; a map's palettes 4-7 and colour 0; the tile viewer's rows; theme the in-game menu; themes beyond colours in fullscreen (needs kernel space).
- Rebalance PSRAM between the clipboard, undo log and piece table.
- Ctrl+End restarts its line count from the file start.
- Keep unsaved edits across a reset (persist the piece table and add buffer).
- Large-file window limits: moving it clears undo; selection and Ctrl+A stop at its edge; comments/fences opened before it aren't seen; lines over 8 KB with wrap off.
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

- Sort: try a 1,000-entry folder on hardware (the names are all read and Shellsorted in BROWSER.MOD).
- Find (EDIT > FIND, or type in the list; SEARCH.MOD): test on hardware with the OSK and in SGB fullscreen (the bar is the status bar there); a 1,000-entry folder (each key reads names until the rows are full, Enter filters and sorts all of them); how long the module loads take (BROWSER.MOD, SEARCH.MOD, BROWSER.MOD again). Up/Down can't move through the matches while the bar is open. The filter lasts until B, a new folder or a new browser. BROWSER.MOD has 52 bytes left, SEARCH.MOD (6.75 KB of 7.25) 223.
- RECURSIVE and ALL FILES (SEARCH.MOD's `Walk`, `Results`): test on hardware with a full card (time, the box's count); each folder costs a frame (`ModFrame` for Start); 224 folders and 224 matches at most (`+` after the count when it stops); the results are gone after B or opening one (the next search walks again); long paths are cut at the row's end, not shown from their tail; no INFO or OPEN AS from the results.
- Find, next steps:
  - Wildcards: `*` and `?` in a name (`*.gb`), matched whole rather than as a part of the name; no wildcard keeps today's "name contains".
  - Paths and `**`: `beisbolgb/**/*.asm` walks the folders under the one it names; results are listed with their paths relative to where the search started, and opening one opens it there.
  - Exclusions: patterns to leave out (`!*.o`, `!build/**`), typed after the pattern, and maybe a saved default list (hidden files and `.git` out unless HIDDEN FILES shows them).
  - Scope: done (DIRECTORY, RECURSIVE, ALL FILES); room for more folders and matches (SEARCH.MOD's own module page is nearly full, PSRAM isn't).
  - Keep the last searches (FIND_BLOCK-style history) and the filter between browser sessions.
- File > Create > folder, text, tileset, map.
- Move FatFs helpers out of ROM0.
- Delete to trash (unless deleting from trash).

# Spreadsheet

Plan: [SPREADSHEET.md](notes/SPREADSHEET.md#implementation). `CSVVIEW.MOD`, opened on a `.csv`.

- Stage 1, the read only viewer (`CSVVIEW.MOD`): done in Gearboy, all sixteen Beisbol CSVs (`CsvCorpus`). Left: try it on hardware (DMG, GBC, SGB fullscreen: it renders in Mesen through the real kernel, `scripts/screenshots.sh`'s `sheet`; the window header with the mouse's scroll bar); a move past the visible columns draws every row (~22 frames on DMG): on GBC, 32-tile rows (its second VRAM bank) could scroll sideways with SCX, the row numbers then in a window column (`RenderWindowRows`, pointing at each row's last two tiles; it would snap while GBC's smooth scroll moves the rows under it); a file over 128 KiB is read through `ModRead`, 128 bytes a call re-reading its sector (slow: make `FileViewRead` keep its sector, or `ModRead` 512); the 4 px font has no ¶ ¬ ¦ » (a quoted newline is a dim `/`, the others blank); HELP has no CSV page; an empty `.csv` opens as text.
- Stage 2, editing: a long UTF-8 field row with the OSK, Apply/Cancel, undo, edits in PSRAM, a host save through a temporary file (byte-identical when unchanged); an empty `.csv` opens here; probably a wide module.
- Stage 3: clipboard ranges, fill/clear, insert/delete rows and columns, Go To, Find, column width, header source (record 4 for `learned_moves.csv`).
- Stage 4: temporary sort/filter, selection sums, Beisbol profiles (team groups).

# Map Editor

Plan: [MAP_EDITOR.md](notes/MAP_EDITOR.md).

- v2 map format (in `beisbolgb`): `map_format.inc` macros, one line per record, giving today's bytes; a v1 to v2 converter. All five maps assemble the same with rgbasm and on the device; measure Overworld's device build time.
- Unity: a v2 exporter and importer (import then export is byte-identical), and a `MAP_REVISION` check so neither side overwrites a newer file.
- Model: the editor's v2 parser and emitter in PSRAM records, tested on the PC with `HOST_TEST`; then render v2 maps from the records instead of the `ASM.MOD` cache (v1 maps keep the cache view).
- Save: streaming write ABI calls mirroring `FileViewOpen`/`ModRead` (temp file, commit with `.bak`, abandon), plus Save As and Revert.
- Editor shell: tile cursor, A to pick and cycle overlaps, B to run, the Select tool panel, a map-editor mode in the host's `VIEW_MENU` menu; edit state kept in `MapContext`/PSRAM.
- First edits: tile and stamp placement and fills, move/duplicate/delete/draw order, undo/redo. Done when an edited map goes through Unity unchanged and builds into Beisbol.
- From the viewer, still open: SGB fullscreen on hardware (flicker, the HDMA switch), a SNES-side loader, no assembler log while a map builds; 512x448: over 383 tile pairs, horizontal scroll moves 2 px, HDMA plus ICD2 DMA can crash the first 5A22 revision; GBC bars use the map's palette 0, not the theme's; the menu after Start reruns the viewer (DMG redraws the map).
- Later: zoom (1/4, 1/16, 1/64) from the composed-tile cache; signs' text in the game's charmap; share the loader with Beisbol's SNES version.

# Animation Editor

Plan: [ANIMATION.md](notes/ANIMATION.md). `ANIM.MOD`, opened on a `.gbms`; the map editor places clips and opens them here.

- `.gbms` v2 (in `beisbolgb`): `metasprite_format.inc` with full poses per frame, `FRAME_END` emitting the deltas; a v1 to v2 converter; both libraries assemble to the same bytes, checked by a PC decoder against `CopyMetaSpriteToOAMBuffer`.
- Unity: v2 exporter and importer, import then export byte-identical.
- Shared metasprite decoder in `modules/lib`, used by `ANIM.MOD` and the map editor.
- Viewer done (`ANIMVIEW.MOD`, v1 read directly, [ANIMATION.md](notes/ANIMATION.md#viewer)). Left: SGB fullscreen (the SNES map, so the module goes wide); playback skips poses on DMG (~3 frames a raw row: make `ModTiles` cheaper or draw fewer rows); GBC palettes from a map.
- Static pose editing, then frames/timeline. Done when the ball's cutter clip is made on the joypad and thrown in Beisbol.

# Tilemap Viewer

`TMAPVIEW.MOD` (`.tilemap` with its `.asm`). Left: try SGB fullscreen (written like MAPVIEW's SNES path, not run in a test yet); the image's palettes replace the bars' on GBC (as MAPVIEW's do): keep the bars' palette; SGB at 160x144 colours (MAPVIEW's attribute packets); SGB borders (`sgb_border.py`'s 4bpp tiles and 2-byte map: no size in their `.asm`, 32x28).

# Tile Editor

- SGB fullscreen (the SNES's map): try it on hardware.
- FULL SCREEN doesn't hide its bars.
- The menu after Start redraws the page.

# Hex Editor

- FULL SCREEN doesn't hide its bars.
- The menu after Start redraws the page.

# Super Game Boy

- Boot time (Gearboy, to the browser reading keys): DMG 3.0 s, CGB 1.5 s, SGB 13.7 s (were 4.6, 2.3, 17.8). Done: the keyboard driver's CRC a byte at a time (was a bit: 3 s on SGB); blank rows skip the glyph loop (the cleared loading screen took about 50 frames); no empty-screen draw before the browser; EDITOR.DAT streamed with multi-block reads (CMD18, `StreamBlocks` in fatfs.c: 63 frames to 8 on DMG), not yet on SGB, whose game launch through the same reads fails (above). Left on SGB: fullscreen startup 6.3 s (reading SGB.DAT 1.5 s: streamable once SGB reads are trusted; its CRC 1.3 s; the 49 KB upload 1.9 s); each packet's fixed 67 ms wait (`src/sgb/packet.asm`), most of the first 1.7 s and the theme's palettes: try shorter on hardware (the BIOS drops packets sent too close); each module's load and page swaps about 1 s (three at SGB boot). Gearboy's SD timing may not be the card's: check on hardware.
- Retest on hardware: left Shift and Shift + arrows; OSK/menu opening at 160x144; the mouse with NONE and iGKB; iGKBv2 with the new firmware (the AVR bridge and 00 bytes, typing, the mouse, gamepads, the chatpad); the pointer over 256x224 menus; the scroll bar at all resolutions (watch for torn lines at 160x144 and flicker in fullscreen); Shift + click; RUN from fullscreen; SGB colours at 160x144; dropped PS/2 keys with the mouse.
- Fullscreen input latency: try fewer `FsSettle` reads; speed up the snapshot compare and the page CRC read-back; the first edit on a long file moves the text gap (~6 frames). Profile with `bin/SGB.DAT`.
- Mouse: the double click is hard to hit (its timing is probably measured late; check SGB.LOG); offer mouse speed in fullscreen; flicker at 160x144.
- Theme looked wrong after 256x224 > 512x448 (not reproduced; suspect FsPalette giving up on a pending page).
- Reset instead of power cycle: blank screen from fullscreen; stock colours and doubled input from 160x144.
- SGB border is off: re-enable, or a new one showing the clock and path.
- `tests/run_geometry.sh` fails at "large document opens in editor" (already at a21c888; was "runtime 64-character limit").
- Flaky: `run_sgb_kernel.sh` golden off by 8 px (cursor not presented before capture); `run_sgb_text_session.sh` failed once.
- `tests/test_sgb_protocol.py`'s `test_rle_random_and_limits` expects a 256 px row to be refused, but `SGBFS_WIDTH` is 256.

# Peripherals

- WorkBoy keyboard
- Game Boy Printer output.

# Other

- Find what writes the top of HRAM (a byte at `$FFF5` changed after a BUILD) before using it.
- C compiler ([COMPILER.md](notes/COMPILER.md#status-2026-11-21)): intermittent build crashes on hardware; header changes recompiling units; copy only the runtime helpers used; configurable output; error messages; `#`/`##`; designated initializers; struct arguments; register allocation.
- Document real differences between X-series carts.
- Ports to other cartridges (loader, SD access, memory layout).

# Terminal command interfaces

- First adapter: `build [project.gbp]` uses the shared project pipeline, a versioned command record and separate tool/loader/filesystem results ([TERMINAL.md](notes/TERMINAL.md#command-interfaces-to-modules)).
- Bounded stdout/stderr chunks now preserve partial lines across module returns; build tool errors are retained in scrollback.
- Terminal builds now cancel safely between module phases (hold B, or queued Escape/Ctrl+C); no forced unload during filesystem I/O.
- Build supports `>`, `>>`, `2>` and `2>>`, including checked temporary replacement, rollback and recovery-file reporting.
- Standalone `asm source.asm [-o output.gb]` now uses saved-source ASM/LINK phases, checked new-file output, command streams and cancellation.
- Standalone `cc [-S] source.c [-o output]` runs CCA/CCB/CCC from the card (runtime-wrapped, no project defines), then ASM/LINK, or writes the assembly with `-S` ([TERMINAL.md](notes/TERMINAL.md#standalone-compiler-implemented)).
- `cc`: quoted includes only from the source's folder (`../` isn't folded there); no `-D`/`-I`; CC's errors are numbers (`C ERROR n`), as on the device.
- Every builtin sets a command result; `cat/more/head/hexdump/ls/stat/pwd/help/history/modules` accept `>`/`>>`/`2>` (TERMTOOL's shell page, [TERMINAL.md](notes/TERMINAL.md#builtin-results-and-redirection-implemented)). `;`, `&&` and `||` sequences run on those results ([TERMINAL.md](notes/TERMINAL.md#command-sequences-implemented)); `echo` and `$?` too ([TERMINAL.md](notes/TERMINAL.md#echo-and--implemented)); Tab completes the line's last command (not redirection targets). `source file` runs scripts ([TERMINAL.md](notes/TERMINAL.md#scripts-implemented)): no arguments, variables or nesting; held B, Escape or Ctrl+C stops it (or a sequence) between commands. `cp -r` copies folders (the browser's paste service): no progress, cancellation or rollback of a partial copy. A redirected command can't be cancelled; `help` now loads TERMTOOL.
- Build redirection refuses `.gb`/`.gbc` targets and `build.log`/`.cache`/`.obj` beside `project.gbp`; a project whose `output` uses another extension isn't caught. Read `output` from `project.gbp` instead.
- Build and sequence stop checks look only at the head of the keyboard queue: an Escape or Ctrl+C behind other typed keys isn't seen (`KBStopKey` leaves the queue alone unless it pops one of them).
- Spanish browser footer still says `Term` for SELECT; English says `Shell`. Needs a confident translation.
- Sources moved to `modules/terminal/` (shared command/stream headers stay in `modules/lib/`).
- English literals left in the terminal (TERMCMD's and TERMTOOL's main page now use strings.csv): TERMINAL's clipboard messages, termasm.c's source/output errors, termredirect.c's I/O and recovery messages. TERMINAL has no room for more code.
- Hardware: verify SD-backed session/history persistence, long scrollback and SGB OSK rendering.
