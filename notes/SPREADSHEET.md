# CSV spreadsheet

Status: the read-only `CSVVIEW.MOD` viewer is implemented. Cell editing and the
operations below are planned. CSV remains the document format; calculations, column
widths and filters do not require a workbook sidecar.

[Modules](MODULES.md) · [Game data](GAME_ENGINE.md#game-data-dialogue-and-localization)

The reference corpus is Beisbol's sixteen CSV files: six data tables and ten translation
tables. It includes quoted commas, empty/trailing cells, long fields, leading-zero
identifiers, UTF-8/Japanese, uneven metadata rows and up to 169 columns.
`learned_moves.csv` uses record 4 as headings; `teams.csv` has nine-row groups. Generic
grid access must not assume a single header/data schema.

## Implementation

What FatPak already has decides much of stage 1, and differs from some of the design
above in its first version:

- **A viewer module.** `CSVVIEW.MOD` (`modules/csvview.c`, one page: 7,424 bytes with
  its BSS) runs like `HEXVIEW.MOD`: the browser's `ShowFileView`
  (`src/browser/viewer.c`) opens the file read only (`FileViewOpen`), draws the header,
  sets the 4 px fixed font and styled rows, and runs it; the module reads through
  `ModRead` (32-bit offsets, any size), returns `VIEW_MENU` for Start, and the host's
  viewer menu (FILE > OPEN AS, INFO; SETTINGS; HELP; CLOSE) runs before it goes on.
  `.csv` (any case, the last extension: `ui_strings.asm.csv` too) opens it; OPEN AS has
  SHEET, and OPEN AS > TEXT the editor. An empty file opens as text until stage 2.
- **Rows composed in software, the header in the window.** Each text row is drawn whole
  with `ModText` and `ModStyle`. At 160x144 `ModGrid(1, gutter)` pins text row 0, the
  column header, in the window (its own block, like the bars: `Layout`,
  `RenderWindowRows`), so the rows scroll under it and a row's scroll draws only the
  incoming row (the header's text is written again, unchanged, so the row cache skips
  it); the gutter is each row's last two tiles, drawn like the bars
  (`RenderSelectionMask`). Horizontal moves go by whole columns, every row drawn again:
  the DMG/SGB's VRAM has no tiles for rows wider than the screen. In SGB fullscreen (64
  columns of 4 px at 256x224 and 512x448) the same rows go to the SNES, the header and
  gutter as text (a `|` before the gutter there).
- **Fixed cells.** 4 px characters: a cell is 11 characters and a dim `|` separator;
  when the text is cut, the separator is a dim `>`. The gutter is a space and the record
  count's digits, whole tiles (4 characters to 999 records). 160x144 has 40 columns:
  three cells beside the gutter; SGB fullscreen 62 (the SNES draws a row's first 248
  pixels), four cells and a gutter of a `|` and the digits.
- **The cell's row.** A panel field row above the footer (`ModPanel(1 | PANEL_VIEW)`: no
  OSK, the bars as they were), drawn like the find bar, shows the active cell's text (a
  dim `Empty` hint); in SGB fullscreen, where fields are the status bar's, the footer
  shows it after the address. Column widths stay fixed until a width setting (stage 3).
- **Header row.** Each column's letters (A..Z, AA.., from the column index) and as much
  of record 1's value as fits, drawn like the bars; record 1 is still row 1 of the grid.
  The header source setting comes later. 160x144 shows 14 records under it.
- **Text.** UTF-8 is decoded for display only: Latin-1 characters draw, anything else is
  a dim `?` (one per character, not per byte); a quoted field's newline is a dim `/`
  (the 4 px font has no `¶`); `""` is `"`. Nothing is ever written in stage 1.
