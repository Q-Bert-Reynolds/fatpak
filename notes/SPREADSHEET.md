# CSV spreadsheet plan

Status: stage 1 (the read only viewer, `CSVVIEW.MOD`) in progress; see [Implementation](#implementation).
The rest is the design for later stages. Make the spreadsheet the default viewer and editor for
`.csv` files in FatPak, including compound names such as `ui_strings.asm.csv`.
Target the actual files in `~/Projects/beisbol/beisbolgb/data`, including its
`strings/` subdirectory. Keep CSV as the document format; spreadsheet view
settings and calculations do not require a new persistent workbook format.

Use the existing OS file header, footer, menus and on-screen keyboard conventions.
This is an editor integrated with FatPak, with a proposed spreadsheet module
and host services, not an application that assumes its own filesystem access.
Names and API changes below are proposals. See [Modules](MODULES.md) and the
[game data plan](GAME_ENGINE.md#game-data-dialogue-and-localization).

## Target files and required support

The inspected checkout contains sixteen CSV files. Counts below include every
logical record, including header/metadata records; they are examples, not limits.

| File/group | Records × columns | Implications |
| --- | --- | --- |
| `roledex.csv` | 152 × 26 | 64,843 source bytes; identifiers with leading zeroes, numbers, asset references and long descriptions. |
| `moves.csv` | 168 × 11 | Categories, numerical values, empty cells and descriptions. |
| `items.csv` | 128 × 7 | Descriptions, costs, references and optional values. |
| `learned_moves.csv` | 155 × 169 | First three records are count/category/type metadata; record four names the moves; remaining records form the learnset matrix. |
| `taught_moves.csv` | 153 × 56 | HM/TM labels, a following move-name record, player rows and compatibility marks. |
| `teams.csv` | 163 × 17 | A header followed by nine-row team groups, mixing team metadata, lineup fields and localized text. |
| Ten `strings/*_strings.*.csv` files | 10–169 × 9 | Label, Comment and seven language columns, including Japanese. |

The current corpus uses comma delimiters and CRLF record endings, with no UTF-8
BOM. All but `announcer_strings.h.csv` omit the final record ending. Quoted text, commas, empty values,
trailing empty cells and non-ASCII text need lossless handling. The longest
observed field is 280 Unicode characters (`roledex.csv`); the largest field by UTF-8 byte length
is 321 bytes (`teams.csv`). The string tables' language columns, and `items.csv` and `teams.csv`,
have characters outside Latin-1 (Japanese), which FatPak's fonts can't draw. The current files have no embedded record newlines inside quoted
fields, but the parser must still support them for normal CSV editing.

Reviewed the CSVs and their consumers (`roledex.py`, `moves.py`, `items.py`,
`teams.py`, `translate.py`) in Beisbol, plus FatPak's `modules/find.c`,
`modules/lib/field.h`, `src/ui/panel.c`, `src/ui/render.asm` and browser dispatch.
The spreadsheet complements later schema-aware forms; it must already expose
all raw records and columns without assuming every file is an ordinary table.

## Fixed grid and frozen edges

Use fixed row heights and fixed column widths. Render as much of each cell as
fits within its rectangle; clip the rest with a small continuation cue. Do not
wrap rows taller, resize columns while moving, or let text spill into adjacent
empty cells. The full value remains available in the cell editing row.

Start with a single configurable width shared by data columns, stable throughout
navigation. Prototype a tile-aligned width that permits roughly three useful
columns on 160×144 after the right gutter; measure separator, glyph and selection
cost before choosing the default. A wider view shows more columns at the same
width. Rows are one text line high. Changes to width/zoom are explicit settings.

The layout is always:

1. File header, unless full screen.
2. Frozen column-header row, immediately below the file header or at the top
   edge in full screen.
3. Scrollable cell grid with a frozen row-number gutter on the **right**.
4. Cell editing row when active.
5. OSK when shown.
6. Footer, unless full screen.

The header remains visible during vertical scrolling, cell editing and OSK use.
It follows the data columns horizontally so labels stay aligned. The gutter
remains at the right screen edge during horizontal scrolling and shows the
original CSV record number for each visible row. It never scrolls offscreen or
moves to the left. Reserve its width for the document's largest row number so
crossing 99/100 does not shift every cell. The header's gutter corner may show
a row-number symbol.

By default, the column header shows spreadsheet letters (A, B, …, Z, AA, …),
plus as much of the first CSV record's value as fits. It is a frozen label band,
not a replacement for that record: CSV record 1 remains addressable/editable as
row 1 in the grid. This keeps addresses equal to source record numbers, including
header and metadata rows. Empty or duplicate header values still have unique
letter labels. Offer a header-source setting for unusual tables: the learned
move profile uses record 4, and taught moves can use record 2 for move names.
Changing the header source is a view setting and never moves CSV records.

Do not add a frozen data column on the left. Optional context such as player
name or translation label belongs in a detail view or editing-row hint. Keep
horizontal scrolling usable across all 169 columns, with Go To for distant cells.

Row numbers and column labels refer to CSV coordinates, not physical text lines:
a quoted multiline value still occupies one cell in one record. Under a sorted
or filtered view, the gutter retains source row numbers and the footer retains
source cell addresses.

Full screen hides the file header and normal footer only. It never hides the
column labels or row numbers. Show the active cell/range address in a compact
header corner or transient status overlay when the footer is hidden. Tools and
menus may temporarily restore bars, as elsewhere in FatPak.

## Navigation and selection

| Input | Grid action |
| --- | --- |
| D-pad | Move the active cell by one row or column. |
| B + D-pad | Move by a visible page of rows or columns. |
| A tap | Select the active cell as a one-cell selection. |
| A held + D-pad | Extend a rectangular selection from its anchor. |
| A + B + D-pad | Extend that selection by pages. |
| Select | Toggle the OSK. |
| Start | Open the main menu. |

The active cell has a distinct outline even before A is pressed. A tap selects
without opening an editor or changing data. On an A press, set the range anchor
at the active cell; while held, movement updates its opposite corner. Releasing
A retains the range. Plain movement collapses it to the destination cell.
Clamp movement at document edges; do not wrap to another row or create cells
through navigation. Page size uses the currently visible body after accounting
for labels, editor and keyboard, with at least one cell per step.

Distinguish A taps from A movement chords so releasing a range gesture cannot
collapse the range. Likewise, B used for fast movement must not also trigger
cancel. In the grid, B alone does not leave the editor or clear data.

The footer always identifies the active coordinate or selected range, for
example `C12` or `C12:F19`, with optional dimensions when space permits. The
clock keeps its normal position. Provide Go To by coordinate and Find by value
through the menu; wide matrices must not require hundreds of button presses.

Define letters from source column indices, independent of the header's text.
Use sufficiently wide indices: column 169 is valid, and neither row nor column
navigation should have an accidental 8-bit capacity limit.

## Cell editing row and OSK

Reuse the interaction pattern of find/replace: a horizontally scrolling text
field appears at the bottom of the grid, above the footer when the OSK is hidden
and directly above the OSK when it is open. The footer stays below the OSK when
visible. The row shows the cell address, editable value and explicit Apply/Cancel
controls. Selection and scrolling keep the edited cell visible where possible.

Enter editing through EDIT > Edit Cell, Enter/F2 on a keyboard, or choosing a
key on an open OSK. Opening the OSK alone preserves the current cell and does
not commit anything. The first character typed creates a draft of the active
cell and inserts at its caret; replacement is explicit through field selection
or Clear. For a range, Edit Cell edits only the active cell; Fill Selection is a
separate operation.

Distinguish grid, text-field and OSK focus visibly. In the grid, arrows move
cells; in the field, they move the caret; in the OSK, they choose keys. A types
the selected OSK key. B backspaces while typing, following the text editor.
Provide a selectable Cancel control so backspace is not also an ambiguous
discard command. Moving up from the OSK reaches the editing row, as in find/
replace. Closing the OSK with Select preserves any uncommitted draft.

Apply/Enter commits the whole cell as one undo step. Cancel restores its exact
previous bytes. Do not apply every keystroke to the CSV or save on each edit.
Start opens the menu without silently applying the draft; Save/Close/Open must
resolve it through Apply, Discard or Cancel. Escape follows Start.

Display real newlines inside a value using an explicit marker in the single-line
preview; offer Insert Newline and an expanded value view for editing them.
Literal `\\n` remains literal text unless the user inserts a real newline.
The editing row must allow scrolling through the entire value, beyond the
visible cell width.

The existing field helper is Latin-1 with `FIELD_MAX = 40`, and SGB fullscreen
currently puts find/replace fields in the status bar. Neither meets this design:
support long UTF-8 cell drafts and a real bottom editing row at every resolution,
including SGB fullscreen. Reuse focus/caret/selection patterns rather than copying
those capacity and layout restrictions. Keep Select as an explicit OSK toggle;
do not automatically reopen it every frame when there is no physical keyboard.

## CSV fidelity and text

Treat every cell as text by default. Preserve `001`, `4.02`, empty strings,
whitespace, `x` marks, assembly expressions and strings beginning with `=`.
Do not infer dates, strip leading zeroes or turn imported text into formulas.

The parser must handle quoted commas, doubled quotes, CRLF/LF, quoted embedded
newlines, empty final fields, blank records, uneven record widths and optional
UTF-8 BOM. Distinguish a missing field from a present empty field in ragged CSV;
navigation over virtual blank cells must not pad the document on Save. Editing
a missing field materializes only the required fields in that record.

Preserve original bytes for untouched records and quote/escape edited cells
correctly. Preserve encoding/BOM, record endings and final-ending presence.
Opening and saving an unchanged file should leave it byte-identical. Malformed
quoting reports an error/location and offers raw text inspection; never guess
the table boundaries and destructively rewrite the file.

Keep UTF-8 authoritative. Rendering is separate from storage: unsupported glyphs
need a visible placeholder or codepoint display, never substitution on Save.
Caret movement, selection and deletion operate on whole Unicode characters,
not continuation bytes. Provide accented/Japanese glyph entry or codepoint
insertion using the joypad; merely displaying a Japanese language column does
not complete support. Font coverage and IME-like convenience can improve later,
but existing multilingual cells must remain inspectable and safely editable.

## Row, column and range operations

Provide Sheets/Excel-style operations incrementally:

- Select an entire row/column, insert/delete rows or columns, duplicate, clear
  values, copy/cut/paste rectangular ranges, and fill a range with a value.
- Sort/filter a selection, hide rows/columns and adjust column width as session
  view operations. They do not alter saved source order by default.
- Show count/nonempty count and optional numeric sum/min/max/average for a
  selection. Parse numbers only for the requested calculation; retain text.
- Later, offer temporary calculated columns or expressions with cell/range
  references. These live only in the session; imported `=...` text stays text.

CSV has no format for formulas, filtering, widths or hidden rows. Do not create
a workbook sidecar just to persist these features. If users explicitly choose
Write Results or Apply Order, materialize plain values or record order into the
CSV as one undoable data edit. Structural insert/delete and explicit cell edits
are ordinary persistent CSV changes when saved. Distinguish these from temporary
spreadsheet operations in menu labels and dirty-state tracking.

Copy ranges using a private cell matrix to preserve commas/newlines, with a
documented text representation for sharing with the text editor. Paste previews
its destination and dimensions; clipping, overwriting and expansion must not
occur silently. Start with rectangular ranges in source order. When a view is
sorted/filtered, make range edits unavailable until returning to source order;
avoid ambiguous operations over hidden/noncontiguous source rows.

Protect schema records in temporary sorts by allowing an explicit data-row
range. Profiles can add context without changing the raw grid: learned-move
metadata, taught-move labels, translation headers and nine-row team groups.
For `teams.csv`, provide group sort/move rather than treating lineup rows as
independent records. Generic structural changes remain possible, with validation
explaining their effect; never silently migrate IDs or repair cross-file links.

## Start menu and file routing

| Menu | Initial commands |
| --- | --- |
| FILE | New CSV, Open, Save, Save As, Open As Text, Info. |
| EDIT | Edit Cell, Undo/Redo, Cut/Copy/Paste, Clear, Fill, row/column operations, Go To, Find. |
| SETTINGS | Full screen, column width, header source, temporary sort/filter, glyph display. |
| HELP | Grid/editing controls, CSV quoting, current profile and limitations. |
| CLOSE | Return to the browser after resolving drafts and unsaved edits. |

Match extensions case-insensitively and dispatch `.csv` before generic text
fallback, including empty/new files. Keep explicit Open As Text available, and
offer Spreadsheet in Open As. Opening the same saved file through either view
must refer to the same document revision. Switching views resolves drafts and
dirty state; it must not open an outdated disk copy over unsaved changes.

File edits, undo/redo and dirty state belong to the spreadsheet session. Menu
resume retains the viewport, active cell, range, draft and OSK state. New/Open/
Close use Save/Discard/Cancel for dirty documents. Temporary calculations or
view settings alone do not mark the CSV dirty.

## Implementation

What FatPak already has decides much of stage 1, and differs from some of the design above in
its first version:

- **A viewer module.** `CSVVIEW.MOD` (`modules/csvview.c`, one page: 7,424 bytes with its BSS) runs
  like `HEXVIEW.MOD`: the browser's `ShowFileView` (`src/browser/viewer.c`) opens the file read only
  (`FileViewOpen`), draws the header, sets the 4 px fixed font and styled rows, and runs it; the
  module reads through `ModRead` (32-bit offsets, any size), returns `VIEW_MENU` for Start, and the
  host's viewer menu (FILE > OPEN AS, INFO; SETTINGS; HELP; CLOSE) runs before it goes on.
  `.csv` (any case, the last extension: `ui_strings.asm.csv` too) opens it; OPEN AS has SHEET, and
  OPEN AS > TEXT the editor. An empty file opens as text until stage 2.
- **Rows composed in software, the header in the window.** Each text row is drawn whole with `ModText`
  and `ModStyle`. At 160x144 `ModGrid(1, gutter)` pins text row 0, the column header, in the window
  (its own block, like the bars: `Layout`, `RenderWindowRows`), so the rows scroll under it and a row's
  scroll draws only the incoming row (the header's text is written again, unchanged, so the row cache
  skips it); the gutter is each row's last two tiles, drawn like the bars (`RenderSelectionMask`).
  Horizontal moves go by whole columns, every row drawn again: the DMG/SGB's VRAM has no tiles for
  rows wider than the screen. In SGB fullscreen (64 columns of 4 px at 256x224 and 512x448) the same
  rows go to the SNES, the header and gutter as text (a `|` before the gutter there).
- **Fixed cells.** 4 px characters: a cell is 11 characters and a dim `|` separator; when the text is
  cut, the separator is a dim `>`. The gutter is a space and the record count's digits, whole tiles
  (4 characters to 999 records). 160x144 has 40 columns: three cells beside the gutter; SGB fullscreen 62 (the SNES draws a
  row's first 248 pixels), four cells and a gutter of a `|` and the digits.
- **The cell's row.** A panel field row above the footer (`ModPanel(1 | PANEL_VIEW)`: no OSK, the
  bars as they were), drawn like the find bar, shows the active cell's text (a dim `Empty` hint);
  in SGB fullscreen, where fields are the status bar's, the footer shows it after the address. Column widths stay
  fixed until a width setting (stage 3).
- **Header row.** Each column's letters (A..Z, AA.., from the column index) and as much of record
  1's value as fits, drawn like the bars; record 1 is still row 1 of the grid. The header source
  setting comes later. 160x144 shows 14 records under it.
- **Text.** UTF-8 is decoded for display only: Latin-1 characters draw, anything else is a dim `?`
  (one per character, not per byte); a quoted field's newline is a dim `/` (the 4 px font has no `¶`); `""` is `"`. Nothing
  is ever written in stage 1.
- **Record index.** On entry the module reads a file up to 128 KiB whole into PSRAM `$0200-$02ff`
  (`ModLoad`; the viewers' blocks, `MAPVIEW.MOD`'s and `TILEVIEW.MOD`'s while they run), then scans
  it once with the quote-aware state machine (`ScanTo`, in asm: SDCC's C took ~400 cycles a byte)
  and keeps each record's 32-bit start from `$0300` (up to 32,511 records), and the widest
  record's column count. A bigger file is read through `ModRead` (128 bytes a call, each re-reading
  its sector), its index from `$0200`. On DMG in Gearboy `roledex.csv` (64 KB) opens in 288
  frames, the small string tables in about 100 (most of it loading the module and the file). `ViewContext` keeps the counts, the active cell, the
  view's corner and the range's anchor across the menu, so the index isn't scanned again. A
  visible row is parsed from its record's start, skipping to the first visible column.
- **Input.** `ModKey` gives keys (A Enter, B Backspace, Start the menu, D-pad repeats); the held
  buttons come from `ModDriver(0x44)` (`button_state`) and the keyboard's modifiers from
  `ModDriver(0x45)` (`kb_modifiers`). D-pad: a cell; B held: a page (rows, or columns for left and
  right); A held, or Shift with the arrows: a range from the anchor (A and B: by pages); a plain move
  collapses it. Keyboard: arrows, Page Up/Down, Home/End (the row's first/last column), Ctrl+Home/
  End (A1, the last cell).
- **Selection.** The active cell is the row's highlight (`ModSelect`); a range highlights its columns
  on each of its rows, with `ModSelect`'s new `MOD_KEEP` (set one row without clearing the others).
  The footer shows `C12`, or `C12:F19`.
- **Speed.** A move in view takes ~4 frames; a row's scroll (`ModScroll`, the new row) 4-6; a move past the visible columns draws every row again: ~22 frames on DMG, 10 on GBC.
- **Tests.** `tests/test_browser_menu.cpp`'s `CsvView` (a fixture with quotes, `""`, a quoted newline,
  UTF-8 and a cut cell: the grid, styles, moves, ranges, pages, scrolling, the menu) and `CsvCorpus`
  (each Beisbol CSV, `BEISBOL_DATA` or `~/Projects/beisbol/beisbolgb/data`: Ctrl+End's address and
  the last record's cells and the header against a CSV parser); `FATPAK_ONLY=csv` or `corpus` runs one.

Stage 2 (editing) needs more than this: a field row longer than `lib/field.c`'s 40 Latin-1
characters, edits kept in PSRAM beside the index (the viewers' blocks), undo, and a host save that
streams the source and the edited records to a temporary file and replaces the target (the
`THEME_SAVE` pattern: the module leaves a request and its data, the host saves and runs it again).
It probably needs a wide module, whose BSS is `tile_buffer` and the lexer's state: the grid then
has to be drawn without them. Measure stage 1 first.

## Runtime, rendering and storage

Begin with a normal UI module and host-owned file writes. Measure code, BSS,
rendering and memory requirements before choosing the installed module name or
ID. Wide modules currently borrow rendering buffers; do not assume that model
can host the live grid unchanged. Streaming parser/conversion passes may be
separate from the interactive UI, run sequentially by the host.

The right gutter follows the hardware window constraint: the window can cover
the right edge while the background carries horizontally scrolled cells.
Coordinate window placement and LCD events with the existing file header,
footer, OSK and scroll-bar renderer. A right-edge scrollbar cannot claim the
same pixels as the row numbers. Prototype the frozen header and gutter together
on DMG/GBC before promising a particular implementation; repainting a fixed
grid in software is also valid if measured performance is sufficient.

In SGB fullscreen, use the existing text transport appropriately; never assume
GB window-register changes freeze a column on the SNES display. The header,
right gutter and editing row must remain fixed in both 256×224 and 512×448.
Redraw only affected visible rows/cells, header labels and selection spans.

Use a streaming CSV state machine with 32-bit source offsets and a PSRAM record
index. Parse across sector/chunk boundaries, including quoted newlines. Keep a
bounded visible-row cache and cell drafts; do not allocate a dense array of
every string in WRAM. Preserve source spans plus edited records/cells. The
64,843-byte roledex is already close to the text buffer's 65,024-byte limit;
ordinary editing growth must not fail just because it exceeds that text limit.

Reserve PSRAM explicitly against the suspended text editor, large-file storage,
assembler, clipboard, module staging and field history. Store durable session
state outside module BSS, which is cleared on reentry. Use logical cell/range
undo commands, with one group for paste/fill/structural actions and a saved
revision marker. Set measured capacities and report limits before mutation.

Saving streams source and edits to a temporary file through the host, validates
the output and replaces the target recoverably. Check write/close/rename errors;
failure leaves the live edits dirty and available for retry. Retain the previous
durable version. The current module ABI does not provide a general CSV writer;
add a reviewed host request/resume path rather than calling FatFs directly from
borrowed module pages. Saving must not run Beisbol's generators automatically.

## Delivery sequence and verification

1. **Read-only default viewer** (in progress). Route CSV to a streaming grid, support the full
   corpus, fixed cell sizes, frozen column labels, right row numbers, cell/page
   movement, A selection/ranges and footer coordinates. Validate fullscreen
   geometry on each display mode (the OSK comes with editing).
2. **Complete cell editing.** Add the bottom row, long UTF-8 drafts, OSK toggle,
   Apply/Cancel, undo, Save/Save As and recoverable writes. Accept when every
   target file can be edited/reopened without truncation or unrelated changes.
3. **Range and structure tools.** Clipboard, fill/clear, insert/delete/duplicate
   rows/columns, Find/Go To and schema-aware validation for Beisbol's tables.
4. **Temporary spreadsheet tools.** Sorting/filtering, group operations,
   selection statistics and optional calculated values, with explicit commands
   to materialize changes into CSV.

Verify parser boundaries and quoting with commas, doubled quotes, embedded
newlines, trailing empties, ragged/blank records, BOMs and missing final endings.
Round-trip all sixteen Beisbol files unchanged byte-for-byte, then edit cells at
the first/last rows, far-right columns, long text and multilingual values.
Check field edits against Python's `csv` decoding and run the relevant Beisbol
generator on edited copies to confirm its expected structure survives.

Exercise held-A ranges in every direction, A+B page extension, B release, focus
transitions, partial last pages, coordinate lettering beyond Z, and resizing
the body when the OSK opens. Assert that labels and row numbers never scroll
away, including fullscreen. Test save failures, interrupted replacement, menu
resume, growth beyond 65,024 source bytes and preservation of a suspended text
document. Current find/replace limits and SGB field placement are implementation
gaps to resolve, not acceptable spreadsheet restrictions.
