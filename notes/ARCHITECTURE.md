# Architecture

FatPak is a Game Boy text editor and game launcher built as a single 128 KiB
EverDrive GB X7 OS image for DMG, CGB and SGB: SD file editing, PS/2 input,
styled text, stock-compatible saves, RTC, save states and Game Genie codes.

See also [README](../README.md) (controls, building), [TODO](TODO.md),
[EverDrive compatibility](EVERDRIVE.md) (file formats, launch) and
[In-game menu](GAME_MENU.md) (capture/restore). Paths are relative to the repo root.

## Toolchain

| Tool | Used for |
| --- | --- |
| [RGBDS](https://rgbds.gbdev.io/) 1.0 | `rgbasm`, `rgblink`, `rgbfix` |
| [SDCC](https://sdcc.sourceforge.net/) 4.2 (`-msm83 --asm=rgbds`) | C to RGBDS assembly |
| Python 3 + Pillow | Asset conversion, page splitting, layout checks |
| [Gearboy](https://github.com/Q-Bert-Reynolds/Gearboy) fork | EverDrive mapping, SD, RTC, cart button and PS/2 emulation; MCP debugging |

**Assembly** for hardware, hot paths and heavy lifting (drawing, input, memory,
text buffer, SPI); **C** for higher-level logic (editor state, menus, file API).
FatFs is C as a third-party library.

## Building

```mermaid
flowchart LR
  subgraph assets["make assets (python)"]
    png[img/*.png] -->|img2rgbds.py| imgasm[img/**/*.asm, .tiles, .tilemap]
    fontpng[ui_font.png, fonts/*.png] -->|fonts.py| fontasm[img/fonts/font_*.asm]
    border[default_sgb_border.png] -->|sgb_border.py| borderasm[default_sgb_border.asm]
  end
  csv[data/strings/strings.csv, data/help/*.txt] -->|strings.py| strh[src/strings.h] & lang[bin/LANG/*.DAT]
  subgraph c["C (per file)"]
    cfile[src/*/name.c] -->|sdcc| raw[build/c/src/*/name.asm]
    raw -->|bank_split.py + .banks| casm[build/asm/src/*/name.asm]
    raw -->|bank_split.py| calls[build/c_calls.asm + c_modules.inc]
  end
  main[src/main.asm] -->|rgbasm| obj[build/main.o]
  imgasm & fontasm & borderasm & casm & calls --> main
  menu[ingame_menu.py] --> menugfx[build/ingame_menu.asm] --> main
  obj -->|pages.link, rgblink, check_pages.py, rgbfix| rom[bin/GBCOS.gbc + .sym]
  rom --> os[bin/GBCOS.BIN]
  fontasm & borderasm & lang -->|data_file.py| data[bin/EDITOR.DAT]
```

- **One assembly unit.** `src/main.asm` includes `src/fatpak.inc`, which lists
  every subsystem and `build/c_modules.inc`. C files compile independently (FatFs
  is the one amalgamation). `pages.link` places resident code and page fragments;
  `check_pages.py` verifies and prints page usage.
- **Generated assets are committed** (`img/**/*.asm`, `*.tiles`,
  `src/constants.h`, `src/strings.h`, the ROM); generated C assembly lives
  only in `build/`.
- **Targets:** `all` (clean, assets, assemble, run), `assemble`, `code`
  (assemble + run), `assets`, `run`, `clean`.
- **`LANGUAGE=EN|ES|FR|IT|PT|DE|JA`** picks the generated string include. Editor,
  clock and cart-menu labels are still hard-coded English.
- **Install:** if `/media/qbertreynolds/GAMEBOY` is mounted, `make assemble`
  copies `GBCOS.BIN` and `EDITOR.DAT` to `GBCSYS/`. Keep them in sync (data
  version 5).
- **Constants:** `src/constants.asm` is the one place for them (asm reads it whole, scripts through
  `utils.constants`). `scripts/constants_header.py` (every build) writes the ones C names into
  `src/constants.h`, rewriting it only when that set or their values change, so asm-only edits recompile no C.
  Parenthesize expressions.
- **Incremental builds:** each OS C file's `.d` (`sdcc -M` through `scripts/c_deps.py`) lists what it includes;
  a module source recompiles only when it, an include or its SDCC command changes (`module_build.py`'s `.dep`
  beside each `build/modules/<NAME>/*.raw.asm`). Generated headers are rewritten only when their text changes.
  A flag change in the Makefile (`ALLOC_HARDER`) needs its `build/c/...asm` removed by hand.

## Source layout

| Path | Contents |
| --- | --- |
| `src/main.asm`, `fatpak.inc` | Header, boot; includes every module (order matters) |
| `src/app/` | Startup (`main.c`), menus/shortcuts (`menu.c`), `Choose` and dialogs (`dialogs.c`) |
| `src/editor/` | Edit loop, documents, navigation, large-file window, view/bars, help, filename prompt, OSK, text buffer, keywords, undo |
| `src/browser/` | Folder browser (`browser.c`), file-info host (`info.c`), UTF-8/path helpers (`paths.c`) |
| `src/ui/` | Layout, renderer, boxes, text formatting, footer clock, frame waits, theme/color, SGB, fades, icon escapes |
| `src/game/` | Loader UI (`loader.c`), loading display (`loading.asm`), launch (`launch.asm`), cart menu (`ingame.asm`), snapshots (`snapshot.asm`) |
| `src/fatfs/` | FatFs (`lib/`), SD/SPI (`sd.asm`), file API and game-file formats (`fatfs.c`) |
| `src/keyboard/` | PS/2 driver, keyboard-test host (`test.c`) |
| `src/rtc/` | Calendar I2C, clock-dialog host, date validation, FAT timestamps, game RTC |
| `src/modules/`, `modules/` | Module loader and module ABI wrappers; module sources and `abi.json` ([MODULES.md](MODULES.md)) |
| `src/core.asm`, `gbdk.asm`, `memory1.asm`, `math.asm`, `strings.asm`, `far_call.asm` | Trampoline, VBlank waits, tile/sprite/memory copies, a multiply and 32-bit divide, `PutNumber` (decimal text), `FarCall` |
| `src/input.*`, `interrupts.asm` | Joypad/keyboard input and repeat, interrupt vectors |
| `src/charmap.asm`, `constants.asm`, `macros.asm`, `hardware.inc`, `wram.asm`, `sram.asm` | Charmap, constants, macros, registers, RAM layout |
| `scripts/` | Python build tools: asset converters, `constants_header.py` (constants header), `c_deps.py`, `bank_split.py`, `module_build.py`, page/ABI checkers, `data_file.py`; run from the repo root (the Makefile does) |
| `tests/` | Python bank-split/glyph checks; Gearboy-driven `run_*.sh` integration tests |
| `img/`, `data/`, `sd/` | Graphics, fonts, strings, help text; sample SD contents |

## Boot

The XT extended header occupies `$00E0-$00EF`: fifteen reserved zero bytes and
link accessory flags `$60` (PS/2 and insideGadgets USB keyboards) at `$00EF`.
`rgbfix -k XT -l 0x33` marks it through the cartridge licensee fields.
`ClearTiles` and `HideAllSprites` live in always-mapped bank 1 to make room in ROM0.

`Main` (cold) and `WarmMain` (return from a game) in `src/main.asm`:

1. Set OS mapping, reset cart-switch state, restore the editor VBlank vector.
   Cold boot only: configure the factory feature mask and mapper RTC controls
   ([EverDrive](EVERDRIVE.md#clock-and-rtc)).
2. Clear HRAM; detect CGB by the VBK write/read probe (no boot-ROM register
   reliance, so it works after a warm return). Pocket/GBA aren't distinguished.
3. Outside CGB, `MLT_REQ` probe sets `SYS_INFO_SGB`; set SGB palettes. Copy the
   OAM DMA routine to HRAM.
4. CGB: double speed (`ThemeApply` sets the palettes later).
5. Clear WRAM, pick CPU tile copies (warm) or HDMA (cold CGB), set the stack,
   silence sound, init drawing, interrupts and keyboard.
6. `_AppMain` (`src/app/main.c`) draws a header, clock footer and loading box
   with the resident VWF, then backs up the previous game's save, loads
   `EDITOR.DAT`, restores `EDITOR.SWP` if needed, runs `tb_Load`, and reads
   `SESSION.DAT` to reopen the document (only if the editor was open) or the
   last folder (root if missing). Then `Editor()`; it never returns.

`OS Info` (`$01F0-$01FF`) holds stock launch/init/return/snapshot flags and the
mapper-write byte backup. Cart RAM ownership comes from `EDITOR.GAM` and
`REGISTRY.BIN`, not these flags.

## Memory map

- **Resident image** `$0000-$7FFF`: always mapped and writable; mapper writes
  clobber a few bytes, which launch saves for warm return.
- **OS pages** `$A000-$BCFF`: 8 KB image fragment selected by `$BD08`, `$1D00`
  usable bytes; image pages 4-15. `$BD00-$BFFF` holds registers and the
  PSRAM/save window.
- **WRAM0:** 1 KB stack (FatFs needs depth), OAM buffer, shared vars, keyboard
  queues, text buffer and renderer vars, `_font_widths` (page aligned), most C
  globals. Large-file and game bookkeeping live in writable resident ROM
  (`fatfs.asm`).
- **WRAMX 1:** `tile_buffer`, `bkg_buffer` (19 blocks × 40), `win_buffer` (360 B,
  gap-move chunks), `tile_attrs`, lexer row states (the first 3,072 bytes, which
  a wide module borrows as its BSS while it runs), `cmd_buffer` (row bitmap,
  page aligned), `str_buffer`, `name_buffer`, `render_dma_buffer`.
- **HRAM:** `loaded_bank`, input, `pad_latch`, interrupt vars, OAM DMA routine,
  `vbl_done`, `sys_info`.

### PSRAM

`$BE00-$BFFF` shows the 512-byte block selected by `$BD03:$BD02` (battery save
RAM instead when `$BD06` bit 1 is set).

| Blocks | Editor use |
| --- | --- |
| `$0100-$017e` | Text gap buffer (127 blocks, 65,024 bytes) |
| `$0180-$01ef` | Undo ring (112 blocks, 56 KiB) |
| `$01f0-$01ff` | Settings/signatures, the theme in use (offset `$100`, `THEME_OFFSET`) and 7,808-byte clipboard (from `$180`) |
| `$3d00-$3d54` | `EDITOR.DAT` v5 (85 blocks): header, fonts, SGB border, help, paired shift tables (77), VWF bold widths (84) |
| `$3d55-$3d64` | Filename prompt undo ring (64 states) |
| `$3d65-$3d67` | The open file's syntax definition (`SYNTAX_BLOCK`, `fs_LoadSyntax`) |
| `$3a05-$3a07` | Terminal cwd/browser return path, input/history and sixteen output rows, owned by the active browser session |
| `$3a80-$3a88` | SETTINGS > THEME: the themes' names (`THEME_LIST_BLOCK`) and a theme file's text (`THEME_JSON_BLOCK`) |
| `$0200-$03ff` | The viewers, one at a time while it runs (and across its menu): `MAPVIEW.MOD`'s wrapper `ASM.MOD` builds, then the map's cache, both files' tiles and drawn chunks, the cache's path at `$03ff` for the browser; standalone terminal `asm` uses `$0200-$027f` for its saved source and `$03ff` for bounded command state; `TILEVIEW.MOD`'s SNES tiles (`$0240`); `CSVVIEW.MOD`'s file (`$0200-$02ff`) and record index (`$0300-$03fe`) |
| `$0400-$3cff` | Large-file add buffer (`ADD_MAX` = `$720000` bytes), bounded before protected assets |
| `$0400-$0bff`, `$0c00-$0fff` | While a text-buffer document is open: `ASM.MOD`'s ROM image (1 MiB) and symbol table ([ASSEMBLER.md](ASSEMBLER.md)) |
| `$3d80-$3dc5` | Module staging, page backups and the WRAMX backup ([MODULES.md](MODULES.md)) |

| Blocks | Game use |
| --- | --- |
| `$0000-$3bff` | Launched ROM (max 7.5 MiB) |
| `$3c00-$3ca3` | State-file staging for Load |
| `$3ca4-$3cbf` | The loaded language ([LANGUAGES.md](LANGUAGES.md)) |
| `$3e2f` | Snapshot path and RAM-size metadata |
| `$3e3f` | Pre-rendered filename header (offset `$20`), the menu's footer text (offset `$c0`) |
| `$3e40-$3ee3` | Stock 82 KiB live snapshot |

The two overlap deliberately: launch saves editor state to SD first. PSRAM is
volatile; `EDITOR.SWP` keeps small-file text, settings and clipboard, but not
undo or unsaved large-file edits.

## Banking and calling conventions

- `loaded_bank` mirrors `$BD08`; `SET_BANK` updates both. Cart-menu capture and
  restore use resident page switchers while game HRAM is live.
- `TRAMPOLINE Label` far-calls from asm; arguments only in `a`, `de` and RAM.
- **SDCC `sdcccall(1)`:** arg 1 in `a`/`de`; arg 2 in `e` (if arg 1 was in `a`)
  else `a`/`bc`; the rest on the stack, callee pops. Returns `a`, `bc`, `debc`.
  `_tb_Insert::` is `tb_Insert()` in C.
- **Placement:** `.banks` files beside each `.c` assign functions to ROM0, FIXED
  or pages 4-15. `bank_split.py` resolves calls across all modules: same-page
  and resident calls stay direct; cross-page calls share one thunk per target in
  `build/c_calls.asm` (`FarCallInline` keeps stack args). Editing a `.banks` file
  re-places without recompiling. Private names get module prefixes. Asm entry
  points callable from C use `BANKED_C` stubs (register args only).
- **Space:** code must end below `$BD00` in every page, and every page is
  essentially full. Check `check_pages.py` output and `build/main.map` first.
- **C restrictions** (no SDCC libraries linked):
  - `_GSINIT` never runs: initialize globals in code (WRAM is zeroed).
  - `_mullong`/`_divulong` are in `src/fatfs/lib/runtime.c`; `memcpy`,
    `memset`, `memcmp`, `strchr` in `fatfs.asm`. Avoid 16-bit `*`/`/` elsewhere.
- **SDCC pitfalls:** always build with the Makefile's
  `--no-peep --peep-file peephole.def` (plain output stores through a stale
  `hl`). SDCC also clobbered `hl` reading a `signed char` global (see
  `RenderAfterEdit`). When C misbehaves, read the generated asm.
- **Allocator effort:** `fatfs.c` builds with `--max-allocs-per-node 100000` (the Makefile's
  `SDCC_EXTRA`): about 3.6 KB smaller than the default, 9 minutes to compile, so it includes nothing that changes
  often (not `strings.h`: `str_hash` in `src/strings.asm`; `CrashLog`'s caller shows its message). The Makefile's
  `ALLOC_HARDER` files use 25000 (~0.9 KB, about a minute; 2026-12-02), and so does a module with `"allocs"` in
  `modules.json` (BROWSER.MOD 934 bytes smaller, MAPVIEW.MOD 244).
- **FatFs trimmed for FatPak:** `FATPAK_LDST_ASM` (`ld_16`, `ld_32`, `st_16`, `st_32` in asm: ~200 bytes of
  ROM0) and `FATPAK_LATIN_UPPER` (`ff_wtoupper` for Latin-1 only: its 686 bytes of Unicode tables were
  ROM0, and only long-name matching uses it with code page 850) in `lib/ff.c` and `lib/ffunicode.c`.

## Interrupts and input

| Vector | Handler |
| --- | --- |
| VBlank | `VBLInterrupt`: OAM DMA, `LatchPad`, `vbl_done` |
| STAT | `LCDInterrupt` → `rLCDInterrupt` (`RenderLCDInterrupt` in the editor) |
| Serial | `SerialInterrupt`: PS/2 bits into the scan-code ring |

- **Joypad:** `UpdateInput` (from `WaitFrame`) reads buttons and processes queued
  scan codes. VBlank also latches new presses into `pad_latch`, read with
  `PadPressed()`, so presses aren't lost during multi-frame redraws.
- **PS/2:** the keyboard clocks bits into the link port; 11-bit frames go into a
  64-entry ring. `ProcessKeyCodes` decodes through `kb_jump_table.asm` per
  `kb_mode`: `KB_MODE_BUTTONS` (keys act as pad buttons), `KB_MODE_EDITOR`
  (key + modifier events for `KBPopEvent`, `KEY_*` codes), `KB_MODE_TYPING`
  (legacy, unused). No host-to-keyboard traffic, so no LEDs/caps lock.
  Detected at boot; KEYBOARD TEST calls `KBListen` later. In Gearboy, Caps Lock
  toggles the emulated keyboard.
- **iGKB**: removed (2026-11-13; detection had been disabled and it was untested).
  The handlers and USB HID key codes are in git history before that.

## Editor

```mermaid
flowchart TD
  loop[Editor loop, once per frame] --> keys[KBPopEvent / PadKey]
  keys --> handle[HandleKey / HandleFileKey]
  handle -->|cursor key| moved[PlaceCursor via row tables]
  handle -->|edit| edit[tb_Insert / tb_Delete, RenderAfterEdit rescans until rows realign]
  handle -->|scroll one row| scroll[ScrollRing + tb_ScrollRows + tb_RenderRows]
  handle -->|menu, load, jump| full[Refresh: tb_Render every row]
  edit & scroll & full --> draw[EditorDraw: RenderRow draws changed rows]
```

`editor.c` holds init, edit/selection commands and the loop; `navigation.c`
cursor movement, `document.c` open/save, `window.c` large-file windows,
`view.c` cursor/selection/bars, `osk.c` + `osk.asm` the on-screen keyboard;
`editor/state.h` is the shared state. `HandleKey` sets one flag per frame:

| Flag | Meaning | Work |
| --- | --- | --- |
| `moved` | Cursor moved | `PlaceCursor` finds its row in `tb_row_starts`, moves the sprite |
| `edited` | One insert/delete | `RenderAfterEdit` rescans from the previous row until a row starts where it used to (± the edit) |
| `redraw` | Rows rescanned, text unchanged | `Draw`: selection, bars, `EditorDraw` |
| `dirty` | Anything else | `Refresh` renders every row and scrolls the cursor into view |

The status bar's line number is `LinesBefore(top)` plus the LF-ended rows above
the cursor. `LinesBefore` caches `counted_pos`, counting only new LFs with
`tb_CountLines`; small edits before it adjust it, big ones reset it.

Known-slow work shows a box first via `ShowBusy` ("Loading...", "Saving...").
Help, browser, messages and prompts write `tile_buffer` rows directly and call
`EditorDraw`; keyboard test uses `BeginFullScreen` without bars.

### Text buffer (`src/editor/text_buffer.asm`)

Gap buffer in PSRAM `$0100-$017e` via the window. Positions are logical (gap
excluded); physical offsets map to block + window offset.

- **Gap is zeroed and text never contains 0**, so `tb_Load` recovers the layout
  (text, zeros, text). `TXT3` marks a valid buffer; boot restores the swap
  otherwise. `TBMoveGap` copies ≤256-byte runs through `win_buffer` and zeroes
  what it leaves; the gap only moves on edits away from it.
- **Lexing** (`TBLex`): `TBScanRow` calls the lexer per character, which returns
  `tb_attr` (low nibble width, high nibble style: `STYLE_TEXT`, `STYLE_BOLD`,
  `STYLE_MARK`, `STYLE_CODE`, `STYLE_HEAD`..., looks in `style_looks`, the theme's) and
  `tb_next_state` (committed by `TBCommit`). `TBDrawChar` stores the attr in
  `tile_attrs`; all width measurement (`RenderCursorX`, `PosAtX`, selection,
  drawing) reads from there. `SetLang` picks the lexer by extension: `.md` is
  markdown, an extension with a syntax definition is code (below), anything else
  plain. The lexer and the row functions (`TBLex` through `tb_ScrollRows` and
  `KeywordLookup`) are in page 14 (`DOC_PAGE`) behind ROM0 thunks;
  `TBEdited` and the text access helpers stay resident. A 2-byte state is saved per row in
  `tb_row_states`; wrapped words return to the state after the last space;
  rendering from an unknown state scans from the line start (`TBSyncState`).
- **Markdown:** `#`×1-6 + space is a heading (`TBPeekHeading`; level kept in row
  state; H1-H4 drawn in `FONT_H1`-`FONT_H4`). `**` toggles bold; lone `*`/`_`
  opens italic before a non-space when not inside a word, closes after a
  non-space when no word follows; `` ` `` toggles code. Markers are dim
  `STYLE_MARK`.
- **Code** (`TBLexCode`) is styled by a syntax definition,
  `/GBCSYS/SYNTAX/<KEY>.SYN`, compiled by `scripts/syntax.py` from
  `data/syntax/*.txt`. A file's key is the text after its last dot, or its whole
  name without one (`MAKEFILE.SYN`, `GITIGNORE.SYN`), at most 12 chars; one
  .SYN per key. There are definitions for C, C++, RGBDS asm, ca65 (`.s`),
  project.gbp, Python, Lua, shell, Makefiles, .gitignore, JSON, .banks, rgblink
  and ld65 scripts and SDCC peephole rules. `fs_LoadSyntax` (page 13) loads the open file's when `SetLang` runs:
  its header (line comment, block open/close, two quotes, escape, directive char,
  `SYN_*` flags for case-folded keywords, `.` in words, labels, `$`/`%` numbers)
  goes to `syn_flags` in WRAMX, its keyword buckets to PSRAM `SYNTAX_BLOCK`
  (3 blocks). A `.c`/`.asm` file whose definition is missing is plain text;
  another extension with one is `LANG_CODE`. State holds token mode (word,
  string, second quote, line/block comment) and the word's style, decided at its
  first char by `TBPeekWord` + `KeywordLookup`, which reads the definition's 32
  buckets (`first char & 31`) through the window and puts the text's block back.
  Multi-line state (block comments, markdown fences) comes from `TBLineState`:
  checkpoints every 1 KB (`tb_checks`, invalidated by `TBEdited`), scanning
  forward with `TBCheckRun`/`TBCheckRunMD`. Those scanners must agree with
  `TBLexCode`/`TBLexMD`. Adding a language is a `data/syntax` file, no OS change.
- **Rows** (`TBScanRow`): ≤160 px and ≤40 chars; end after LF, wrap after the
  last space, trailing spaces/LF may hang. Control chars draw as spaces. With wrap
  off (`tb_nowrap`, Alt+Z) a row is a whole line offset by `tb_left`; `ScrollX`
  (view.c) adjusts it, keeping 40 px left of the cursor scrolling right and 120
  px scrolling left.
- **Row tables:** `tb_row_starts`, `tb_row_counts`, `tb_end_row` drive cursor
  movement, partial renders and scrolling without rescanning PSRAM.
  `tb_Render`/`tb_RenderRows`/`tb_ScrollRows` fill `tile_buffer` (18 rows ×
  `TB_STRIDE` 40).
- **Settings** (`src/sram.asm`): `SettingsTable` (`tb_nowrap`, `bars_on`,
  `fs_crlf`, `modified`, `file_dir`, `file_name`, `theme`, ...) saved in block
  `$01f0` whenever one changes. New settings go last: `SettingsLoad` still reads
  `SET2` onward. (`theme` there is only `ThemeApply`'s dark flag now: the theme
  itself is after the settings, `THEME_OFFSET`.)
- **Clipboard:** `tb_DeleteRange` grows the gap over a range; `tb_Copy`/`tb_Paste`
  move 256 bytes at a time through `win_buffer`. Selection is `anchor`..`cursor`.
- **Undo** (`undo.c` + `undo.asm`): ring of records (header, text, trailing
  length for walking back) in `$0180-$01ef`; `undo_head`/`undo_top` for redo;
  oldest dropped when full. Typing a word or holding delete/backspace merges
  until the cursor moves; typing/pasting over a selection joins its delete.
  `undo_saved` clears `modified` when undone back to the save point. Not kept
  across power-off.

### Rendering (`src/ui/render.asm`)

Text is drawn as pixels so fonts can be any width. Every cell has its own tile
(360), but the BG addresses 256 at once:

- **Tile blocks:** each row is a 20-tile block. DMG/SGB: blocks 0-5 need `$8000`
  addressing, 9-14 `$8800`, 6-8 and 15-17 work in both; tiles 0-1 are the cursor
  and OSK highlight sprites. GBC: all blocks are `$8800` tiles split over both
  VRAM banks via attributes, giving a 19th block and no mode switches.
- **Layout** (`ui/screen.c`): fills `render_row_blocks`/`_lines`/`_fonts`. Text
  rows ring through the BG map from `ring_top`/`ring_pos`. The filename bar
  (`tile_buffer` row 18, block 8), OSK (blocks 9-13) and status bar (row 19, block
  17) live in the window, stacked from window row 0, so they don't scroll. Bars
  draw fully selected. `render_text_top` is text row 0's screen row. A module's
  `ModGrid` pins its first text rows (`grid_pin`: CSVVIEW's column header) in the
  window too, each with its own block outside the ring, and draws each text row's
  last tiles like the bars (`grid_gutter`, `RenderSelectionMask`).
- **LCDC events:** `RenderStage` builds per-frame `render_events` (LY, tile mode,
  window bit); `RenderLCDInterrupt` fires the line before and writes LCDC in
  HBlank. Tile-mode switches land mid-band of shared blocks to tolerate late
  interrupts. The window is re-enabled below the text and continues from its
  next internal line; without bars WY is the first bottom row instead.
- **Scrolling** rotates the ring one block: the departing block draws the new
  row, SCY moves 8 px, `Layout` re-points the changed map row. SCY/WY/LCDC
  changes apply together at line 144; `EditorDraw` waits for that before drawing.
  DMG scrolls whole rows only.
- **Smooth scrolling (GBC):** one spare ring block takes the incoming row
  off-screen; the line-144 handler then moves SCY 2 px/frame to
  `render_target_scy`. `render_pending` 2 → draw row → 1 → scroll starts. Jumps
  and layout changes move SCY at once.
- **Row cache:** `bkg_buffer`, `row_font` and `block_states` let `RenderRow` skip
  unchanged rows.
- **Drawing:** glyphs are ORed into a 160×8 1bpp bitmap via seven paired
  512-byte right/left shift tables in `EDITOR.DAT`, plus `render_dim` for dim styles and, on GBC, `render_accent`
  (`win_buffer`) for accents. `RenderEncode` builds 2bpp tiles in
  `render_dma_buffer`: ink 3, dim 2, accent 1 on paper 0. DMG inverts selected
  pixels; SGB/GBC highlight them (color 1, accent ink → 3). Uploads: DMG copies
  two bytes per atomic STAT check; GBC uses HDMA (`RenderRowDMA`, finish with
  `RenderWaitDMA` before the next row or map write) or the same CPU loop when
  `render_cpu_copy` is set (game loading, after warm return).
- **GBC palettes:** tiles with accent ink use palettes 1-4, selected tiles 0
  (`RenderSetPalettes`/`RenderWritePalettes`). `block_map_rows` tracks each
  block's map row so accented blocks are rewritten when they move.
  `EditorSetPalettes`: paper, highlight, dim, ink; accents blue (headings), dark
  red (code), purple, brown-orange.
- **Theme** (`src/ui/theme.asm`, ROM0): the theme in use is `THEME_SIZE` bytes of
  the settings block at `THEME_OFFSET` (so the swap file keeps it): 8 GBC palettes
  (colour 0 paper, 1 accent ink, palette 0's also the selection, 2 dim ink, 3 ink),
  a look per style and one for the header and footer (`THEME_BARS`), its name, a
  signature (none: `ThemeApply` writes the built-in light theme). A look is one
  byte: `LOOK_BOLD`, `LOOK_ITALIC`, the ink (`LOOK_DIM` colour 2, `LOOK_ACCENT`
  colour 1, neither 3), the palette (bits 4-6) and `LOOK_CODE` (the 4 px code font
  in a proportional row, unstyled there). `ThemeApply` copies the looks to
  `style_looks` (WRAMX, the renderer's), loads all 8 GBC BG palettes and OBJ
  palette 0 (palette 0's colours: cursor, keyboard highlight), the SGB's palettes 0
  and 1 (`PAL01`), sets `theme` (dark: palette 0's paper darker than its ink) for
  the DMG's shades (`BGP`/`OBP0` `$1B`, `EditorInvertCursor`), and `fs_colors`,
  the SNES's 8 colours in fullscreen (paper, selection, then the comments', text's,
  keywords', strings', numbers' and labels' inks; the SNES's own tables decide
  which style is which class, its bold and fonts). On GBC a tile takes the palette
  of the last char drawn in it with a look that has one (`RenderSetPalettes`), so
  styles sharing a tile share a palette; the header and footer take `THEME_BARS`'s
  palette for every tile, its ink and bold (their widths stay the font's). The
  in-game menu isn't themed.
- **Theme editor** (SETTINGS > THEME, `src/ui/theme.c`, `THEME.MOD`): a page of
  entries, each label in its own look (`ModStyle` widths of 0: the host measures
  them in the look, `ThemeWidth`), and two raw rows of every palette's colours
  (`ModTiles` with `THEME_TILES`: the tiles in the theme's own palettes, so they
  change with them). The host lists `/GBCSYS/THEMES/*.json` at `THEME_LIST_BLOCK`
  and points `module_dir` at the card's root; the module loads the files itself
  (`ModLoad`), edits a copy of the theme and puts it back at each change
  (`ModTheme`: `ThemeApply`, every row drawn again for looks). FILE > SAVE and SAVE
  AS return `THEME_SAVE`/`THEME_SAVE_AS` with the JSON at `THEME_JSON_BLOCK`; the
  host asks for the name (`AskName`), writes the file (`fs_WriteText`) and runs the
  module again. A theme file: `"palettes"` (8 of 4 `[r, g, b]`, 0-31), then a look
  per key (`text` ... `labels`, `header_footer`: `palette`, `ink` 1-3, `bold`,
  `italic`, `font` `"text"` or `"code"`); unknown keys are skipped and missing ones
  keep what the theme had. `make assemble` copies `data/themes` to the card only
  where a file isn't there yet.
- **Selection:** `render_sel` holds each row's selected column range; changed
  rows redraw. DMG shows colors 1/2 inverted, GBC/SGB as blue. OBP1 turns the
  cursor white at a selection start.
- **Menu box:** `render_box_*` (x, width, `BOX_STRIDE` text in `tile_buffer`
  rows 20+, highlight). `RenderBox` clears and draws over covered rows with
  half-row top/bottom borders. `RenderBoxSig` (with `render_box_gen`) limits
  redraws to covered rows. `RenderTextWidth` sizes `Choose` boxes.
- **Cursor:** sprite 0, 1 px wide, x from `RenderCursorX`. Glyphs include a
  trailing 1 px gap, so rows (except the 8 px font) are shifted right 1 px and
  the cursor sits in the gap.

### Fonts and icons

`scripts/fonts.py` ([FONTS.md](FONTS.md) has the image conventions) converts `img/ui_font.png` (8 px mono), `img/fonts/fixed_font.png`
(4 px) and `img/fonts/vwf_font.png`, and derives/converts the heading, bold,
italic and bold-italic fonts (widths in `styled_widths.asm`). Plain text and
markdown use the VWF; C/asm use the 4 px font. OSK rows use the 8 px font; bars
and help the VWF. No font picker yet.

`EDITOR.DAT` holds the styled glyphs, fixed and mono glyphs, SGB border,
help, paired shifts and VWF bold widths; renderers (`RenderStyleGlyph`, `RenderFixedGlyph`) read them through the
window and restore the previous block. Without the file, rendering falls back to
resident VWF glyphs with fixed spacing where needed. Base VWF widths remain
resident; bold widths come from the data file and headings/code use constant
width IDs. Without external data, shifts are computed and bold uses base widths.

Button icons are codes 1-4 (A, B, SELECT, START) and 17-23 (the D-pad's
directions and their combinations) in `ui_font.png`, copied into both the VWF
(9 px advance) and mono font. They keep their four shades: an occupancy glyph
plus two shading masks in `FontVWFIconMasks` (after the VWF's widths),
composited by `RenderIcon` into the ink/dim/accent planes. `ui/icons.h` and the
`<BTN_*>` charmap entries name them; `data_file.py` expands those in help. The
footer clock marker is `$81` (`FOOTER_MARKER`, the SNES kernel's `ALIGN_RIGHT`).

### On-screen keyboard (`src/editor/osk.asm`)

The OSK is the bottom of the **panel** (`src/ui/panel.c`): a module's text fields (FIND.MOD's find and replace
bars, `modules/lib/field.c`) go between the text and it, in the VWF, with the separator line above the first
row. The panel's rows take the blocks of the text rows they cover (`PanelBlocks`, else blocks 9-15), its rows
are tile_buffer rows `tb_rows` on, the fields' first. `panel_state` says who has the pad: the OSK, or (up off its
top row) the fields, where the D-pad moves the cursor and A held selects. Shift shows tile 9 until it's pressed,
then ▲ or ⇪.

Five rows of ten keys in the bottom `tile_buffer` rows: lowercase, one-shot
shift, caps lock and symbols layers; the last row has shift, symbols, menu,
space, undo, redo and return. Sprite 1, behind the BG, highlights the key.
Shift works like a phone keyboard (`PressShift` in `osk.c`): a tap shifts one
key, a second tap within 30 frames locks caps (⇪, mono font code 25), another
tap releases. Layer changes call `EditorDraw` directly, so modal prompts that
only draw after typing (`AskName`) still show them.

### Menus, browser and dialogs

`Choose` draws untitled menu boxes. Every menu is FILE, EDIT, SETTINGS, HELP and CLOSE (RESTART in
the browser). Editor menu: FILE (open, save, save as, new, build, run), EDIT, SETTINGS (line wrap,
full screen, theme, language, clock, keyboard, font, hidden files, sort, resolution on an SGB: `PreferencesMenu`), HELP,
CLOSE. Browser menu: FILE (open, open as, info, rename, delete), EDIT (cut, copy, paste), SETTINGS
(full screen, which only hides the bars and keeps the browser's, theme, language, clock, keyboard,
font, hidden files, sort, resolution), HELP, RESTART (saves the swap, then `$BD06=$10` for a full cartridge reset through the
boot ROM). Select (Tab) opens file info directly; B there goes back to the list. The viewers' (and the info page's) Start is the same
`BrowserMenu` (`MENU_VIEWER`, `MENU_INFO`, `MENU_MAP`): FILE (open as, info; the map's rebuild), EDIT
(copy), CLOSE; the module returns `VIEW_MENU` and runs again where it was (`ShowFileView`).
FONT (saved, `SET7`, `font_tiles` in HRAM) is STANDARD or 8X8 TILES: `TEXT_FONT` gives the mono
font (`FONT_MONO`, 8 px) for documents, code, the browser and help; the lexer and the GB renderer
draw every style in it plainly, 8 px each (no heading, bold, italic or code-span fonts). The SNES
still draws bold and italic mono from the VWF's styled fonts (`StyleFonts`: a frozen frontend
golden depends on it) until it maps character tiles itself. File names are code page 850 (FatFs `FF_CODE_PAGE` 850, `FF_LFN_UNICODE` 0: every Latin-1
letter, one byte each); `charset.c` converts them to and from the UI's Latin-1.
Text is one byte a character too (Latin-1). `fs_Load` decodes a UTF-8 file (every byte of `$80` and up in a
two-byte sequence for U+0080-U+00FF, lead `$C2`/`$C3`: checked while it loads, then read again decoded), and
`fs_Save` encodes characters of `$80` and up as UTF-8, so new files are UTF-8. Any other file (Latin-1, CP437,
UTF-8 beyond U+00FF, a cut sequence) keeps its bytes: `fs_crlf`'s `FS_RAW`, beside `FS_CRLF`. Large documents
keep theirs. The helpers (`Utf8Scan`, `Utf8Decode`, `Utf8Encode`) are ROM0 asm in `src/fatfs/fatfs.asm`.
HIDDEN FILES (saved, `SET8`, `show_hidden` in WRAMX) is HIDE or SHOW: SHOW lists dotfiles and files
with the hidden attribute (`NextEntry`); system files stay out either way.
SORT (saved, `SET9`, `sort_mode` in WRAMX: a `SORT_*` key, `| SORT_DESCENDING`) is NONE (the folder's own
order), NAME, TYPE (a file's extension after its last dot, then its name; none first, folders by name),
CREATED, ACCESSED or MODIFIED; the key in use chosen again reverses it. Folders stay first.
BROWSER.MOD sorts (`Sort`): a 32-byte record per entry at `SORT_BLOCK` (folder or file, the name in capitals
(TYPE: up to 8 of the extension's first) or the FAT date and time, then the folder index, so none tie), Shellsorted into `SORT_ORDER`; descending reads
each kind's half backwards. The host keeps `BrowseContext.sorted` (the key sorted on) while it runs the module
again in the same folder, so a viewer's round trip doesn't sort again; a new folder, a count that changed, or
PASTE, RENAME or DELETE sort again. Folders over `SORT_MAX` (1,792) keep their order.
EDIT > FIND (or a character typed in the list) filters the list by name: BROWSER.MOD clears its filter, sorts the
whole folder into `SORT_ORDER` and returns `BROWSE_FIND` (the character in `view`); the host runs `SEARCH.MOD`
(`modules/search.c`): the find bar (`lib/field.c`, `ModPanel`: the OSK under it without a keyboard; the status bar
in SGB fullscreen, and the host keeps the browser's bars while `module_busy` is 2) and, as it's typed, the rows of
the entries whose names have the text in them, without regard to case, in that order. Enter writes the text at
`SORT_META + FILTER_TEXT` and sets `SORTED_FILTER`; BROWSER.MOD then lists (and sorts) only the matches (`Matches`,
in `Sort`) and shows the filter in the status bar. B in the list, another folder or a new browser drop it; PASTE,
RENAME and DELETE keep it. Start, Menu or Super in the bar is a menu: DIRECTORY (Enter's), RECURSIVE, ALL FILES, CANCEL;
Escape closes the bar. Its footer hint is the pad's or the keyboard's (`ModPanel`'s `PANEL_INPUT_KEYS`).
RECURSIVE and ALL FILES walk the folders under the current one or the root breadth first (`Walk`: `ModList` and
`ModEntry` each folder, a box counting the matches, Start or Escape stops it), keeping the folders to visit and the
matches as paths at `SORT_BLOCK` (BROWSER.MOD's sort records, scratch once `SORT_ORDER` is written), 224 of each;
`Results` lists them, and A sets `path` to a match's folder and `find` to its name: BROWSER.MOD lists that folder
sorted again and starts on it (`fs_List`'s `find` index is a file's too now, after the folders).
The find bars' status bar says `<SELECT>Keyboard <START>Submit` until a result (FIND.MOD's and SEARCH.MOD's: the
editor's `UpdateBars` leaves the status bar to a module while its panel is open). Opening a panel with the pad
(`input_keys` 0) shows the OSK even with a keyboard; Select showing or hiding it makes `ModInput` return
`KEY_LAYOUT`, and the module draws its bars in their new rows.
Hints follow the last input: `input_keys` (HRAM) is 1 when `KBPopEvent` returns a key, 0 when `PadPressed` sees a
press. `FooterCompose`, which every status bar draw goes through, swaps the hints' button icons for the keys
that do the same (A ⏎, Start ≡) or back, and `footer_Tick` composes the status rows again when it changes.
Option menus mark the setting in use: `Choose`'s `count | CHOOSE_RIGHT` (▶, or `CHOOSE_UP`/`CHOOSE_DOWN`
for SORT's ▲ ▼) and a space, the other lines padded with two spaces (the marks are a space wide in the VWF and
draw over the space after them: `scripts/fonts.py`) so the text lines up; KEYBOARD (`modules/keydriver.c`) marks its driver the same way.
RESOLUTION (saved, `SET6`) lists only what works: in the SGB's BIOS mode 160x144 (no takeover at
boot) and 256x224 (takes over now), in fullscreen 256x224, and in a map 512x448 too.

- **Help** (`editor/help.c` sets up the view, `HELP.MOD` draws): context-specific
  text from `data/help/*.txt`, packed as 32-byte rows. `BeginView(1)` keeps the
  header/footer; `ScrollRows` reuses the display ring and reads only the
  incoming record per step.
- **Build, Run** (`editor/build.c`, F7 and F5): `ASM.MOD` assembles the `.asm`
  document to `<name>.gb` beside it; RUN then `LaunchGame`s it. Results show in
  a box (`ShowBox`); errors name the file and line and move the cursor ([ASSEMBLER.md](ASSEMBLER.md)).
- **File menu:** OPEN (same as A), OPEN AS (TEXT, HEX or TILES: `ShowFileView`'s mode
  overrides the extension and NUL checks), INFO, RENAME, DELETE (asks first; `FileDelete`
  removes a file or an empty folder, refuses the open large document's file).
- **Info** (`browser/info.c` reads, `FILEINFO.MOD` draws): FAT dates/times
  (zero shows `--`), size in B/KB/MB. `FileInspect` uses a private `FIL` (an open large document survives):
  text ≤32 KiB gets word and line counts, NULs mean binary; games read only the
  header (`$134-$14F`). It borrows the directory-mark buffer, so the browser
  reloads on exit. A on the page opens the file (`InfoContext.open`).
- **File views** (`browser/viewer.c` opens the file in `save_file`; `ModRead` seeks and
  reads it). A file whose first sector has a NUL opens in `HEXVIEW.MOD`: read only, 8
  bytes a row in hex and characters, in `FONT_FIXED` with `render_text` set so
  `ModStyle` can dim the non-printing bytes. A `.tiles`, `.tile` or `.2bpp` file opens in `TILEVIEW.MOD`,
  whose rows are all raw 2bpp (`ModTiles` → `RenderRawRow`, after `EditorDraw` so the
  row cache keeps them): the tile 8x, 2x and 1x, and a sheet of tiles. In SGB fullscreen the GB's VRAM is the
  transport, so it draws on the SNES's map instead (`ModBackground`, as MAPVIEW does): 256 fixed tiles (a colour
  each for the zoom's pixels, the frame, the 2x and 1x tiles, a 14-row sheet in PSRAM `$0240-$0247`), the
  selected one in an inverted palette; at 512x448 a zoomed pixel is 2x2 cells. A `.gbmap` (a
  Beisbol map from gbmapeditor) opens in `MAPVIEW.MOD` through `ViewMap` (ROM0), with
  `module_dir` set to the map's folder so its file searches start there. The module views a
  cache, `/GBCSYS/CACHE/<the map's path>.cache`: the image `ASM.MOD` and `LINK.MOD` make of a
  wrapper the module writes (`ASM_TEXT`, `ASM_LOOSE`: [ASSEMBLER.md](ASSEMBLER.md)), keyed by
  the map's directory entry. Without a current one it returns `MAP_BUILD`; `ViewMap` runs the
  build with BUILD's progress box, writes the image (`CacheFolders`, page 14, makes the
  folders) and runs the module again, which reports an error or views the map. The view is the
  BG map itself (`ModBackground`, ABI 13): SCX and SCY move a pixel a frame (four with B held)
  and only the column or row coming into view is drawn, from chunks drawn once into PSRAM the
  way `map_loader.asm` draws them. The bars stay over the map (the map's name in the header, the
  chunk and position at the footer's left), or not with the menu's Full screen. While the
  module draws the background, `EditorDraw` draws only the bars (the footer's clock redraws
  through `WaitFrame`, which `ModFrame` calls; text rows would land in the map's tiles), and on
  DMG/SGB the bars move to blocks 0 and 1, `$8000` only, which the map's `$8800` tiles leave
  free (`BackgroundBars`, page 15). On GBC its menu stays over the map: text rows draw into blocks
  9-16 meanwhile (`MapBoxLayout`), the box's tiles, which MAPVIEW points its cells at. In SGB
  fullscreen the map is the SNES's, 256x224 or 512x448 (the MAP commands, [SGB.md](SGB.md)). `ViewMap` keeps little on the stack: it's deep in
  the browser's, under `RunModule`, the loader and FatFs (the cache's path goes through
  `buffer`). The host calls `EditorRedraw` after, and the browser lists its folder again.
- **Rename** (`editor/name.c`, shared with filename prompts): edits the list row
  above the OSK, with its own 64-state undo ring at `$3d55-$3d64`.
- **File clipboard:** session-only, separate from text. Move = FatFs rename; copy
  walks whole trees (hidden and empty folders included), never overwrites, and
  removes an incomplete file on failure. Moves fix up the open document's path.

## SD card and files

```mermaid
flowchart LR
  callers[document.c, browser.c, loader.c] -->|File* stubs| api[fatfs.c: fs_Load / fs_Save / fs_List / fs_ListEntry]
  api --> ff[FatFs] --> glue[disk_read / disk_write] --> sd[sd.asm SPI]
  sd --> regs[$BD00 data, $BD01 control, $BD0A unlock]
  api --> tb[tb_Append / tb_Read / tb_ReadLines]
```

- **Registers** respond after `$A5` → `$BD0A`. The sibling EverDrive disassembly
  is the reference for the stock interface.
- **`sd.asm`:** SD v1/v2/SDHC init and 512-byte sectors. Normal IO is busy-polled
  single-sector; ROM loading streams consecutive clusters with `sd_ReadBlocks`
  ([details](EVERDRIVE.md#rom-transfer-lessons)).
- **FatFs R0.16:** UTF-8 LFN (64 chars), CP437 SFN, `FF_FS_TINY=1`,
  `FF_FS_MINIMIZE=0`, timestamps from the calendar. `clst2sect` shifts instead of
  multiplying.
- **Mounting:** a failed sector IO clears `disk_ready` so FatFs remounts; list,
  load and save retry once after `FR_DISK_ERR`. A swapped card fails its first
  command and is remounted before any write.
- **Load/save:** `tb_Append` drops NULs and CRs (setting `fs_crlf`);
  `tb_ReadLines` restores CRs on save.
- **Listing:** `fs_List` walks directory slots once without decoding names
  (skipping system entries, and hidden and dot ones unless SETTINGS > HIDDEN FILES
  shows them), counting folders/files and marking
  every 16th slot in the 512-byte load buffer (spacing doubles past 128 marks).
  `fs_ListEntry` seeks from the nearest mark; `GetName` decodes LFNs, falling back
  to `get_fileinfo` for non-BMP or high-byte SFNs. `fs_Directory`/`ModDirectory`
  (ABI 21) use the same slot/name decoder for sequential raw iteration: mode 1
  sees hidden/system/dot entries, mode 3 omits them independently of Settings.
  The iterator borrows the browser DIR (invalidating list state), rejects names
  that cannot be represented exactly, and closes before the terminal resumes;
  document and read-only file handles are independent.
- **Browser** (`browser.c`): folders then files, `..` below root. Names aren't
  cached: visible rows are re-read on jumps, one row on scroll (same ring as
  text). Going up reselects the folder by name. Text opens via `LoadDocument`,
  ROMs via `LaunchGame`. `file_dir`/`file_name` are UTF-8, shown as Latin-1.
- **Gearboy:** "EverDrive X SD Card" (`GEARBOY_EVERDRIVE=0` disables).
  `VirtualFat` exposes a host folder (`GEARBOY_SD_DIR`, default home) as FAT32,
  writing changes back; `GEARBOY_SD_IMAGE` uses an image instead.

### Large files, swap and session

Files bigger than the gap buffer edit through a 48 KiB window (`WIN_SIZE`). A
96-entry piece table in page 14 references the file or the PSRAM add buffer.
`Slide` (`window.c`) commits and reloads when the cursor nears an inner edge;
`fs_ScanStep` counts lines in the background. `fs_SaveLarge` writes
`~EDITOR.TMP`, replaces the original and reopens it. The piece table isn't
persisted. Everything that touches the piece table is asm in `fatfs.c`
(`DocMath` has the 32-bit helpers); `tests/run_large_doc.sh` checks it against a
model (random edits, window moves, line scans, LF and CR LF saves). Its scratch
(`DocRel` and others) lives in page 14 itself, so never pass a pointer to it
to FatFs on another page: `f_read`'s count goes on the stack.

`/GBCSYS/EDITOR.SWP` holds small-file text, settings and clipboard. A valid
`TXT3` PSRAM buffer wins over the swap after reset. Large files clear `TXT3` and
stop swap updates, so boot reopens them from SD.

`/GBCSYS/SESSION.DAT`: tag (`$A0` browser, `$A1` editor), 128-byte folder,
65-byte filename. Written on folder change, entering the editor, new and save,
through a private `FIL`. Cached unsaved text is restored only when the session
names the same file; otherwise the file reloads from SD.

## Games

`LaunchGame` (`game/loader.c`) saves the swap, then `FileGameOpen` (backs up the
previous game's save first), chunked `FileGameCopy` with progress, and
`FileGameFinish` (SRAM, RTC, state, cheats, registry, GAM3). `_GameLaunch`
configures the mapper, installs the cart-menu vector and does the stock handoff.
See [EverDrive](EVERDRIVE.md) for formats, launch and transfer constraints, and
[In-game menu](GAME_MENU.md) for capture, restore and warm return.

The clock dialog is `CLOCK.MOD`; `rtc/menu.c` only runs it. Menu box text uses
`BOX_STRIDE` rows. A far call keeps the caller's page, but a page-local string
pointer passed to code on another page reads garbage (the same reason module
strings are marshaled).

## Testing and debugging

- `python3 -m unittest discover -s tests -v`: bank splitting, private names,
  button glyphs. `python3 tests/test_modules.py`: module packer and imports.
- `bash tests/run_*.sh` (prebuilt sibling Gearboy core, temporary SD folders,
  DMG and CGB): browser menus, file ops, info and clock modules; footer clock;
  in-game return; loading; session restore; module loader; BUILD/RUN with the
  assembler (`run_build.sh`, which first runs `tests/test_asm.py`, the PC
  comparison against RGBDS).
- `make -C ../Gearboy/tests everdrive` runs Gearboy's EverDrive component tests.
- `bash tests/run_sgb.sh` checks forced SGB startup, palette/border LCD payloads,
  preservation of VRAM and scroll registers, and every browser/menu pixel against
  its assigned tiles. `run_ingame_return.sh` also covers SGB launch and warm return.
  These require the sibling Gearboy core with `SetForceSGB` support.
- Gearboy over MCP (`--mcp-stdio`/`--mcp-http`, `--headless`) has a per-function
  cycle profiler.
- Renderer/text-buffer changes: compare incremental updates with a full redraw
  (open and cancel a menu), diff saved files byte for byte, `fsck.fat -n` images.

## Conventions

- Terse asm: short `;` comments, routine headers listing register args/results
  (`;de = pos, returns char in a`), `.local` labels, public routine list at the
  top of each module. Each module includes `src/fatpak.inc` first.
- C-visible asm labels start with `_`; their prototypes go in the module's header
  (`text_buffer.h`, `render.h`, `loader.h`).

## Memory headroom and loadable modules

The non-EverDrive normalization/detection paths, register-hole branches, empty
SRAM enable macros, obsolete keyboard typing/demo support and unreferenced
arithmetic helpers have been removed.
VWF bold widths and 3,584 bytes of shift tables now live in `EDITOR.DAT` v5.
The resident VWF glyphs/base widths remain available before SD loading and in
the game menu; rendering computes shifts when external data is unavailable.
Table lookups preserve the selected PSRAM block, including during text reads.

Assets and filename undo moved above ROM loading and snapshot staging so game
progress cannot overwrite live shift tables. The large-document add limit now
stops before this reservation. Keep the OS and data file versions together.
With the keyboard test, clock dialog, file info, help and theme in modules, and
the assembler a two-page module, the map has ~1 KiB free in ROM0, ~3 KiB in
resident bank 1, ~0.7 KiB in page 6 and 6 bytes in WRAM0; the other pages are
95-100% full. See [MODULES.md](MODULES.md).
