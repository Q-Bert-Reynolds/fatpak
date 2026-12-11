# Loadable modules

[Architecture](ARCHITECTURE.md) · [TODO](../TODO.md)

A **module** is a separately linked `.MOD` file; the **module loader** swaps it
into borrowed OS pages for one call and puts those pages back when it returns.
Modules have fixed load addresses and sizes and call OS services through the
module ABI. The term **overlay** is reserved for persistent fixed-code
replacements; see [Modules and overlays](OVERLAYS.md#modules-and-overlays).

Status: the modules pass in Gearboy (DMG and CGB); the C compiler's four (CCA, CCB, CCC, CCERR) are new and untried on hardware. KEYTEST, CLOCK, FILEINFO and
ASM's three-page version work on hardware; HELP, THEME, ASM's four-page version
(ABI 5), HEXVIEW, TILEVIEW, TILETOOL and MAPVIEW haven't been tried there yet.

| Module | ID | ABI | Host | Size |
| --- | --- | --- | --- | --- |
| `KEYTEST.MOD` | 1 | 9 | SETTINGS > DRIVERS > TEST (`keyboard/test.c`) | 1,117 B + 48 B BSS |
| `CLOCK.MOD` | 2 | 9 | SETTINGS > CLOCK (`rtc/menu.c`) | 906 B + 48 B BSS |
| `FILEINFO.MOD` | 3 | 9 | FILE > INFO, Select (`browser/info.c`) | 2,776 B + 91 B BSS |
| `HELP.MOD` | 4 | 9 | HELP, F1 (`editor/help.c`) | 305 B + 49 B BSS |
| `THEME.MOD` | 5 | 9 | SETTINGS > THEME (`ui/theme.c`): the theme editor, a page of looks and palettes; loads `/GBCSYS/THEMES/*.json`, writes their text for the host to save ([ARCHITECTURE.md](ARCHITECTURE.md)) | 6,288 B + 468 B BSS |
| `ASM.MOD` | 6 | 10 | FILE > BUILD, RUN (`editor/build.c`), [ASSEMBLER.md](ASSEMBLER.md) | wide, 5 pages: 7,406 + 7,336 + 7,405 + 7,387 + 7,320 B, 2,649 B BSS |
| `HEXVIEW.MOD` | 7 | 15 | Opening a binary file in the browser (`browser/viewer.c`): 8 bytes a row, 16 in SGB fullscreen (its 64 columns), every text row (`MODULE_STAT_ROWS`), the byte's hex and character both highlighted (`MOD_SPAN`); the mouse's scroll bar (`ModScrollBar`) | 3,240 B + 222 B BSS |
| `TILEVIEW.MOD` | 8 | 13 | Opening a `.tiles`, `.tile` or `.2bpp` file in the browser (`browser/viewer.c`'s `ViewModules`): the tile editor's view, with `TILETOOL.MOD` (`modules/tiles.h`, shared code in `lib/tiles.c`). A file up to 112 KiB read whole into PSRAM `$0220` (`ModLoad`) and edited there (a bigger one viewed through `ModRead`); a pixel cursor on the 8x tile, on into the next tile past its edge, B held a tile at a time; A uses the pencil (held: a stroke), fill or picker, each change an undo step (`$0210`); Select (GB only), Ctrl+Z/Y and the menu's FILE > SAVE return `VIEW_TOOLS` for TILETOOL; state across modules and the menu in `$0208`. SGB fullscreen: on the SNES's map (`ModBackground`, as MAPVIEW's), 256x224 or 512x448 (`ViewContext.hires`) | 6,931 B + 487 B BSS (6 bytes left) |
| `TILETOOL.MOD` | 30 | 22 | Run by `ViewModules` for TILEVIEW's requests and the editor's menu (`ViewContext`'s `request`, `leave`, `redraw`): the tool panel (`lib/tools.c`, icons from `lib/tool_icons.png`) in the OSK's five rows, colours, pencil/fill/picker, undo/redo, flips, rotation, shifts, copy/paste; FILE > SAVE (`ModStream`, 256-byte pieces from PSRAM); leaving with unsaved edits asks SAVE / DISCARD EDITS / KEEP EDITING | 6,321 B + 565 B BSS |
| `LINK.MOD` | 10 | 10 | FILE > BUILD, RUN, after `ASM.MOD`: places its units' sections, patches, header, `build.log`, `build.obj` ([ASSEMBLER.md](ASSEMBLER.md)) | wide, 3 pages: 5,690 + 4,598 + 5,679 B, 2,716 B BSS |
| `MAPVIEW.MOD` | 12 | 13 | Opening a `.gbmap` file in the browser (`browser/viewer.c`'s `ViewMap`): a Beisbol map; v2 (`MAP_BEGIN`, [MAP_EDITOR.md](MAP_EDITOR.md)) through MAPLOAD.MOD and MAPIMG.MOD's image, FILE > SAVE, SAVE AS and REVERT through MAPSAVE.MOD and MAPLOAD.MOD (`MAP_RUN`: the host runs `MapContext.run`'s module next); v1 from a cache `ASM.MOD` and `LINK.MOD` build (`/GBCSYS/CACHE/<path>.cache`), scrolled full screen on the BG map (`ModBackground`) a pixel a frame, four with B held; the bars over it (the name; chunk and position at the footer's left); Start: the host's menu (FILE > REBUILD; SETTINGS > FULL SCREEN, RESOLUTION), over the map on GBC; SGB fullscreen: on the SNES at 256x224, or 512x448 (RESOLUTION); SGB at 160x144: its palettes 0-3 and each cell's (`ModBackground` 8 and 9) | 6,998 B + 418 B BSS (8 bytes left) |
| `PREP.MOD` | 11 | 10 | FILE > BUILD, RUN, before `ASM.MOD`: which units `build.obj` has unchanged, and whether the ROM is up to date; after a build that stopped, the card check (`ASM_CHECK`) | 3,966 B + 211 B BSS |
| `CCA.MOD` | 13 | 14 | FILE > BUILD, RUN on a `.c` file (`build.c`'s `BuildStart`), first: the C compiler's preprocessor ([COMPILER.md](COMPILER.md)); each pass names the next in the context | wide, 4 pages: 6,050 + 5,588 + 3,964 + 6,537 B, 902 B BSS |
| `CCB.MOD` | 14 | 14 | After `CCA.MOD`: parsing | wide, 5 pages: 6,720 + 6,915 + 6,300 + 6,824 + 6,634 B, 201 B BSS |
| `FIND.MOD` | 17 | 18 | EDIT > FIND, REPLACE, Ctrl+F, Ctrl+H, F3, Ctrl+D (`editor/find.c`): the panel's find bar (and replace bar) between the text and the OSK (`ModPanel`, `lib/field.c`: cursor, selection, undo in `NAME_HISTORY_BLOCK`), the bars shown and the OSK too without a keyboard until it closes; the text searched for in the text buffer (`ModSource`) from the cursor, wrapping, without regard to case; Enter selects the next match (X of Y matches), in REPLACE types the replacement over it (`ModType`), in REPLACE ALL (EDIT > REPLACE ALL, `FIND_REPLACE_ALL`) replaces all after asking. Start (Menu, Super): FIND, REPLACE, REPLACE ALL (done at once if its bars are up), CANCEL; Escape closes the bars. The footer's hint is the pad's or, after a key, the keyboard's (`PANEL_INPUT_KEYS`). In SGB fullscreen the bar is edited in the status bar. The last texts at `FIND_BLOCK` | 6,678 B + 702 B BSS |
| `SEARCH.MOD` | 20 | 18 | The file browser's EDIT > FIND (`modules/search.c`, run by `browser/browser.c`'s `Browse` for `BROWSE_FIND`): the find bar (`lib/field.c`, `ModPanel`) under the list, which it filters as the text is typed (names with it in them, any case, in `SORT_ORDER`'s order); Enter keeps it as BROWSER.MOD's filter (`SORT_META + FILTER_TEXT`, `SORTED_FILTER`); Escape closes the bar; Start (Menu, Super): DIRECTORY (the same), RECURSIVE, ALL FILES (`Walk`: matches under this folder or the root, listed with their paths; A takes the browser there through `find`), CANCEL. `module_busy` is 2 while it runs, as for the browser | 6,796 B + 448 B BSS |
| `CSVVIEW.MOD` | 21 | 19 | Opening a `.csv` in the browser (`browser/viewer.c`, OPEN AS > SHEET), read only ([SPREADSHEET.md](SPREADSHEET.md)): the file read whole into PSRAM `$0200` (`ModLoad`, up to 128 KiB; a bigger one through `ModRead`), each record's start indexed after it (`ScanTo`, in asm), kept across the menu in `ViewContext`; the column header put in the window and the row numbers' tiles drawn like the bars (`ModGrid`), 11-character cells in the 4 px font, the active cell's text in a field row (`ModPanel`'s `PANEL_VIEW`); D-pad, B held a page, A held (or Shift) a range (`ModSelect`'s `MOD_KEEP`), the footer's address | 5,691 B + 357 B BSS |
| `ANIMVIEW.MOD` | 22 | 19 | Opening a `.gbms` in the browser (`browser/viewer.c`), read only: the viewing half of the animation editor ([ANIMATION.md](ANIMATION.md#viewer)). The file read whole into PSRAM `$0200` (`ModLoad`), each global label's `DB` bytes its record (v1), the sprite tiles from `img/maps/<name>_sprites.tiles`, `img/<name>_sprites.tiles` or `img/<name>_fx.tiles`; a list of the animations, then the selected one composed in software into raw tile rows (`ModTiles`), 4x, 2x or 1x over a checkerboard, only the rows a changed part touches drawn again (the checkerboard and the merge in asm); A plays/pauses, Left/Right a frame, Up/Down the animation, B the list; its state kept in PSRAM `$0250` across the menu. Not in SGB fullscreen yet (`ModTiles` is the GB's) | 6,442 B + 770 B BSS |
| `TMAPVIEW.MOD` | 23 | 19 | Opening a `.tilemap` in the browser (`browser/viewer.c`'s `ViewModules`; its path from `ViewerPath`, a table on page 7: bank 1 had no room for another literal): the tilemap editor's view, with `TMAPTOOL.MOD` (`modules/lib/tmap.h`, shared code in `lib/tmap.c`), Beisbol's `img2rgbds.py` images. The size (`DEF _<NAME>_ROWS`/`_COLUMNS`), the tiles (`Tiles: INCBIN`, its file name from the tilemap's folder) and GBC colours (`_<Name>Colors`, two `RGB` middle colours a palette around Beisbol's white and black; `_<Name>PaletteMap`) from `<name>.asm`, else a folder's set's `<folder>.asm` (`demo_`/`home_`/`away_` dropped; the host passes the folder in `ViewContext.dir`). `_2x` images' quarters doubled. The BG map itself (`ModBackground`), tiles at their numbers (GBC: 0-127 in VRAM bank 1), centred, or gliding after the cursor sprite (`oam_buffer`'s `MODULE_SPRITE`, B held four cells); A uses the pencil (held: a stroke), fill or picker, each change an undo step (a copy of the map, `$0230`); Select, Ctrl+Z/Y and FILE > SAVE return `VIEW_TOOLS` for TMAPTOOL; state across modules and the menu in `$0224`. SGB fullscreen views only, through the SNES's map, rows as they come into view, the d-pad scrolling. Reports an `.asm` without a size (SGB borders), over 32x32, or no `.tiles` | 6,659 B + 381 B BSS (384 bytes left) |
| `TMAPTOOL.MOD` | 31 | 22 | Run by `ViewModules` for TMAPVIEW's requests and the editor's menu (as TILETOOL): the tool panel in the map's bottom five rows (`ModBackground` mode 5: the `$9C00` map from line 96 with the `$8000` tiles 42-127, GBC bank 1; the view snapped to whole cells), a page of ten tiles (twice their size, GBC in the cursor's cell's palette), pencil/fill/picker, undo/redo, previous/next page, replace all; FILE > SAVE and leaving with unsaved edits (`lib/edit.c`, shared with TILETOOL) | 6,066 B + 609 B BSS |
| `MAPLOAD.MOD` | 32 | 14 | Run by `ViewMap` for MAPVIEW.MOD (`MAP_LOAD`: a v2 map opened, REVERT): the map read whole (`ModLoad`) into the editor's document in PSRAM (`modules/lib/mapdoc.h`): a 32-byte record a line, strings kept once (`lib/mapread.c`), unknown lines kept verbatim (their chunk read only); its directory entry for SAVE's check. A line over 255 characters, over 2,048 lines or 32 KiB of strings: a box with the line, the view closed. Then MAPIMG.MOD | 3,962 B + 375 B BSS |
| `MAPIMG.MOD` | 34 | 14 | Run after MAPLOAD.MOD and for FILE > REBUILD (`MAP_IMAGE`): the image MAPVIEW.MOD draws, from the records in two passes (the layout, then the bytes), as ASM.MOD would build it (`ASM_LOOSE`), `map_stamps.gbstamp` after the map; the key's tileset from `MAP_BEGIN` | 6,602 B + 473 B BSS |
| `MAPSAVE.MOD` | 33 | 22 | Run for FILE > SAVE and SAVE AS (`MAP_SAVER`): the document as text (the editor's layout; kept lines verbatim; the file's line ends), `MAP_REVISION` raised, through `<name>.tmp` (`ModStream` in the host's scratch), the old file `<name>.bak`; refuses when the map changed on the card; failed or short writes leave the map | 3,453 B + 160 B BSS |
| `NAME.MOD` | 19 | 16 | `AskName` (`editor/name.c`): SAVE AS's and the theme's name in the header, RENAME's on the browser's row (`src/editor/ask_name.h`'s context: the host converts the name to Latin-1 and back, and writes the status bar's folder); Ctrl+Z/Y undo its changes (`NAME_HISTORY_BLOCK`). Moved out of page 4 for multiple selections | 1,228 B + 67 B BSS |
| `BROWSER.MOD` | 18 | 17 | The file browser's list (`browser/browser.c`'s `Browse`, at boot and FILE > OPEN; `src/browser/browse.h`): it asks the host for whatever runs another module or needs page 13 (opening, viewers, the menu, INFO, help, renaming) and runs again in the same place. The OS can't browse without it on the card. While it runs `module_busy` is 2: mouse clicks are the browser's, fullscreen shows no BUSY, the SGB log flushes. SETTINGS > SORT is sorted here (`Sort`: records at `SORT_BLOCK`, kept between runs in the same folder) | 7,054 B + 327 B BSS |
| `CCC.MOD` | 15 | 14 | After `CCB.MOD`: code generation; fills in the `AsmContext` for `ASM.MOD` (`ASM_TEXT`) | wide, 3 pages: 6,454 + 7,283 + 7,087 B, 147 B BSS |
| `CCERR.MOD` | 16 | 9 | After a C pass stops on an error: the box's text (file, line, `C ERROR <n>`, name) and the cursor's place | 1,103 B + 48 B BSS |
| `TERMINAL.MOD` | 24 | 26 | Browser Select/Tab opens the console; prompt, input selection and shared clipboard, cwd/history and menu, terminal OSK actions and complete session scrollback. Enter saves and yields to the host parser ([TERMINAL.md](TERMINAL.md)) | 6,353 B + 737 B BSS |
| `TERMREAD.MOD` | 25 | 26 | Host-dispatched read-only terminal commands: raw paged `ls -a/-l`, legacy metadata reads, streaming `cat`/`more`, ten-line `head`, `hexdump`, and registered module discovery. Uses `ModRead` on the host's read-only handle; shares only the console's reserved PSRAM state, returns before another module runs | 6,511 B + 751 B BSS |
| `TERMEDIT.MOD` | 26 | 26 | Host-dispatched command/path completion, shared-prefix expansion and paged candidates; checked forty-byte input replacement with filename escaping | 6,484 B + 835 B BSS |
| `TERMCMD.MOD` | 27 | 26 | Host-dispatched bounded parser, `ls` options, strict paths, builtins and checked `mkdir/rmdir`, single-file `cp/rm/touch` and file/directory `mv` requests; host writes between invocations, then returns errors for reporting | 6,724 B + 685 B BSS |
| `TERMTOOL.MOD` | 28 | 26 | Host-dispatched adapters for `edit/open/run/stat/find/grep`: validate paths, seed existing search fields, and return before the host enters an editor/viewer/application/info/search; persists and recalls bounded command history on its second page; prepares versioned `build` requests and reports host results and consumes bounded stdout/stderr chunks; its third page handles file sinks, append and replacement/rollback transactions; fourth page prepares and resumes standalone ASM/LINK commands | wide, 4 pages: 7,010 + 3,851 + 7,268 + 7,156 B, 2,974 B BSS |
| `GIT.MOD` | 29 | 26 | The terminal's `git` command (notes/GIT.md): `init`, `config`, `hash-object`, `cat-file`, on its own `ModStream` handles with the mkdir/unlink/rename operations; Git's formats, SHA-1 (SM83) and the object writer on page 2; loose-object reading and the inflater on page 3 | wide, 3 pages: 7,354 + 4,278 + 4,274 B, 2,824 B BSS |

## Rules

- One module at a time, synchronous, on the OS stack. `module_busy` rejects
  nesting (`FR_LOCKED`).
- Borrows **page 13** (`$A000-$BCFF`, 7,424 bytes) for code, constants and BSS.
  Nothing in page 13 may run meanwhile: SGB setup, keyword tables and
  `KeywordLookup` (so nothing may re-lex text: no `Render`/`ShowMessage`),
  `f_stat`/`f_unlink`/`f_mkdir`/`f_rename`, `fs_Rename`, `fs_Copy`,
  `fs_CloseLarge`, cheat and snapshot-path helpers. `check_module_abi.py`
  enforces this for every ABI entry and interrupt handler.
- No relocation, callbacks, initialized writable globals (`_GSINIT` is rejected),
  SDCC arithmetic helpers, or host pointers into module memory after return.
- **Wide modules** (`MODULE_FORMAT_WIDE`, `"sources2"` in `modules.json`) also
  borrow **page 12** (`MODULE_PAGE2`), with `"sources3"` **page 5** too
  (`MODULE_PAGE3`), with `"sources4"` **page 4** (`MODULE_PAGE4`), with
  `"sources5"` **page 15** (`MODULE_PAGE5`, the keyboard handlers), and keep
  their BSS in the editor's WRAMX
  buffers (`MODULE_BSS`, `$D000`, 3,072 bytes: `tile_buffer` to the lexer
  state), saved to PSRAM meanwhile. Calls between pages go through
  `ModFar` thunks that `module_build.py` generates (a resident far call, like
  `bank_split.py`'s; each page has its own thunks); a pointer from one page into
  another's code or constants is rejected at build time, because that page isn't
  mapped when it would be read. Nothing in pages 12, 5 or 4 may run meanwhile
  either (page 12: `BeginView`, `NameChar`, `ShowGameProgress`, `fs_GameCopy`, the
  game RTC and registry; page 5: most of the editor, browser and `JoinPath`; page
  4: snapshots, `HandleFileKey`; page 15: `ProcessKeyCodes` and the PS/2
  handlers), and nothing may draw, since `tile_buffer` is the
  module's BSS: the checker keeps the entries a wide module uses
  (`build/modules/wide.txt`) out of all five pages. No other page can be
  borrowed: 6-11 and 14 hold FatFs or its callers.
  One audited exception: FatFs reaches `get_fattime` (page 12) only when creating
  or writing a file, and `ModFile` and `ModLoad` only read, so the wide walk doesn't follow it.
- Host pattern: show a busy box, set `module_context` if the module needs input,
  `RUN_MODULE(NAME)`, and on a nonzero result `ShowModuleError`. The module hides
  or replaces the box when it draws. The host restores layout and flags after,
  and does anything that needs page 13 (THEME's host lists and saves theme files,
  and saves the swap file when `module_status` says the theme changed).
- **Text goes through the language pipeline**: every string a module shows (menu
  items, box text, header text, errors) is a row in `data/strings/strings.csv`
  read with `ModString`, never a literal in the module ([LANGUAGES.md](LANGUAGES.md)).

## Controls

Every module with its own screen (a viewer, an editor, a tool) uses the same
buttons, so a user who knows one knows them all. The text editor is the model.

| Button | Does |
| --- | --- |
| Start | Opens the menu: always FILE, EDIT, SETTINGS, HELP and CLOSE (RESTART in the browser); Start or B closes it again, so the menu has no "back" item. The viewers (HEXVIEW, TILEVIEW, MAPVIEW, FILEINFO) don't draw it: they return `VIEW_MENU` (`modules/view.h`), keeping where they are in their context, the host shows its menu (`BrowserMenu`'s viewer modes: FILE is OPEN AS and INFO, the map's REBUILD too, the tile editor's SAVE (`MENU_EDITOR`; leaving it with unsaved edits asks first); EDIT is COPY, to the browser's file clipboard) and runs them again to go on. A map stays under the menu's boxes on GBC (the host points the box's cells at its rows: `BoxCells`) and in SGB fullscreen; HELP, INFO and a setting's own screen take it down. Help leaves on Start or B. A keyboard's Escape is Start everywhere (`MenuKey` turns it into `KEY_MENU`; a loop that reads the pad itself checks `ModEvent` for `KEY_ESCAPE`), except in the find bars (`ModInput`'s raw `KEY_ESCAPE` closes them). The Menu and Super keys are `KEY_MENU` too. |
| Select | Opens or closes the module's tool overlay: the OSK for text, the tool panel in an image editor (`modules/lib/tools.c`: the OSK's rows, two rows of 16x16 buttons, the highlighted one named in the footer; the tile editor's now, the tilemap editor's next), map tools in the map editor. |
| B (held) | Speeds up navigation: the arrows move by a page, or to the start or end, the way B turns them into Page Up/Down and Home/End in the text editor. In a smooth-scrolling view it's the run button. |
| A | Selects: starts and ends an area selection, or picks the thing under the cursor. |
| B (tapped) | Backs out of the menu or overlay. It never leaves the module: only the menu's close item does. |

While the tool overlay is open, A and B belong to the tool. Draw the header and
footer (with the clock) like the host does, unless the user picked full screen.

## Single sources

| What | Where | Read by |
| --- | --- | --- |
| Page, PSRAM blocks, ABI version, table address/slots, header offsets, error codes | `src/constants.asm` | asm, C (`constants.h`), Python (`utils.constants()`) |
| ABI entries, in table order, with the ABI version that added each | `modules/abi.json` | `module_build.py`, `check_module_abi.py` |
| Module names, IDs, sources (`sources2` makes a wide module), `allocs` (SDCC's `--max-allocs-per-node`: smaller, slower to build) | `modules/modules.json` | `module_build.py` → `build/modules/modules.h` |
| Second page, BSS region, source chunk | `src/constants.asm` (`MODULE_PAGE2`, `MODULE_BSS*`, `MODULE_SOURCE_CHUNK`) | asm, C, Python, `src/wram.asm` asserts the region |
| Joypad bits | `src/pad.h` | host (`input.h`) and modules (`sdk.h`) |
| Row names `HEADER_LINE`, `STATUS_LINE` | `src/constants.asm` | host and modules |

## Pieces

| File | Role |
| --- | --- |
| `module_build.py` | `--headers`: `build/modules/{sdk.h,modules.h,imports.inc,table.inc}`, rewritten only when changed. Default: also builds every module into `bin/MODULES/<NAME>.MOD`, recompiling only the sources whose files (or SDCC command) changed (each `*.raw.asm`'s `.dep`) |
| `check_module_abi.py` | Walks the ABI entries' and interrupt handlers' call graphs (C from SDCC output and `.banks`, asm from an audited allowlist); fails on page 13, an unaudited asm routine, or `runtime.c` leaving FIXED/ROM0 |
| `modules/lib/text.c` | `PutText`, `PutNumber` (32-bit, by subtraction), `Str` |
| `modules/lib/digits.c` | `PutNumber2`, `PutHex`: only the modules that use them link it (`modules.json`) |
| `modules/info.h` | `InfoContext`, shared by FILEINFO and its host (uses FatPak's `FileEntry`/`FileDetails`) |
| `src/modules/runtime.c` | `RunModule`, `ShowModuleError`, `ModuleAPI*` wrappers, marshaling (all FIXED) |
| `src/modules/runtime.asm` | PSRAM asserts, `ModuleSwap` (either page), `ModuleSwapRAM` (the WRAMX region), `ModuleCompare`, `ModuleSum`, `ModuleCRC` (overlays), `ModuleEnter`, `ModuleAPIFar`, the table |
| `src/fatfs/fatfs.c` | `fs_LoadModule`: validate and stage (FIXED) |

The Makefile gives the generated headers a real rule (C recompiles only when
their content changes); `make modules` always rebuilds the `.MOD` files.
`make assemble` builds modules first, runs the checker after linking, and copies
`*.MOD` to a mounted card.

### Build

Each source compiles with the main build's SDCC flags, but with
`modules/peephole_jr.def` appended to `peephole.def`: every `jp` SDCC thinks is in
range becomes `jr` (about 3% smaller). SDCC misjudges a few (it doesn't count the
thunks), so `link()` turns each `jr` that rgbasm or rgblink rejects back into `jp`
and tries again. `module_build.py` keeps only `_CODE` (ROMX) and `_DATA` (WRAM0)
fragments, rejects other sections, symbols defined twice across a module's
sources, and any `_`-symbol not defined locally or in the SDK. It emits one
`LOAD` block at `$A000` in page 13: code and literals, `ModulePayloadEnd`, BSS,
`ModuleEnd` (asserted ≤ `$BD00`). Imports are `DEF _ModX EQU $7Fxx` from
`imports.inc`, never `GBCOS.sym`. The header's ABI is the newest version among
the entries the module actually references, so a module that sticks to older
entries runs on older hosts.

A wide module gets a `LOAD` block for page 12 from its `sources2` (and page 5
from `sources3`, page 4 from `sources4`, page 15 from `sources5`), a
`WRAMX[$D000]` section for every source's BSS, and `_X__far` thunks (`call
_ModFar`, `DB page`, `DW _X`; `__far2` to `__far5` in the later pages) appended to
whichever page calls `_X` in another; `call`/`jp` lines are rewritten to them and any other cross-page symbol
reference fails the build. `ModuleMain` must be in the first page. A target with no stack
arguments (no `jp hl` in its body: SDCC's callee pops stack arguments with `pop hl`, `add sp`,
`jp hl`; `fast_targets`) gets `DB page + $80`, and `ModFar` then keeps the caller's page on the
CPU stack around a plain call instead of `FarCallInline`'s frame: ~310 cycles instead of ~850.
That matters for ASM.MOD, whose lexer helpers sit on another page than their callers (~30,000
calls in a small BUILD, 2026-11-22).

### File format

32-byte little-endian header (offsets are `MODULE_H_*`), then the payload:

| Offset | Size | Field |
| --- | --- | --- |
| 0 | 4 | `FPKM` |
| 4 | 1 | Format (1) |
| 5 | 1 | ABI the module needs (1 to host's `MODULE_ABI`, else `MODULE_ERR_ABI`) |
| 6 | 1 | Module ID (must match the caller's) |
| 7 | 1 | Page (13) |
| 8 | 2 | Load address (`$A000`) |
| 10 | 2 | Entry offset (< length) |
| 12 | 2 | Payload length (1-`$1D00`; file size must equal 32 + length) |
| 14 | 2 | BSS offset (≥ length) |
| 16 | 2 | BSS size (BSS end ≤ `$1D00`) |
| 18 | 2 | Fletcher-16 with 8-bit sums of the payload (`module_sum`, `ModuleSum`: s1 += byte, s2 += s1 from `$FF`, `$FF`; wide: every page's bytes in order). A CRC-16 until 2026-11-22: 7% of a small C BUILD |
| 20 | 1 | Wide: second page (12); otherwise zero |
| 21 | 2 | Wide: second page's payload length, which follows the first in the file |
| 23 | 1 | Wide with three pages: third page (5); otherwise zero |
| 24 | 2 | Its payload length, after the second's; zero without a third page |
| 26 | 1 | Wide with four pages: fourth page (4); otherwise zero |
| 27 | 2 | Its payload length, after the third's |
| 29 | 1 | Wide with five pages: fifth page (15); otherwise zero |
| 30 | 2 | Its payload length, after the fourth's |

The extra pages are 3-byte records (page, length) from offset 20, used in order:
a record after an unused one must be zero.

Format 2 (`MODULE_FORMAT_WIDE`) uses those fields; its BSS offset is 0 and its
BSS size counts WRAMX bytes (≤ `MODULE_BSS_SIZE`).

### PSRAM

| Blocks | Use |
| --- | --- |
| `$3d00-$3d54` | `EDITOR.DAT` v5 |
| `$3d55-$3d64` | Filename undo history |
| `$3d80-$3d8e` | `MODULE_STAGE`: staged page (14 sectors + 256 bytes, zero past payload) |
| `$3d90-$3d9e` | `MODULE_BACKUP`: the OS page |
| `$3da0-$3dae`, `$3db0-$3dbe` | `MODULE_STAGE2`, `MODULE_BACKUP2`: the same for page 12 (wide modules) |
| `$3dc0-$3dce`, `$3dd0-$3dde` | `MODULE_STAGE3`, `MODULE_BACKUP3`: the same for page 5 |
| `$3de0-$3dee`, `$3df0-$3dfe` | `MODULE_STAGE4`, `MODULE_BACKUP4`: the same for page 4 |
| `$3cc0-$3cce`, `$3cd0-$3cde` | `MODULE_STAGE5`, `MODULE_BACKUP5`: the same for page 15, below `DATA_BLOCK` past the snapshot staging (`$3c00-$3ca3`); `ModuleSwap` reads each page's blocks from `ModuleStages` |
| `$3d68-$3d6d` | `MODULE_BSS_BACKUP`: the editor's WRAMX buffers while a wide module runs |
| `$3d6e` | `MODULE_FAIL_BLOCK`: a failed restore, shown after the restart |

Nothing of ours goes at `$3e00` or above except the stock-compatible game metadata
and snapshot: with the buffer backup at `$3e00-$3e05` (2026-11-12) the cart froze
or drew garbage while assembling on hardware, though Gearboy was fine. What the
cart keeps at `$3e00-$3e2e` is unknown; `runtime.asm` asserts we stay below it.

`runtime.asm` asserts these stay clear of the large-file add buffer, snapshot
staging (`$3c00-$3ca3`) and game metadata (`$3e2f`), and that the table fits
below `$8000`. Copies never touch the final sector's upper 256 bytes.

### Call sequence (`RunModule`)

`module_frames` (`ModStat`'s clock, and BUILD's box) starts at 0 for every module but
`ASM.MOD` and `LINK.MOD`, whose time goes on from the build's first (`PREP.MOD`).

1. `fs_LoadModule` opens the file with a private `FIL` (an open large document is
   untouched), validates the header, reads 512 bytes at a time into `buffer`
   and zero-pads to the full page, copies to PSRAM staging, then checks the
   staged payload with `ModuleSum` (assembly, ~44 cycles/byte). The checksum
   covers what will be installed, including corruption during staging writes;
   a mismatch rejects the module before any OS page is replaced. Window block
   and `$BD06` are restored on every exit.
2. `ModuleSwap(0)` backs up page 13, `ModuleSwap(1)` installs staging. Every
   block is compared after it's copied (`ModuleCompare`, ~32 cycles/byte). Both
   wait for HDMA, allow only STAT during the copy, and restore IE/IF,
   `loaded_bank`, `$BD06` and the window block.
3. `ModuleEnter` maps page 13 and calls `module_entry` with `de` =
   `module_context`. The module's result goes to `module_status`. ABI calls go
   through `jp` stubs at `$7F00` to FIXED wrappers; far calls from there return
   to page 13.
4. `HideBox`, then `ModuleSwap(2)` restores the page. If the backup or install
   doesn't read back, the module never runs and the page is restored; if the
   restore doesn't read back, stop on the resident panic screen. The window block
   is put back to what it was before the call.

Every block copy is made up to 8 times before it counts as failed (`module_retries`
counts the extra ones; `ModStat`); a copy that fails while `ModProgress` draws
stops the module (`ModuleAbort`, `MODULE_ERR_COPY`, COPY FAILED op:block) instead
of restarting; the first failure's
operation and block go to `module_fail` (operations: 0-2 page 13, 4-6 page 12,
8-10 page 5, 12-14 page 4, 16-18 page 15, 32/34 the WRAMX buffers' save/restore, 36/38
the module's BSS held for `ModProgress`). A restore
that still fails writes `MF`, operation, block to PSRAM block `MODULE_FAIL_BLOCK`
(`$3d6e`), then stops on a resident `MODULE hh:hh` screen (operation and block
in hexadecimal). It draws directly from the resident font without editor buffers
or borrowed pages; reset is required. A module reaching RST `$38` shows
`MODULE FE:00` instead of silently restarting the OS. Either way `ModulePanic` (its
`PanicRecord`, resident bank 1) leaves a record at `MODULE_FAIL_BLOCK` in PSRAM, which a reset
keeps: `MF`, the code, the module's ID (`module_id`, set by `RunModule`), the page mapped at
`$A000`, SP and the stack's top 16 bytes. The next boot (`ShowModuleRestart`, then `CrashLog` in
`src/fatfs/fatfs.c`) appends it to **`/GBCSYS/CRASH.LOG`** as a line of hex and shows CRASH LOGGED
op:block (RESTORE FAILED for a copy failure). `python3 scripts/crash_log.py [file]` (default: the
mounted card's) names each word from `bin/GBCOS.sym` and the module's `module.sym`: a crash's
first word is the address after its `RST $38`, the rest show the calls under it (2026-11-23). Page and buffer copies have failed on hardware since the
third page was added (2026-11-11): BUILD restarted the device, larger sources
gave MODULE LOAD FAILED. Some copies read back wrong once and right the next
time. Gearboy does not reproduce the spontaneous hardware failures; the tests
inject permanent failures to exercise recovery and the resident error screen.

`RunModule` backs up and installs page by page: `ModuleSwap(n << 2)` and
`(n << 2 | 1)` for page n (0 is page 13, then 12, 5, 4, 15), then for a wide module
`ModuleSwapRAM(0)`, which saves the WRAMX region to PSRAM and zeroes it; after the
run `ModuleSwapRAM(2)` and `ModuleSwap(n << 2 | 2)` from the last page down put
them back, page 13 after `HideBox`. Each step that fails to read back restores only what was
installed so far. `ModuleAPISource` selects the text buffer's PSRAM high block
around `tb_Read`, since the module may have moved the window.

| Result | `ShowModuleError` |
| --- | --- |
| `FR_NO_FILE`, `FR_NO_PATH` | MODULE MISSING |
| `FR_INVALID_OBJECT` (any header, size or checksum problem) | MODULE DAMAGED |
| `MODULE_ERR_ABI` | MODULE NEEDS NEWER OS |
| `MODULE_ERR_VERIFY` | MODULE LOAD FAILED op:block (the first copy that never read back) |
| other FRESULT | `ShowError` (NO SD CARD, SD ERROR n, ...) |

### ABI

The table at `MODULE_TABLE` (`$7F00`, bank 1) reserves `MODULE_SLOTS` (51)
entries, all assigned as of ABI 22. The host is ABI 26 for the private
command/output/session layout. Entries are append-only; changing one's
meaning needs a new entry. A manifest `min_abi` can raise the requirement above
SDK imports when a module relies on a changed private host context. The five
terminal modules require ABI 26 together for the command/output records, saved
output state and host redirection transactions. ABI 24 extends the command context with a bounded output descriptor and saves
partial output lines across reloads. This version changes private contexts without adding an SDK
jump-table entry; the latest service entry remains ABI 22. ABI 25 adds logical
file sinks and host rename/unlink phases for build redirection; TERMTOOL now uses
three pages and keeps closed-file transaction state in PSRAM. ABI 26 adds a
fourth TERMTOOL page for saved-source standalone assembly and an approved host
ASM/LINK phase service; no SDK slot is added.
Directory writes additionally require the host's `TERMINAL_WRITES` capability
bit; only then may `TERMCMD` read the appended document-folder context pointer.
Single-file copies additionally require `TERMINAL_COPY_HOST` before accessing
the appended host destination-buffer pointer. `mv/rm/touch` require
`TERMINAL_FILES_HOST`, which also advertises the appended document-filename
pointer; active documents and occupied directories remain protected.
`TERMINAL_TOOLS_HOST` advertises the editor/browser/application
adapters. The host runs them between module invocations. Install the terminal
modules together with an ABI 26 or newer host.
The directory stub uses `FAR_THUNK`, which preserves stack arguments; the legacy
`BANKED_C` wrapper pushes onto that stack and is limited to register arguments.

| Entry | ABI | Does |
| --- | --- | --- |
| `ModVersion` | 1 | Host ABI version |
| `ModRow(row, text)` | 1 | Draws a text row from column 0 (last row as footer, with clock) |
| `ModFrame` | 1 | `EditorDraw`, `WaitFrame`, new pad presses (`PADF_*`) |
| `ModEvent` | 1 | `KBPopEvent` |
| `ModListen` | 1 | `KBListen` |
| `ModKeyboard(state)` | 1 | Keyboard type, ring write index, byte and error counters |
| `ModScan(index)` | 1 | Scan code (low) and error bits (high) from the ring |
| `ModBox(text)` / `ModHideBox` | 1 | Busy box (≤19 chars) |
| `ModClock(clock)` | 1 | `ClockRead` via a host copy |
| `ModText(row, col, text)` | 2 | `DrawRow` on text rows; row `MOD_HEADER` or `MOD_STATUS` ($FE, $FF) for the bars (was `TB_ROWS` and `TB_ROWS + 1`, which a 256x224 list row can be) |
| `ModKey` | 2 | `EditorDraw`, then `MenuKey` (`KEY_*`, 0 for none) |
| `ModMenu(lines, count, selected)` | 2 | Menu box from `count` lines of `BOX_STRIDE` chars (≤11), `selected` 0-based or `0xFF` |
| `ModClockSet(clock)` | 2 | `ClockWrite` via a host copy; 0 = set |
| `ModData(offset, dest, length)` | 3 | Copies `EDITOR.DAT` bytes (offset from its first block) through the window; 1 if not loaded or out of range |
| `ModScroll(down)` | 3 | `ScrollRows`: rotate the text rows one row, keeping drawn rows |
| `ModDraw` | 3 | `EditorDraw` |
| `ModTheme(redraw)` | 3 | `ThemeApply`: the theme in the settings block (`THEME_OFFSET`, which THEME.MOD edits) on screen; `redraw`: its looks changed, `EditorRedraw`. Returns `theme` (1: dark) |
| `ModSource(pos, dest)` | 4 | Up to `MODULE_SOURCE_CHUNK` (128) bytes of the text buffer from `pos`; returns the count, 0 past the end |
| `ModFar` | 4 | Not called from C: the resident far call behind a wide module's thunks (`FarCallInline`, or a plain call when the page byte has `$80`) |
| `ModFile(path, block)` | 5 | Reads a whole file (< 64 KiB) into PSRAM from `block`: the path is tried from the open document's folder (`module_dir` instead while a host sets it: the browser's `ViewMap` gives the map's), then from each folder above it, then its base name in the document's folder (the folder level that worked last is tried first, reset per module run). Returns the length, 0 if unreadable, `$FFFF` if too big |
| `ModRead(offset, dest, length)` | 6 | Up to `MODULE_SOURCE_CHUNK` bytes from `offset` of the file the host opened with `FileViewOpen` (in `save_file`); returns the count, 0 past the end. Reads through `buffer`, so the browser lists its folder again after. `ModFile` and `ModLoad` open and close `save_file` too, so read the host's file before them (MAPVIEW reads the map first) |
| `ModStyle(row, styles)` | 6 | `screen_stride` `tile_attrs` bytes (`STYLE_* << 4` \| width) for a text row; the host sets `render_text` and the font so the rows draw styled. A width of 0 is the char's in its style's look (`ThemeWidth`: bold, the code font), so `ModText` the row first |
| `ModSelect(row, first, end)` | 6 | Highlights columns `first` to `end` (exclusive) of one text row (`0xFF`: none), clearing the other text rows and any span; `row \| MOD_SPAN`: that row's second highlight (`render_spans`' first, drawn as the editor's kept selections everywhere, SGB fullscreen included), after its `ModSelect`; `row \| MOD_KEEP`: that row's highlight alone, the other rows' kept (CSVVIEW's ranges) |
| `ModTiles(row, tiles)` | 6 | `EditorDraw`, then `RenderRawRow`: `TB_COLS` 2bpp tiles (320 bytes) sent as they are to a text row's block, which keeps them until the row's text, selection or a box over it changes. GBC: BG palette 7 (four greys), or with `row | THEME_TILES` the `TB_COLS` palette numbers after the tiles (the theme's palettes, THEME.MOD's swatches); DMG/SGB dark mode inverts them so they keep their shades. The host calls `EditorRedraw` after |
| `ModLoad(path, load)` | 7 | `ModFile`'s search for a file of any size (below 16 MiB): a `ModuleLoad` `{block, blocks, size}` says where and how many blocks may be written; sets `size`. Returns 0, 1 if unreadable, 2 if it doesn't fit (nothing written). ASM.MOD's `INCLUDE` and `INCBIN` |
| `ModProgress(text)` | 8 | Text in the busy box (a line at each `\n`, wrapped at 19), drawn only if 5 s (`render_frames`, counted by the LCD interrupt) have passed since the module started or last drew, so call it often. `0`: the host's own text (`module_progress`, set with `module_context`; ASM.MOD's is `BuildProgress`, ROM0). For a wide module the host holds its BSS at `MODULE_BSS_HELD`, brings the editor's buffers back, draws with VBlank on, and swaps both back (~30 frames on DMG, half on CGB) |
| `ModStat(which)` | 10 | `MODULE_STAT_SECONDS` since the module started (60 frames each, counted from `render_frames` at every `ModProgress` and `ModStat`), `MODULE_STAT_FRAMES` (their low 16 bits, to time a short step), `MODULE_STAT_RETRIES` (PSRAM block copies made again), `MODULE_STAT_FS` and `MODULE_STAT_FILE` (the addresses of FatFs's `FATFS` and of the `FIL` `ModFile`/`ModLoad` last opened, to read only), `MODULE_STAT_BOX` (the address of the box `ModMenu` opened: top row, rows, x and width in pixels, to read only), `MODULE_STAT_ROWS` (the text rows between the bars: 16 at 160x144, 26 at 256x224, 54 at 512x448), `MODULE_STAT_STOP` (1 if B is held or Escape or Ctrl+C is next in the keyboard's queue, which pops it; other type-ahead stays: TERMINAL between a sequence's or script's commands; waits a frame; always 0 in a wide module, whose interrupts are the LCD's only). `ModFile`/`ModLoad` also draw `ModProgress(0)` between sectors, with `module_loading` set to the file's name |
| `ModSector(sector, block)` | 10 | One card sector into PSRAM block `block` (`sd_ReadSector` into the window); 0 if read. ASM.MOD's `build.cache` reads files by their clusters with it |
| `ModDriver(command)` | 11 | The keyboard driver's install and queries (`KBDriverInstall`): 0-5 copy a driver's block, `$80` + type installs one; `$40` the address of `kb_type`, `$42` an SGB packet's query, `$43` of `sys_info`, `$44` of `button_state` (the buttons held, pad and keyboard), `$45` of `kb_modifiers` (`KB_MOD_*` held) |
| `ModBackground(mode, scroll)` | 13 | Mode 1: the module draws the BG map (`$9800`) and its tiles itself, scrolled to `scroll` (SCX low byte, SCY high), applied at once (call it in VBlank, after `ModFrame`) and kept (`render_target_scy` follows, so the LCD interrupt doesn't scroll it back); returns the buttons held, pad and keyboard. The text rows' tiles are the module's: GBC `$8800` mode as always, VRAM bank 0 `$8800-$8FFF` and bank 1 `$9000-$97FF`, which the bars' blocks (8, 17) aren't in; DMG/SGB: those are all the tiles, the bars' too. Mode 1 keeps the bars over it (mode 5: and a tool panel's 5 rows above the status bar, lines 96-135, from the `$9C00` map's rows at the same scroll with the `$8000` tiles: DMG tiles 42-127 are free, past the bars'; GBC any bank, TMAPTOOL's in bank 1; a cursor over the map can be `oam_buffer`'s entry `MODULE_SPRITE` at `OAM_BUFFER`, DMA'd each VBlank, y 0 again before returning), mode 2 is full screen: every call stages the bars' LCD events (or none), and meanwhile `EditorDraw` draws only the bars, never text rows, whose tiles are the module's (the footer's clock redraws through `ModFrame`'s `WaitFrame`). DMG/SGB: the bars move to blocks 0 and 1 (`$8000` only, switched to on their lines) on the first call (`BackgroundBars`). Write VRAM only after this call each frame: it waits for the host's HBlank DMA (a row, the footer's clock after VBlank), which goes into whichever bank `VBK` holds, and leaves `VBK` at 0 (the host leaves it on the last row's bank). GBC: text row r draws into block r + 4 meanwhile (`MapBoxLayout`), so a `ModMenu` box of up to 6 lines (rows 5-12: blocks 9-16) uses tiles the module's leave, and `EditorDraw` draws its rows; the module points its BG cells at them (`ModStat(MODULE_STAT_BOX)`: the box's top row, rows, x and width) to show the box over its map, palette 0. DMG/SGB has no tiles to spare: mode 0 first. Mode 0: the text back (`BackgroundText`: every map row re-pointed, every row drawn again, `ThemeApply`), before a box or menu, and before the module returns (`ModuleAPIBackground`, `render.asm`). SGB fullscreen (`sys_info` bit 2, which `ModDriver(0x43)` points at): the GB's LCD is the transport, so the module must not touch VRAM, and `ModBackground` goes to the overlay (`FsBackground`): modes 0-2 as above but on the SNES (`| $10` for 512x448; bits 6-7 of the mode are x's 256s and bit 5 y's, the SNES map being 64x32 cells, 128x64 at 512x448), and 4-7 send the map: a row or column of cells (4, then each cell 5), the PSRAM window's 32 tiles (6), the 8 palettes (7) ([SGB.md](SGB.md)). An SGB at 160x144 while the module has the BG map: 8 sends 2 packets at `scroll` (PAL01 and PAL23: the SGB's 4 palettes, each send waiting its 4 frames), 9 the screen's cells' palettes at `scroll` (90 bytes: 18 rows of 20, 2 bits each, the first cell in bits 7-6; the bars' rows too), sent a pair of rows every 2 frames as they change ([SGB.md](SGB.md#colours-at-160x144-2026-11-26)); elsewhere 8 and 9 do nothing |
| `ModString(dest, id)` | 9 | String `id` (`S_*` from `src/strings.h`, or an `S_PART` piece) of the loaded language at `dest` and a 0; returns the 0's address ([LANGUAGES.md](LANGUAGES.md)) |
| `ModAbort(result)` | 14 | Leaves the module from any depth as if it returned `result` (`ModuleAbort`, which also puts back the far-call depth): the C passes' error exit |
| `ModScrollBar(range)` | 15 | The mouse's scroll bar this frame (`src/ui/scrollbar.asm`, 160x144 only): `range` is two `unsigned long`s, the view's position and its largest position (0: nothing to scroll, no bar). Call it every frame the module waits for keys (before `ModKey`): a claim lasts 16 frames, then the bar goes. A thumb dragged and let go is `KEY_SCROLL` from `ModKey` |
| `ModScrollTo(range)` | 15 | For `KEY_SCROLL`: sets `range[0]` to where the thumb was let go, of `range[1]` (the largest itself at the bottom). HEXVIEW's rows go there, its cursor in the same column of the top row |
| `ModInput` | 16 | `EditorDraw`, `WaitFrame`, then a key event (key, modifiers in the high byte) or the pad's through the on-screen keyboard (`PadKey`: Select shows it, A types its key; with the panel's fields holding the pad, its arrows, A held as Shift, in the high byte too); 0 for none. While the panel is up the text is rendered again first if the layout changed or `ModType` edited it, and the cursor goes back to its field. For typing text, where `ModKey`'s pad is a menu's |
| `ModGoto(pos, length_flags)` | 16 | Selects the text buffer from `pos` for the low byte's length, the cursor at its end, and shows it (`Refresh`: scrolled to as the cursor is). High byte: `FIND_TOP` puts its row at the top (a menu box won't cover it), `FIND_QUIET` only selects |
| `ModList(path, find)` | 17 | `FileList` (host memory: BROWSER.MOD's context): the folder's entries counted, `find`'s index found (the host's `fs_count`, `fs_found`); the FRESULT |
| `ModEntry(index, entry)` | 17 | `FileListEntry` into a host `FileEntry` |
| `ModSession(folder, mode)` | 17 | `fs_SessionSave`: the folder a cold boot opens. Writes through `buffer`, where FileList's directory marks are: before a listing |
| `ModWait` | 17 | `MenuKey` without `ModKey`'s `EditorDraw`: draw once (`ModDraw`), then wait. In SGB fullscreen every draw compares the whole screen, a frame's work: a module waiting on `ModKey` keeps the GB too busy to read the SNES's mailbox promptly |
| `ModType(key)` | 16 | The editor's `HandleKey(key, 0)`: typing over a selection replaces it, `KEY_DELETE` deletes it; the undo log as for keys (`ModGoto` starts a new undo step) |
| `ModPanel(state)` | 18 | The panel under the text (`src/ui/panel.c`): `PANEL_FIELDS` text field rows (1 or 2, `ModText`'s `MOD_FIELD` and `MOD_FIELD + 1`) between the text and the OSK, the separator line above them; `PANEL_KEYS`: the OSK has the pad (up off its top row gives the fields the pad and `KEY_UP`). Opening it shows hidden bars, and the OSK without a keyboard or when the pad was the last input (`PANEL_VIEW`: fields only to read, neither); Select showing or hiding the OSK makes `ModInput` return `KEY_LAYOUT` (the fields moved: draw them again); 0 closes it, the screen as it was. Returns `PANEL_ROWS` (not in SGB fullscreen: edit there in the status bar), `PANEL_OSK` and `PANEL_INPUT_KEYS` (the last input was the keyboard: show its hints, not the pad's). Call it every loop: unchanged state costs nothing |
| `ModField(row, caret_anchor)` | 18 | After `ModText` draws a field row: columns from the high byte to the low one selected, the cursor sprite at the low byte's column; a low byte of `0xFF`: no cursor, only the high byte's column selected (0: none), as FIND.MOD's close button. In a row's text (not a text row), `FIELD_DIM` draws the rest in dim ink and `FIELD_RIGHT` puts the rest at the right edge |
| `ModWidth(text)` | 18 | `RenderTextWidth`: the text's width in the variable width font (a field scrolled to its cursor) |
| `ModGrid(rows, gutter)` | 19 | At 160x144 the first `rows` text rows (CSVVIEW's column header: 1) stay put in the window, their own block like the bars, while the rest scroll under them (`Layout`, `RenderWindowRows`; `grid_pin`), and each text row's last `gutter` tiles are drawn like the bars (`RenderSelectionMask`). `0, 0` ends it; call it before returning |
| `ModCaret(row, column)` | 20 | Sprite cursor in a background row after drawing text; row `0xFF` hides it. Selection is a single logical range rendered with `ModSelect` spans. No document cursor or caret set is modified. |
| `ModClipboard(write, text, capacity)` | 20 | Shared editor text clipboard through host-owned copying. Write: copy `capacity` bytes (up to 255; the host copies 40 at a time). Read: return the length, or `0xFF` if it exceeds capacity; no partial read. Module pointers survive only the call; PSRAM window is restored. Empty writes are a no-op. |
| `ModDirectory(mode, path, entry)` | 21 | Foreground sequential directory iterator using host WRAM arguments: `FS_DIR_OPEN` (0), `FS_DIR_NEXT` (1, all real entries), `FS_DIR_CLOSE` (2), `FS_DIR_VISIBLE` (3, hide system/hidden/dot names independently of Settings). Returns FRESULT; successful reads with an empty name mean EOF. Names that exceed exact representation fail with `FR_INVALID_NAME`. Shares the browser's DIR; rebuild browser lists after use and do not overlap directory/list operations. File/document handles remain independent. |
| `ModStream(op, stream)` | 22 | Independent caller-owned file stream (`modules/lib/stream.h`): 64 opaque handle bytes, data pointer, 16-bit requested/transferred byte counts, 32-bit seek position. Operations 0/1/2 open read/append/replace; 3/4 read/write; 5 seek; 6 close; 7 writes a pointer to 512 borrowed host-WRAM scratch bytes into a WRAM pointer. Returns FRESULT. Paths and data must remain in WRAM; check short reads/writes and close errors. Single-page module BSS is paged memory: stage handles and I/O buffers in WRAM (the scratch buffer is shared with ModRead and other file services). Close every handle before yielding or calling a service that reuses the scratch buffer. Uses its own FIL rather than the editor/viewer handles. |

`PANEL_INLINE` (in `ui/panel.h`) keeps input in background rows and reserves only
the OSK. Opening follows normal pad/keyboard detection. `ModWidth` measures the
inline background font, including mono, while ordinary field callers retain VWF
measurement. Text passed for font measurement must survive page switches (use a
stack buffer). `ModCaret` handles that copying internally.


`ModInput`, `ModGoto` and `ModType` live on pages (`src/editor/find.c`, `editor.c`; `abi.json`'s `"far"`: the
table jumps to their resident thunks, which `bank_split.py` always makes for a `ModuleAPI*` on a page), so page
13 isn't mapped while they run: they take values, never pointers into the module. The text buffer picks its
blocks with the PSRAM window's low byte alone (`TB_BANK_REG`), so a module that moves the window (`Window`) must
put the host's back (read `$BD02` first) before `ModGoto` or `ModType`: with another high byte their edits and
reads go to the wrong blocks. `ModSource` sets its own.

Pointer rule: wrappers run with page 13 mapped, so they read module memory
directly but copy it into host memory (`buffer` or the stack) before calling
anything paged, and copy results back after. `buffer` is the 512-byte FatFs
sector buffer, so a future file API must not share it with a pending string.
`module_context` and anything it points to must be host WRAM.

The renderer uses synchronous CPU tile uploads throughout wide module execution,
including assembler progress and its buffer exchange. Editor, browser and small
module screens retain HDMA. The launch/warm-return CPU override still takes
precedence.

## Tests

- `tests/test_modules.py`: packer bounds, ABI range, import and duplicate-symbol
  rejection, per-module ABI stamping, wide packing (thunks generated, cross-page
  pointers rejected); writes fixtures (every header field corrupted, short,
  trailing, empty, ABI 0 and too new, context echo, max size, a wide module that
  calls across its pages and checks its BSS, a three-page one (13 to 5 to 12 and
  back), a four-page one (13 to 4 to 5 to 12), a five-page one (13 to 15 to 4 to 5 to
  12), and wide headers with a bad second, third, fourth or fifth page, length
  or BSS size).
- `tests/run_modules.sh` (DMG, CGB): swaps read back and preserve mapping, IE and
  window; byte-identical page restore; nested call rejected; missing, malformed
  and wrong-ABI files rejected with the page untouched; an ABI 1 module runs;
  injected staging corruption rejected before installation (first sector, last
  256-byte sector, fifth page), with every OS page intact;
  `module_context` arrives in `de` and is cleared; `module_status`; BSS zeroed;
  literals marshaled; max-size page; open large document survives; stack guard;
  the wide fixture runs twice with zeroed BSS, page 12 and the WRAMX buffers
  come back byte-identical, the three-, four- and five-page fixtures bring
  pages 5, 4 and 15 back too, and the malformed variants are rejected. Also
  the OS's `PutNumber` (`strings.asm`) from 0 to 4,294,967,295.
- `tests/run_build.sh`: ASM.MOD end to end ([ASSEMBLER.md](ASSEMBLER.md)).
- `tests/run_browser_menu.sh` (DMG, CGB): KEYBOARD TEST, the clock's fields,
  selection and editing, and every info field for text, folder and game files
  (including DMG/dual flags and MBC2 with a bad checksum) through the real
  modules. `PutSize`'s 32-bit cases run inside FILEINFO.MOD's page. Help opens
  in both contexts and scrolls one row, redrawing only the incoming block. THEME
  turns dark mode on and off (DMG `BGP`/`OBP0`/`OBP1`, CGB palette RAM), keeps
  it over an emulated power cycle, and loads an old `SET2` record as light.
  Every built `.MOD` is installed on the test card.

## Timing

Gearboy, FILE > INFO on a small text file, from the button press to the page:

| | DMG | CGB (double speed) |
| --- | --- | --- |
| Host inspect + header | 14 frames | 7 frames |
| Module load + 3 swaps + draw | 41 frames (0.68 s) | 20 frames (0.33 s) |

The swaps cost about 7 frames each on DMG; loading FILEINFO about 20 (CRC ~8).
The busy box stays up throughout, so nothing looks frozen.

## Next steps

- **Speed**, if hardware feels slow, in order of payoff:
   - Back up page 13 once per boot: on later runs compare the page against the
     backup instead of copying (one compare instead of copy + compare), and only
     recopy on a mismatch.
   - Stage and install only the payload's sectors, then zero the rest of the
     page directly, instead of copying 15 sectors every time.
- **Verification failure path:** Gearboy can't make a copy read back wrong, so
   `MODULE_ERR_VERIFY` and the restart path are untested. A test-only fault hook
   (or a Gearboy write-drop option) would cover them.
- **More extractions:** pick by `check_pages.py`; good candidates are
   self-contained screens with no file writes. Pages 7 and 14 have 0 bytes free.
- **Theme editor:** theme the in-game menu; THEME.MOD's Start menu has no SETTINGS (it is
   SETTINGS' own page).
- **Wide modules** cost two page swaps per extra page plus the WRAMX save and a
   far call per cross-page call (`ASM.MOD`'s three pages take about 230 frames to
   load and swap on DMG); a module can't draw while it runs. There is no fourth
   page to borrow and the BSS region can't grow (WRAMX is full): next would be
   BSS in PSRAM through accessors, or keeping a module installed between runs.
- **Later:** a module discovery UI; file writes for modules (listings).
   `SGB.DAT`'s GB backend uses the separate [overlay loader](OVERLAYS.md).

Keyboard setup and diagnostics share KEYTEST.MOD (ABI 11). Setup validates and
loads the selected driver into the separate page-15 slot through ModDriver; see
[KEYBOARD.md](KEYBOARD.md). Wide modules back up and restore that active payload
as part of page 15.