- **Record index.** On entry the module reads a file up to 128 KiB whole into PSRAM
  `$0200-$02ff` (`ModLoad`; the viewers' blocks, `MAPVIEW.MOD`'s and `TILEVIEW.MOD`'s
  while they run), then scans it once with the quote-aware state machine (`ScanTo`, in
  asm: SDCC's C took ~400 cycles a byte) and keeps each record's 32-bit start from
  `$0300` (up to 32,511 records), and the widest record's column count. A bigger file is
  read through `ModRead` (128 bytes a call, each re-reading its sector), its index from
  `$0200`. On DMG in Gearboy `roledex.csv` (64 KB) opens in 288 frames, the small string
  tables in about 100 (most of it loading the module and the file). `ViewContext` keeps
  the counts, the active cell, the view's corner and the range's anchor across the menu,
  so the index isn't scanned again. A visible row is parsed from its record's start,
  skipping to the first visible column.
- **Input.** `ModKey` gives keys (A Enter, B Backspace, Start the menu, D-pad repeats);
  the held buttons come from `ModDriver(0x44)` (`button_state`) and the keyboard's
  modifiers from `ModDriver(0x45)` (`kb_modifiers`). D-pad: a cell; B held: a page
  (rows, or columns for left and right); A held, or Shift with the arrows: a range from
  the anchor (A and B: by pages); a plain move collapses it. Keyboard: arrows, Page
  Up/Down, Home/End (the row's first/last column), Ctrl+Home/ End (A1, the last cell).
- **Selection.** The active cell is the row's highlight (`ModSelect`); a range
  highlights its columns on each of its rows, with `ModSelect`'s new `MOD_KEEP` (set one
  row without clearing the others). The footer shows `C12`, or `C12:F19`.
- **Speed.** A move in view takes ~4 frames; a row's scroll (`ModScroll`, the new row)
  4-6; a move past the visible columns draws every row again: ~22 frames on DMG, 10 on
  GBC.
- **Tests.** `tests/test_browser_menu.cpp`'s `CsvView` (a fixture with quotes, `""`, a
  quoted newline, UTF-8 and a cut cell: the grid, styles, moves, ranges, pages,
  scrolling, the menu) and `CsvCorpus` (each Beisbol CSV, `BEISBOL_DATA` or
  `~/Projects/beisbol/beisbolgb/data`: Ctrl+End's address and the last record's cells
  and the header against a CSV parser); `FATPAK_ONLY=csv` or `corpus` runs one.

## Planned editing

Keep the viewer's fixed-height grid, frozen column header and right-hand row numbers.
CSV coordinates refer to source records, including quoted multiline cells; record 1
remains addressable even when used as a header. Full screen hides normal bars, not
labels or row numbers.

- Enter/F2 or EDIT > Edit Cell opens a draft in a bottom field row. Typing can start a
  draft; opening the OSK alone does not modify a cell. Select toggles the OSK, with
  visible grid/field/keyboard focus.
- Apply/Enter commits one undo step; Cancel restores exact bytes. Start opens the menu
  without committing. Save/Open/Close resolve drafts and dirty data through
  Apply/Discard/Cancel or Save/Discard/Cancel as appropriate.
- Long UTF-8 drafts must exceed `lib/field.c`'s 40-character Latin-1 limit.
  Movement/deletion must use whole characters. Unsupported glyphs need visible
  placeholders or codepoint inspection, with a way to enter accented/Japanese
  characters. SGB fullscreen needs a proper field row.
- Preserve leading zeroes, whitespace, `=...` text, empty versus missing cells, BOM,
  record endings and final-newline presence. Untouched records retain their bytes;
  malformed quoting reports a location instead of being rewritten.
- Use a PSRAM index and bounded drafts/edits, not a dense WRAM matrix. Persist state
  across module returns; measure room for undo and the suspended text document before
  choosing capacities. Split batch passes from the UI as needed.
- Save through `ModStream` or a host request using a temporary file and a recoverable
  replacement. Check short writes, close and rename errors; failed saves retain dirty
  edits. Do not run Beisbol generators automatically.

## Later operations

Add cell/range clipboard, fill/clear, row/column insert/delete/duplicate, Go To, Find
and configurable width/header source. A range paste must preserve embedded
commas/newlines and preview expansion or overwriting. Use one undo step per compound
operation and stable source addresses.

Sort/filter, hidden rows and calculations are session view state. Explicit Apply Order
or Write Results can materialize them as CSV edits. Do not infer formulas or
numeric/date types from imported text. While sorted/filtered, defer range edits until
source order is restored. Schema-aware forms can validate learnsets, translations and
team groups without silently renumbering IDs.

## Verification

The existing `CsvView` and `CsvCorpus` tests cover viewing and navigation. For editing,
add byte-identical unchanged round trips for the full corpus and fixtures with BOM,
ragged/blank rows, doubled quotes, embedded newlines and missing final endings. Compare
edited cells with Python's CSV parser and run Beisbol generators on disposable outputs.

Check long/multilingual drafts, far-right columns, growth beyond 65,024 bytes, held-A
ranges, A+B pages, B release, focus, OSK layout, menu resume and all SGB resolutions.
Exercise full-card/short-write/rename failures and confirm the suspended text document
survives.
