# Loadable modules

[Architecture](ARCHITECTURE.md) · [TODO](../TODO.md)

A **module** is a separately linked `.MOD` file; the **module loader** swaps it into
borrowed OS pages for one call and puts those pages back when it returns. Modules have
fixed load addresses and sizes and call OS services through the module ABI. The term
**overlay** is reserved for persistent fixed-code replacements; see [Modules and
overlays](OVERLAYS.md#modules-and-overlays).

Software coverage uses Gearboy on DMG and CGB. KEYTEST, CLOCK, FILEINFO and an earlier
three-page ASM build have hardware confirmation; later module and layout changes still
need hardware checks. Current host ABI: 26.

The registry below comes from `modules/modules.json`; code-page counts exclude BSS. Use
the build report for sizes and `modules/abi.json` for service versions.

| Module | ID | Code pages | Purpose |
| --- | --- | --- | --- |
| `KEYTEST.MOD` | 1 | 1 | Driver setup and packet diagnostics |
| `CLOCK.MOD` | 2 | 1 | Calendar settings |
| `FILEINFO.MOD` | 3 | 1 | File metadata |
| `HELP.MOD` | 4 | 1 | Context help |
| `THEME.MOD` | 5 | 1 | Theme editor |
| `ASM.MOD` | 6 | 5 | RGBDS-subset assembler |
| `HEXVIEW.MOD` | 7 | 1 | Read-only hex viewer |
| `TILEVIEW.MOD` | 8 | 1 | Raw 2bpp tile editor |
| `SGBBOOT.MOD` | 9 | 1 | Fullscreen bootstrap and overlay installation |
| `LINK.MOD` | 10 | 3 | Placement, relocation and ROM finalization |
| `PREP.MOD` | 11 | 1 | Incremental build preparation |
| `MAPVIEW.MOD` | 12 | 1 | Map display and the map editor's canvas (cursor, picking) |
| `CCA.MOD` | 13 | 4 | C preprocessing |
| `CCB.MOD` | 14 | 5 | C parsing |
| `CCC.MOD` | 15 | 4 | C code generation |
| `CCERR.MOD` | 16 | 1 | C error display |
| `FIND.MOD` | 17 | 1 | Text find/replace |
| `BROWSER.MOD` | 18 | 1 | Folder list, sorting, filtering and menu |
| `NAME.MOD` | 19 | 1 | Filename prompts |
| `SEARCH.MOD` | 20 | 1 | Filename search |
| `CSVVIEW.MOD` | 21 | 1 | Read-only CSV grid |
| `ANIMVIEW.MOD` | 22 | 1 | Read-only metasprite animation viewer |
| `TMAPVIEW.MOD` | 23 | 1 | Tilemap editor |
| `TERMINAL.MOD` | 24 | 1 | Console UI |
| `TERMREAD.MOD` | 25 | 1 | Read commands and paging |
| `TERMEDIT.MOD` | 26 | 1 | Completion |
| `TERMCMD.MOD` | 27 | 1 | Builtin parsing and host requests |
| `TERMTOOL.MOD` | 28 | 5 | Tool adapters, history, redirection, assembler and shell helpers |
| `GIT.MOD` | 29 | 5 | Local Git subset (see [GIT.md](GIT.md)) |
| `TILETOOL.MOD` | 30 | 1 | Tile tools and saving |
| `TMAPTOOL.MOD` | 31 | 1 | Tilemap tools and saving |
| `MAPLOAD.MOD` | 32 | 1 | Map opening: v2 parsing, a v1 map's cache, tiles |
| `MAPSAVE.MOD` | 33 | 1 | v2 map saving |
| `MAPIMG.MOD` | 34 | 1 | v2 map image generation |
| `MAPEDIT.MOD` | 35 | 1 | Map editor edits and undo |
| `MAPTOOL.MOD` | 36 | 1 | Map editor tool panel, unsaved-edits question |
| `MAPCHUNK.MOD` | 37 | 1 | Map editor chunk box |
| `MAPDOOR.MOD` | 38 | 1 | Map editor doors |
| `PNGVIEW.MOD` | 39 | 1 | PNG editor cell view (see [IMAGE_VIEWER.md](IMAGE_VIEWER.md)) |
| `PNGEDIT.MOD` | 40 | 1 | PNG editor pixel view |
| `PNGTOOL.MOD` | 41 | 1 | PNG editor tool panel, unsaved-edits question |
| `PNGLOAD.MOD` | 42 | 3 | PNG decoding into PSRAM |
| `PNGSAVE.MOD` | 43 | 1 | PNG saving |
| `PNGEXP.MOD` | 44 | 1 | PNG REBUILD: img2rgbds.py's files |
| `PNGDO.MOD` | 45 | 1 | PNG edits, undo and redo |
| `PNGSGB.MOD` | 46 | 1 | PNG cell view in SGB fullscreen |
| `GIFSAVE.MOD` | 47 | 1 | GIF saving (the PNG editor's, for a .gif) |
| `GIFPLAY.MOD` | 48 | 1 | GIF playback in the PNG editor |

## Rules

- One module at a time, synchronous, on the OS stack. `module_busy` rejects nesting
  (`FR_LOCKED`).
- Borrows **page 13** (`$A000-$BCFF`, 7,424 bytes) for code, constants and BSS. Nothing
  in page 13 may run meanwhile: SGB setup, keyword tables and `KeywordLookup` (so
  nothing may re-lex text: no `Render`/`ShowMessage`), `f_stat`, `fs_Rename`, `fs_Copy`,
  `fs_CloseLarge`, cheat and snapshot-path helpers. `check_module_abi.py` enforces this
  for every ABI entry and interrupt handler.
- No relocation, callbacks, initialized writable globals (`_GSINIT` is rejected), SDCC
  arithmetic helpers, or host pointers into module memory after return.
- **Wide modules** (`MODULE_FORMAT_WIDE`, `"sources2"` in `modules.json`) also borrow
  **page 12** (`MODULE_PAGE2`), with `"sources3"` **page 5** too (`MODULE_PAGE3`), with
  `"sources4"` **page 4** (`MODULE_PAGE4`), with `"sources5"` **page 15**
  (`MODULE_PAGE5`, the keyboard handlers), and keep their BSS in the editor's WRAMX
  buffers (`MODULE_BSS`, `$D000`, 3,072 bytes: `tile_buffer` to the lexer state), saved
  to PSRAM meanwhile. Calls between pages go through `ModFar` thunks that
  `module_build.py` generates (a resident far call, like `bank_split.py`'s; each page
  has its own thunks); a pointer from one page into another's code or constants is
  rejected at build time, because that page isn't mapped when it would be read. Nothing
  in pages 12, 5 or 4 may run meanwhile either (page 12: `BeginView`, `NameChar`,
  `ShowGameProgress`, `fs_GameCopy`, the game RTC and registry; page 5: most of the
  editor, browser and `JoinPath`; page 4: snapshots, `HandleFileKey`; page 15:
  `ProcessKeyCodes` and the PS/2 handlers), and nothing may draw, since `tile_buffer` is
  the module's BSS: the checker keeps the entries a wide module uses
  (`build/modules/wide.txt`) out of all five pages. No other page can be borrowed: 6-11
  and 14 hold FatFs or its callers. File writes through `ModStream` use the audited
  service path; keep its FatFs and timestamp callees outside borrowed pages (see
  `check_module_abi.py`).
- Host pattern: show a busy box, set `module_context` if the module needs input,
  `RUN_MODULE(NAME)`, and on a nonzero result `ShowModuleError`. The module hides or
  replaces the box when it draws. The host restores layout and flags after, and does
  anything that needs page 13 (THEME's host lists and saves theme files, and saves the
  swap file when `module_status` says the theme changed).
- **Text goes through the language pipeline**: every string a module shows (menu items,
  box text, header text, errors) is a row in `data/strings/strings.csv` read with
  `ModString`, never a literal in the module ([LANGUAGES.md](LANGUAGES.md)).

## Controls

Every module with its own screen (a viewer, an editor, a tool) uses the same buttons, so
a user who knows one knows them all. The text editor is the model.

| Button | Action |
| --- | --- |
| Start / Escape / Menu / Super | Open or close the menu |
| Select | Toggle the OSK or available tool panel |
| B held + D-pad | Faster navigation or paging |
| A | Accept, pick or select |
| B tapped | Back out of a menu/tool; use CLOSE to leave the module |

Menus use FILE, EDIT, SETTINGS, HELP and CLOSE (RESTART in the browser). Viewers return
`VIEW_MENU`, preserve their context and resume after the host menu. On GBC and SGB
fullscreen, maps can remain under menu boxes; other screens may temporarily restore text
mode. Find bars handle raw Escape as cancel.

These are the common conventions; individual viewers document exceptions (e.g.
ANIMVIEW's B returns to its clip list). Map-editor tool controls are still planned.
While a tool is open it owns A/B. Keep the normal header and clock footer unless full
screen is selected.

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

The Makefile gives the generated headers a real rule (C recompiles only when their
content changes); `make modules` always rebuilds the `.MOD` files. `make assemble`
builds modules first, runs the checker after linking, and copies `*.MOD` to a mounted
card.

### Build

Each source compiles with the main build's SDCC flags, but with
`modules/peephole_jr.def` appended to `peephole.def`: every `jp` SDCC thinks is in range
becomes `jr` (about 3% smaller). SDCC misjudges a few (it doesn't count the thunks), so
`link()` turns each `jr` that rgbasm or rgblink rejects back into `jp` and tries again.
`module_build.py` keeps only `_CODE` (ROMX) and `_DATA` (WRAM0) fragments, rejects other
sections, symbols defined twice across a module's sources, and any `_`-symbol not
defined locally or in the SDK. It emits one `LOAD` block at `$A000` in page 13: code and
literals, `ModulePayloadEnd`, BSS, `ModuleEnd` (asserted ≤ `$BD00`). Imports are `DEF
_ModX EQU $7Fxx` from `imports.inc`, never `GBCOS.sym`. The header's ABI is the newest
version among the entries the module actually references, so a module that sticks to
older entries runs on older hosts.

A wide module gets a `LOAD` block for page 12 from its `sources2` (and page 5 from
`sources3`, page 4 from `sources4`, page 15 from `sources5`), a `WRAMX[$D000]` section
for every source's BSS, and `_X__far` thunks (`call _ModFar`, `DB page`, `DW _X`;
`__far2` to `__far5` in the later pages) appended to whichever page calls `_X` in
another; `call`/`jp` lines are rewritten to them and any other cross-page symbol
reference fails the build. `ModuleMain` must be in the first page. A target with no
stack arguments (no `jp hl` in its body: SDCC's callee pops stack arguments with `pop
hl`, `add sp`, `jp hl`; `fast_targets`) gets `DB page + $80`, and `ModFar` then keeps
the caller's page on the CPU stack around a plain call instead of `FarCallInline`'s
frame: ~310 cycles instead of ~850. That matters for ASM.MOD, whose lexer helpers sit on
another page than their callers (~30,000 calls in a small BUILD, 2026-11-22).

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

The extra pages are 3-byte records (page, length) from offset 20, used in order: a
record after an unused one must be zero.

Format 2 (`MODULE_FORMAT_WIDE`) uses those fields; its BSS offset is 0 and its BSS size
counts WRAMX bytes (≤ `MODULE_BSS_SIZE`).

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

Nothing of ours goes at `$3e00` or above except the stock-compatible game metadata and
snapshot: with the buffer backup at `$3e00-$3e05` (2026-11-12) the cart froze or drew
garbage while assembling on hardware, though Gearboy was fine. What the cart keeps at
`$3e00-$3e2e` is unknown; `runtime.asm` asserts we stay below it.

`runtime.asm` asserts these stay clear of the large-file add buffer, snapshot staging
(`$3c00-$3ca3`) and game metadata (`$3e2f`), and that the table fits below `$8000`.
Copies never touch the final sector's upper 256 bytes.

### Call sequence (`RunModule`)

`module_frames` (`ModStat`'s clock, and BUILD's box) starts at 0 for every module but
`ASM.MOD` and `LINK.MOD`, whose time goes on from the build's first (`PREP.MOD`).

1. `fs_LoadModule` opens the file with a private `FIL` (an open large document is
   untouched), validates the header, reads 512 bytes at a time into `buffer` and
   zero-pads to the full page, copies to PSRAM staging, then checks the staged payload
   with `ModuleSum` (assembly, ~44 cycles/byte). The checksum covers what will be
   installed, including corruption during staging writes; a mismatch rejects the module
   before any OS page is replaced. Window block and `$BD06` are restored on every exit.
2. `ModuleSwap(0)` backs up page 13, `ModuleSwap(1)` installs staging. Every block is
   compared after it's copied (`ModuleCompare`, ~32 cycles/byte). Both wait for HDMA,
   allow only STAT during the copy, and restore IE/IF, `loaded_bank`, `$BD06` and the
   window block.
3. `ModuleEnter` maps page 13 and calls `module_entry` with `de` = `module_context`. The
   module's result goes to `module_status`. ABI calls go through `jp` stubs at `$7F00`
   to FIXED wrappers; far calls from there return to page 13.
4. `HideBox`, then `ModuleSwap(2)` restores the page. If the backup or install doesn't
   read back, the module never runs and the page is restored; if the restore doesn't
   read back, stop on the resident panic screen. The window block is put back to what it
   was before the call.

Every block copy is made up to 8 times before it counts as failed (`module_retries`
counts the extra ones; `ModStat`); a copy that fails while `ModProgress` draws stops the
module (`ModuleAbort`, `MODULE_ERR_COPY`, COPY FAILED op:block) instead of restarting;
the first failure's operation and block go to `module_fail` (operations: 0-2 page 13,
4-6 page 12, 8-10 page 5, 12-14 page 4, 16-18 page 15, 32/34 the WRAMX buffers'
save/restore, 36/38 the module's BSS held for `ModProgress`). A restore that still fails
writes `MF`, operation, block to PSRAM block `MODULE_FAIL_BLOCK` (`$3d6e`), then stops
on a resident `MODULE hh:hh` screen (operation and block in hexadecimal). It draws
directly from the resident font without editor buffers or borrowed pages; reset is
required. A module reaching RST `$38` shows `MODULE FE:00` instead of silently
restarting the OS. Either way `ModulePanic` (its `PanicRecord`, resident bank 1) leaves
a record at `MODULE_FAIL_BLOCK` in PSRAM, which a reset keeps: `MF`, the code, the
module's ID (`module_id`, set by `RunModule`), the page mapped at `$A000`, SP and the
stack's top 16 bytes. The next boot (`ShowModuleRestart`, then `CrashLog` in
`src/fatfs/fatfs.c`) appends it to **`/GBCSYS/CRASH.LOG`** as a line of hex and shows
CRASH LOGGED op:block (RESTORE FAILED for a copy failure). `python3 scripts/crash_log.py
[file]` (default: the mounted card's) names each word from `bin/GBCOS.sym` and the
module's `module.sym`: a crash's first word is the address after its `RST $38`, the rest
show the calls under it (2026-11-23). Page and buffer copies have failed on hardware
since the third page was added (2026-11-11): BUILD restarted the device, larger sources
gave MODULE LOAD FAILED. Some copies read back wrong once and right the next time.
Gearboy does not reproduce the spontaneous hardware failures; the tests inject permanent
failures to exercise recovery and the resident error screen.

`RunModule` backs up and installs page by page: `ModuleSwap(n << 2)` and `(n << 2 | 1)`
for page n (0 is page 13, then 12, 5, 4, 15), then for a wide module `ModuleSwapRAM(0)`,
which saves the WRAMX region to PSRAM and zeroes it; after the run `ModuleSwapRAM(2)`
and `ModuleSwap(n << 2 | 2)` from the last page down put them back, page 13 after
`HideBox`. Each step that fails to read back restores only what was installed so far.
`ModuleAPISource` selects the text buffer's PSRAM high block around `tb_Read`, since the
module may have moved the window.

| Result | `ShowModuleError` |
| --- | --- |
| `FR_NO_FILE`, `FR_NO_PATH` | MODULE MISSING |
| `FR_INVALID_OBJECT` (any header, size or checksum problem) | MODULE DAMAGED |
| `MODULE_ERR_ABI` | MODULE NEEDS NEWER OS |
| `MODULE_ERR_VERIFY` | MODULE LOAD FAILED op:block (the first copy that never read back) |
| other FRESULT | `ShowError` (NO SD CARD, SD ERROR n, ...) |

### ABI

The table at `MODULE_TABLE` (`$7F00`, bank 1) reserves `MODULE_SLOTS` (51) entries, all
assigned as of ABI 22. The host is ABI 26 for the private command/output/session layout.
Entries are append-only; changing one's meaning needs a new entry. A manifest `min_abi`
can raise the requirement above SDK imports when a module relies on a changed private
host context. The terminal modules require ABI 26 together for the command/output
records, saved output state and host redirection transactions. These private context
changes add no SDK slots; the latest SDK service entry remains ABI 22. TERMTOOL now has
five code pages for adapters, history, redirection, assembler and shell helpers.
Directory writes additionally require the host's `TERMINAL_WRITES` capability bit; only
then may `TERMCMD` read the appended document-folder context pointer. Single-file copies
additionally require `TERMINAL_COPY_HOST` before accessing the appended host
destination-buffer pointer. `mv/rm/touch` require `TERMINAL_FILES_HOST`, which also
advertises the appended document-filename pointer; active documents and occupied
directories remain protected. `TERMINAL_TOOLS_HOST` advertises the
editor/browser/application adapters. The host runs them between module invocations.
Install the terminal modules together with an ABI 26 or newer host. The directory stub
uses `FAR_THUNK`, which preserves stack arguments; the legacy `BANKED_C` wrapper pushes
onto that stack and is limited to register arguments.

#### `ModVersion` (ABI 1)

Host ABI version

#### `ModRow(row, text)` (ABI 1)

Draws a text row from column 0 (last row as footer, with clock)

#### `ModFrame` (ABI 1)

`EditorDraw`, `WaitFrame`, new pad presses (`PADF_*`)

#### `ModEvent` (ABI 1)

`KBPopEvent`

#### `ModListen` (ABI 1)

`KBListen`

#### `ModKeyboard(state)` (ABI 1)

Keyboard type, ring write index, byte and error counters

#### `ModScan(index)` (ABI 1)

Scan code (low) and error bits (high) from the ring

#### `ModBox(text)` (ABI 1)

Busy box (≤19 chars)

#### `ModHideBox` (ABI 1)

Hides the active box

#### `ModClock(clock)` (ABI 1)

`ClockRead` via a host copy

#### `ModText(row, col, text)` (ABI 2)

`DrawRow` on text rows; row `MOD_HEADER` or `MOD_STATUS` ($FE, $FF) for the bars (was
`TB_ROWS` and `TB_ROWS + 1`, which a 256x224 list row can be)

#### `ModKey` (ABI 2)

`EditorDraw`, then `MenuKey` (`KEY_*`, 0 for none)

#### `ModMenu(lines, count, selected)` (ABI 2)

Menu box from `count` lines of `BOX_STRIDE` chars (≤11), `selected` 0-based or `0xFF`

#### `ModClockSet(clock)` (ABI 2)

`ClockWrite` via a host copy; 0 = set

#### `ModData(offset, dest, length)` (ABI 3)

Copies `EDITOR.DAT` bytes (offset from its first block) through the window; 1 if not
loaded or out of range

#### `ModScroll(down)` (ABI 3)

`ScrollRows`: rotate the text rows one row, keeping drawn rows

#### `ModDraw` (ABI 3)

`EditorDraw`

#### `ModTheme(redraw)` (ABI 3)

`ThemeApply`: the theme in the settings block (`THEME_OFFSET`, which THEME.MOD edits) on
screen; `redraw`: its looks changed, `EditorRedraw`. Returns `theme` (1: dark)

#### `ModSource(pos, dest)` (ABI 4)

Up to `MODULE_SOURCE_CHUNK` (128) bytes of the text buffer from `pos`; returns the
count, 0 past the end

#### `ModFar` (ABI 4)

Not called from C: the resident far call behind a wide module's thunks (`FarCallInline`,
or a plain call when the page byte has `$80`)

#### `ModFile(path, block)` (ABI 5)

Reads a whole file (< 64 KiB) into PSRAM from `block`: the path is tried from the open
document's folder (`module_dir` instead while a host sets it: the browser's `ViewMap`
gives the map's), then from each folder above it, then its base name in the document's
folder (the folder level that worked last is tried first, reset per module run). Returns
the length, 0 if unreadable, `$FFFF` if too big

#### `ModRead(offset, dest, length)` (ABI 6)

Up to `MODULE_SOURCE_CHUNK` bytes from `offset` of the file the host opened with
`FileViewOpen` (in `save_file`); returns the count, 0 past the end. Reads through
`buffer`, so the browser lists its folder again after. `ModFile` and `ModLoad` open and
close `save_file` too, so read the host's file before them (MAPVIEW reads the map first)

#### `ModStyle(row, styles)` (ABI 6)

`screen_stride` `tile_attrs` bytes (`STYLE_* << 4` | width) for a text row; the host
sets `render_text` and the font so the rows draw styled. A width of 0 is the char's in
its style's look (`ThemeWidth`: bold, the code font), so `ModText` the row first

#### `ModSelect(row, first, end)` (ABI 6)

Highlights columns `first` to `end` (exclusive) of one text row (`0xFF`: none), clearing
the other text rows and any span; `row | MOD_SPAN`: that row's second highlight
(`render_spans`' first, drawn as the editor's kept selections everywhere, SGB fullscreen
included), after its `ModSelect`; `row | MOD_KEEP`: that row's highlight alone, the
other rows' kept (CSVVIEW's ranges)

#### `ModTiles(row, tiles)` (ABI 6)

`EditorDraw`, then `RenderRawRow`: `TB_COLS` 2bpp tiles (320 bytes) sent as they are to
a text row's block, which keeps them until the row's text, selection or a box over it
changes. GBC: BG palette 7 (four greys), or with `row | THEME_TILES` the `TB_COLS`
palette numbers after the tiles (the theme's palettes, THEME.MOD's swatches); DMG/SGB
dark mode inverts them so they keep their shades. The host calls `EditorRedraw` after

#### `ModLoad(path, load)` (ABI 7)

`ModFile`'s search for a file of any size (below 16 MiB): a `ModuleLoad` `{block,
blocks, size}` says where and how many blocks may be written; sets `size`. Returns 0, 1
if unreadable, 2 if it doesn't fit (nothing written). ASM.MOD's `INCLUDE` and `INCBIN`

#### `ModProgress(text)` (ABI 8)

Text in the busy box (a line at each `\n`, wrapped at 19), drawn only if 5 s
(`render_frames`, counted by the LCD interrupt) have passed since the module started or
last drew, so call it often. `0`: the host's own text (`module_progress`, set with
`module_context`; ASM.MOD's is `BuildProgress`, ROM0). For a wide module the host holds
its BSS at `MODULE_BSS_HELD`, brings the editor's buffers back, draws with VBlank on,
and swaps both back (~30 frames on DMG, half on CGB)

#### `ModStat(which)` (ABI 10)

`MODULE_STAT_SECONDS` since the module started (60 frames each, counted from
`render_frames` at every `ModProgress` and `ModStat`), `MODULE_STAT_FRAMES` (their low
16 bits, to time a short step), `MODULE_STAT_RETRIES` (PSRAM block copies made again),
`MODULE_STAT_FS` and `MODULE_STAT_FILE` (the addresses of FatFs's `FATFS` and of the
`FIL` `ModFile`/`ModLoad` last opened, to read only), `MODULE_STAT_BOX` (the address of
the box `ModMenu` opened: top row, rows, x and width in pixels, to read only),
`MODULE_STAT_LARGE` (the address of a byte, nonzero while a large file is open: its add
buffer is PSRAM from `ADD_BLOCK`, which a module may borrow only otherwise; PNGLOAD.MOD),
`MODULE_STAT_ROWS` (the text rows between the bars: 16 at 160x144, 26 at 256x224, 54 at
512x448), `MODULE_STAT_STOP` (1 if B is held or Escape or Ctrl+C is next in the
keyboard's queue, which pops it; other type-ahead stays: TERMINAL between a sequence's
or script's commands; waits a frame; always 0 in a wide module, whose interrupts are the
LCD's only). `ModFile`/`ModLoad` also draw `ModProgress(0)` between sectors, with
`module_loading` set to the file's name

#### `ModSector(sector, block)` (ABI 10)

One card sector into PSRAM block `block` (`sd_ReadSector` into the window); 0 if read.
ASM.MOD's `build.cache` reads files by their clusters with it

#### `ModDriver(command)` (ABI 11)

The keyboard driver's install and queries (`KBDriverInstall`): 0–4 copy a driver's
block, `$80` + type installs one; `$40` the address of `kb_type`, `$41` the driver init
address, `$42` sends a staged SGB packet, `$43` of `sys_info`, `$44` of `button_state`
(the buttons held, pad and keyboard), `$45` of `kb_modifiers` (`KB_MOD_*` held)

#### `ModBackground(mode, scroll)` (ABI 13)

Background canvas and map transport (`ModuleAPIBackground`, `src/ui/render.asm`).
Returns held pad/keyboard buttons. Call after `ModFrame`, before VRAM writes; it
finishes pending HDMA and leaves VBK at 0.

- Mode 0 restores text layout and theme. Call before returning, or before a menu on
  DMG/SGB where no canvas tiles remain for the box.
- Mode 1 exposes the BG map at `$9800` with bars; mode 2 hides bars. `scroll` packs SCX
  in the low byte, SCY in the high byte. Mode 5 adds the tool panel's five rows above
  the footer, using `$9C00` and `$8000` tiles.
- GBC canvas tiles use bank 0 `$8800–$8FFF` and bank 1 `$9000–$97FF`. Bars keep their
  own blocks. Menu text uses `MapBoxLayout`; read `MODULE_STAT_BOX` and point the box's
  BG cells at its rendered tiles.
- DMG/SGB bars move to `$8000` blocks 0/1. Tool-panel tiles 42–127 are free. A module
  cursor may use `oam_buffer[MODULE_SPRITE]`; hide it before returning.
- Fullscreen SGB must not write GB VRAM: the LCD carries transport data. Modes 0–2
  dispatch to the SNES; `| $10` selects 512×448 maps. Mode bits 6–7 extend x and bit 5
  extends y. Modes 4/5 send map cells, 6 sends 32 tiles from the PSRAM window, and 7
  sends palettes; see [SGB.md](SGB.md).
- SGB at 160×144: mode 8 sends PAL01/PAL23 packets at `scroll`; mode 9 sends cell
  palette attributes (90 bytes, four cells per byte, first in bits 7–6). These modes do
  nothing elsewhere.

#### `ModString(dest, id)` (ABI 9)

String `id` (`S_*` from `src/strings.h`, or an `S_PART` piece) of the loaded language at
`dest` and a 0; returns the 0's address ([LANGUAGES.md](LANGUAGES.md))

#### `ModOverlay(command)` (ABI 12)

Overlay request, install, restore, entry/live queries and validated entry call; see
[OVERLAYS.md](OVERLAYS.md)

#### `ModAbort(result)` (ABI 14)

Leaves the module from any depth as if it returned `result` (`ModuleAbort`, which also
puts back the far-call depth): the C passes' error exit

#### `ModScrollBar(range)` (ABI 15)

The mouse's scroll bar this frame (`src/ui/scrollbar.asm`, GB and SGB fullscreen):
`range` is two `unsigned long`s, the view's position and its largest position (0:
nothing to scroll, no bar). Call it every frame the module waits for keys (before
`ModKey`): a claim lasts 16 frames, then the bar goes. A thumb dragged and let go is
`KEY_SCROLL` from `ModKey`

#### `ModScrollTo(range)` (ABI 15)

For `KEY_SCROLL`: sets `range[0]` to where the thumb was let go, of `range[1]` (the
largest itself at the bottom). HEXVIEW's rows go there, its cursor in the same column of
the top row

#### `ModInput` (ABI 16)

`EditorDraw`, `WaitFrame`, then a key event (key, modifiers in the high byte) or the
pad's through the on-screen keyboard (`PadKey`: Select shows it, A types its key; with
the panel's fields holding the pad, its arrows, A held as Shift, in the high byte too);
0 for none. While the panel is up the text is rendered again first if the layout changed
or `ModType` edited it, and the cursor goes back to its field. For typing text, where
`ModKey`'s pad is a menu's

#### `ModGoto(pos, length_flags)` (ABI 16)

Selects the text buffer from `pos` for the low byte's length, the cursor at its end, and
shows it (`Refresh`: scrolled to as the cursor is). High byte: `FIND_TOP` puts its row
at the top (a menu box won't cover it), `FIND_QUIET` only selects

#### `ModList(path, find)` (ABI 17)

`FileList` (host memory: BROWSER.MOD's context): the folder's entries counted, `find`'s
index found (the host's `fs_count`, `fs_found`); the FRESULT

#### `ModEntry(index, entry)` (ABI 17)

`FileListEntry` into a host `FileEntry`

#### `ModSession(folder, mode)` (ABI 17)

`fs_SessionSave`: the folder a cold boot opens. Writes through `buffer`, where
FileList's directory marks are: before a listing

#### `ModWait` (ABI 17)

`MenuKey` without `ModKey`'s `EditorDraw`: draw once (`ModDraw`), then wait. In SGB
fullscreen every draw compares the whole screen, a frame's work: a module waiting on
`ModKey` keeps the GB too busy to read the SNES's mailbox promptly

#### `ModType(key)` (ABI 16)

The editor's `HandleKey(key, 0)`: typing over a selection replaces it, `KEY_DELETE`
deletes it; the undo log as for keys (`ModGoto` starts a new undo step)

#### `ModPanel(state)` (ABI 18)

The panel under the text (`src/ui/panel.c`): `PANEL_FIELDS` text field rows (1 or 2,
`ModText`'s `MOD_FIELD` and `MOD_FIELD + 1`) between the text and the OSK, the separator
line above them; `PANEL_KEYS`: the OSK has the pad (up off its top row gives the fields
the pad and `KEY_UP`). Opening it shows hidden bars, and the OSK without a keyboard or
when the pad was the last input (`PANEL_VIEW`: fields only to read, neither); Select
showing or hiding the OSK makes `ModInput` return `KEY_LAYOUT` (the fields moved: draw
them again); 0 closes it, the screen as it was. Returns `PANEL_ROWS` (not in SGB
fullscreen: edit there in the status bar), `PANEL_OSK` and `PANEL_INPUT_KEYS` (the last
input was the keyboard: show its hints, not the pad's). Call it every loop: unchanged
state costs nothing

#### `ModField(row, caret_anchor)` (ABI 18)

After `ModText` draws a field row: columns from the high byte to the low one selected,
the cursor sprite at the low byte's column; a low byte of `0xFF`: no cursor, only the
high byte's column selected (0: none), as FIND.MOD's close button. In a row's text (not
a text row), `FIELD_DIM` draws the rest in dim ink and `FIELD_RIGHT` puts the rest at
the right edge

#### `ModWidth(text)` (ABI 18)

`RenderTextWidth`: the text's width in the variable width font (a field scrolled to its
cursor)

#### `ModGrid(rows, gutter)` (ABI 19)

At 160x144 the first `rows` text rows (CSVVIEW's column header: 1) stay put in the
window, their own block like the bars, while the rest scroll under them (`Layout`,
`RenderWindowRows`; `grid_pin`), and each text row's last `gutter` tiles are drawn like
the bars (`RenderSelectionMask`). `0, 0` ends it; call it before returning

#### `ModCaret(row, column)` (ABI 20)

Sprite cursor in a background row after drawing text; row `0xFF` hides it. Selection is
a single logical range rendered with `ModSelect` spans. No document cursor or caret set
is modified.

#### `ModClipboard(write, text, capacity)` (ABI 20)

Shared editor text clipboard through host-owned copying. Write: copy `capacity` bytes
(up to 255; the host copies 40 at a time). Read: return the length, or `0xFF` if it
exceeds capacity; no partial read. Module pointers survive only the call; PSRAM window
is restored. Empty writes are a no-op.

#### `ModDirectory(mode, path, entry)` (ABI 21)

Foreground sequential directory iterator using host WRAM arguments: `FS_DIR_OPEN` (0),
`FS_DIR_NEXT` (1, all real entries), `FS_DIR_CLOSE` (2), `FS_DIR_VISIBLE` (3, hide
system/hidden/dot names independently of Settings). Returns FRESULT; successful reads
with an empty name mean EOF. Names that exceed exact representation fail with
`FR_INVALID_NAME`. Shares the browser's DIR; rebuild browser lists after use and do not
overlap directory/list operations. File/document handles remain independent.

#### `ModStream(op, stream)` (ABI 22)

Independent caller-owned file stream (`modules/lib/stream.h`): 64 opaque handle bytes,
data pointer, 16-bit requested/transferred byte counts, 32-bit seek position. Operations
0/1/2 open read/append/replace; 3/4 read/write; 5 seek; 6 close; 7 writes a pointer to
512 borrowed host-WRAM scratch bytes into a WRAM pointer; 8 mkdir; 9 unlink a file/empty
directory; 10 rename to the WRAM path pointer stored by `StreamRenameTo` (refuses an
existing destination). Returns FRESULT. Paths and data must remain in WRAM; check short
reads/writes and close errors. Single-page module BSS is paged memory: stage handles and
I/O buffers in WRAM (the scratch buffer is shared with ModRead and other file services).
Close every handle before yielding or calling a service that reuses the scratch buffer.
Uses its own FIL rather than the editor/viewer handles.

`PANEL_INLINE` (in `ui/panel.h`) keeps input in background rows and reserves only the
OSK. Opening follows normal pad/keyboard detection. `ModWidth` measures the inline
background font, including mono, while ordinary field callers retain VWF measurement.
Text passed for font measurement must survive page switches (use a stack buffer).
`ModCaret` handles that copying internally.

`ModInput`, `ModGoto` and `ModType` live on pages (`src/editor/find.c`, `editor.c`;
`abi.json`'s `"far"`: the table jumps to their resident thunks, which `bank_split.py`
always makes for a `ModuleAPI*` on a page), so page 13 isn't mapped while they run: they
take values, never pointers into the module. The text buffer picks its blocks with the
PSRAM window's low byte alone (`TB_BANK_REG`), so a module that moves the window
(`Window`) must put the host's back (read `$BD02` first) before `ModGoto` or `ModType`:
with another high byte their edits and reads go to the wrong blocks. `ModSource` sets
its own.

Pointer rule: wrappers run with page 13 mapped, so they read module memory directly but
copy it into host memory (`buffer` or the stack) before calling anything paged, and copy
results back after. `buffer` is the 512-byte FatFs sector buffer, so a future file API
must not share it with a pending string. `module_context` and anything it points to must
be host WRAM.

The renderer uses synchronous CPU tile uploads throughout wide module execution,
including assembler progress and its buffer exchange. Editor, browser and small module
screens retain HDMA. The launch/warm-return CPU override still takes precedence.

## Tests

- `tests/test_modules.py`: packer bounds, ABI range, import and duplicate-symbol
  rejection, per-module ABI stamping, wide packing (thunks generated, cross-page
  pointers rejected); writes fixtures (every header field corrupted, short, trailing,
  empty, ABI 0 and too new, context echo, max size, a wide module that calls across its
  pages and checks its BSS, a three-page one (13 to 5 to 12 and back), a four-page one
  (13 to 4 to 5 to 12), a five-page one (13 to 15 to 4 to 5 to 12), and wide headers
  with a bad second, third, fourth or fifth page, length or BSS size).
- `tests/run_modules.sh` (DMG, CGB): swaps read back and preserve mapping, IE and
  window; byte-identical page restore; nested call rejected; missing, malformed and
  wrong-ABI files rejected with the page untouched; an ABI 1 module runs; injected
  staging corruption rejected before installation (first sector, last 256-byte sector,
  fifth page), with every OS page intact; `module_context` arrives in `de` and is
  cleared; `module_status`; BSS zeroed; literals marshaled; max-size page; open large
  document survives; stack guard; the wide fixture runs twice with zeroed BSS, page 12
  and the WRAMX buffers come back byte-identical, the three-, four- and five-page
  fixtures bring pages 5, 4 and 15 back too, and the malformed variants are rejected.
  Also the OS's `PutNumber` (`strings.asm`) from 0 to 4,294,967,295.
- `tests/run_build.sh`: ASM.MOD end to end ([ASSEMBLER.md](ASSEMBLER.md)).
- `tests/run_browser_menu.sh` (DMG, CGB): KEYBOARD TEST, the clock's fields, selection
  and editing, and every info field for text, folder and game files (including DMG/dual
  flags and MBC2 with a bad checksum) through the real modules. `PutSize`'s 32-bit cases
  run inside FILEINFO.MOD's page. Help opens in both contexts and scrolls one row,
  redrawing only the incoming block. THEME turns dark mode on and off (DMG
  `BGP`/`OBP0`/`OBP1`, CGB palette RAM), keeps it over an emulated power cycle, and
  loads an old `SET2` record as light. Every built `.MOD` is installed on the test card.

## Timing

Gearboy, FILE > INFO on a small text file, from the button press to the page:

| | DMG | CGB (double speed) |
| --- | --- | --- |
| Host inspect + header | 14 frames | 7 frames |
| Module load + 3 swaps + draw | 41 frames (0.68 s) | 20 frames (0.33 s) |

The swaps cost about 7 frames each on DMG; loading FILEINFO about 20 (CRC ~8). The busy
box stays up throughout, so nothing looks frozen.

## Remaining work

- Measure module-loading cost before changing backup or staging policy.
- Exercise restore read-back failure on hardware or with a write-drop fault.
- Discovery UI and theming the in-game menu remain separate work.

Wide modules borrow up to five pages and the fixed 3,072-byte WRAMX BSS region. Further
growth needs a new storage/layout decision; drawing is available only through the host's
temporary buffer exchange for progress.

Keyboard setup and diagnostics share KEYTEST.MOD (ABI 11). Setup validates and loads the
selected driver into the separate page-15 slot through ModDriver; see
[KEYBOARD.md](KEYBOARD.md). Wide modules back up and restore that active payload as part
of page 15.
