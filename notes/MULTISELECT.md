# Multiple selections: plan (2026-11-28)

Goal, in three steps that each ship on their own:

1. **Ctrl+D**: select the next instance of the selection.
2. **Column selection**: Alt+Shift+arrows, and Alt+Shift+drag with the mouse.
3. **Multiple carets**: Alt+click or Alt+drag adds a selection elsewhere; Ctrl+D adds the next instance
   instead of moving to it.

Step 1 fits now. Steps 2 and 3 need OS space first: every page is at 99% (the tightest has 4 bytes), so
the browser moves into a module before them (below).

## Where things stand

- One selection: `anchor` and `cursor` (`src/editor/state.h`), `GetSelection` orders them into
  `sel_start`/`sel_end`. Every edit (`HandleKey`, `DeleteSelection`, `Paste`, `Cut`, undo) works on it.
- The renderer highlights one span per screen row: `render_sel` holds a first and end column for each row
  (`src/ui/render.asm`), filled by `SetHighlight` (`src/editor/view.c`). A column block is one span per row,
  so step 2 needs no renderer change; step 3 does when two selections share a row.
- `HandleKey` returns at once for any key with Alt held, so Alt combinations are free. Alt+Z (line wrap) is
  taken in `HandleFileKey` first.
- FIND.MOD (`modules/find.c`) already searches the text buffer and selects matches (`ModGoto`).

## Step 1: Ctrl+D (select next instance)

- Ctrl+D runs FIND.MOD in a new mode, `FIND_NEXT_SELECTION`: the selection is the text to find, no
  prompt, the search starts at its end and wraps, case-insensitive like FIND. The match is selected
  (`ModGoto`), the module returns at once (no "ENTER: NEXT" loop: Ctrl+D again goes on).
- No selection: select the word around the cursor first (as Sublime and VS Code do), then Ctrl+D finds it.
  The word scan is FIND.MOD's (`ModSource`), so it costs the OS nothing.
- The text found becomes the last search (F3 repeats it).
- OS cost: the shortcut in `HandleFileKey` (page 4, 16 bytes free) and a mode constant.
- Test: `tests/test_igkb.cpp`'s `FindUI`, Ctrl+D through three matches and the wrap.
- **Done (2026-12-01)**: as above; Ctrl+D with no selection only selects the word (letters, digits, Latin-1
  letters and `_`), the next press finds. A selection over 40 characters or with control characters does nothing.
  FIND.MOD grew 518 bytes; the OS one shortcut line. Help: "Ctrl+A all, D next match" (the page is full).

## Space: the browser as a module

`Browse` is 2,387 bytes of page 4, its list helpers about 1 KB of page 11 and 6, `BrowserMenu` about 600
bytes of FIXED (bank 1). As `BROWSER.MOD` most of that comes back. Design:

- **The module runs the list**: listing (`FileList`, `FileListEntry`), drawing rows (`ModText`), the
  selection highlight (`ModSelect`), scrolling (`ModScroll`), the scroll bar (`ModScrollBar`), keys and the
  mouse (`ModKey`), the header and status bar, folder navigation, the Loading box (`ModBox`). It keeps
  each row's kind in its own BSS (today `RowKind` reads it back from the screen).
- **The host carries out requests**: modules can't nest and page 13 is the module's, so anything that runs
  another module or uses page 13 is a request. The module returns one, with the path, and the host
  (`src/browser/browser.c`, a small loop) does it and runs `BROWSER.MOD` again:
  `BROWSE_CLOSE` (back to the text), `BROWSE_OPEN` (`LoadDocument`), `BROWSE_GAME` (`LaunchGame`),
  `BROWSE_VIEW` (`ShowFileView`: HEXVIEW, TILEVIEW, MAPVIEW), `BROWSE_MENU` (`BrowserMenu`, Start),
  `BROWSE_INFO` (Select), `BROWSE_HELP` (F1), `BROWSE_RENAME` (`AskName`, page 13).
- **State across runs**: the folder, the selection, the top row, the file clipboard and its cut flag, kept
  in a PSRAM block (`BROWSE_BLOCK`, next to `FIND_BLOCK` at `$3A05`) so a request's round trip comes back to
  the same place. The host passes a context: the request's path buffer and why it's running (first entry, back
  from a request).
- **New ABI** (`abi.json`, ABI 17): `ModList(path, find)` (`FileList`, returns the FRESULT, the count and
  the found index through the context), `ModEntry(index, entry)` (`FileListEntry` into host memory, then
  copied: the pointer rule). Everything else exists. Mount and session (`FileMount`, `FileSession`) stay in
  the host loop.
- **Cost of a round trip**: one module load (SD, about a frame per KB) each time the browser comes back
  from a viewer, the menu or an info page. Browsing folders stays inside the module.
- **Done (2026-11-28)**: steps (a), (b) and most of (d): `BROWSER.MOD` runs the list, the host loop the
  requests; the context lives on the host's stack (`Browse` stays there), not in PSRAM. Pages 4, 6 and 11 went
  from 99% to 91-95%, bank 1 from 61 to about 1 KB free (`BrowserMenu` moved to page 4). A round trip (back from
  the menu, a viewer, INFO) costs about a second on DMG; boot about half a second more.
- **(c) done (2026-12-01)**: Start's menu runs in `BROWSER.MOD` (`Menu`, `Pick` with `ModMenu`): in the list at once
  (no round trip: OPEN and OPEN AS act there, CUT and COPY fill the host's clipboard through the context); a
  viewer's or the info page's Start runs the module for the menu alone (`BROWSE_START_MENU`: no listing, nothing
  drawn but the boxes, so the view stays behind them). What needs the host comes back as `BROWSE_MENU` with a
  `MENU_*` (`src/browser/viewer.h`), carried out by `MenuAction` (`src/browser/browser.c`): SETTINGS, HELP, the
  browser's CLOSE (restart), INFO, DELETE (its confirm box), PASTE; RENAME as before. Select (INFO) goes
  straight to `ShowFileInfo`. Page 4: 98% to 93% (`BrowserMenu` 1,081 bytes, `MenuAction` and the new
  `BrowserMenu` 594); `BROWSER.MOD` 3.9 to 5.8 KB. The browser's Start is quicker (no round trip); a viewer's
  and the info page's slower: the menu shows about 90 frames after Start in the tests (BROWSER.MOD loads).
- **Order of work**: (a) the host loop and request codes with the current code still in the OS, behaviour
  unchanged; (b) the list into `BROWSER.MOD`, the ABI entries, `BROWSE_BLOCK`; (c) `BrowserMenu`,
  `DeleteSelected`, the clipboard's paste into the module where they don't need page 13 (DELETE's confirm box
  and the transfers are host functions it can request); (d) remove the old code, measure what came back.
- **Tests**: `tests/test_browser_menu.cpp` (menus, real FatFs operations), the igkb mouse and scroll bar
  tests (the browser's clicks, double click, scroll bar), `test_sgb_text.cpp` (the browser in fullscreen,
  512x448's 54 rows).

## Step 2: column selection

- State: a flag, `column_mode`, with `anchor` and `cursor` as its corners. The block's rows are the lines
  from the anchor's to the cursor's; its columns are character columns from the smaller to the larger (in
  the 8X8 TILES font and 512x448 they line up; in the proportional font they are characters, not pixels, as
  in other editors' column modes on proportional text).
- Keys: Alt+Shift+arrows grow it from the cursor; Alt+Shift+drag with the mouse (the drivers pass Alt in
  `kb_modifiers`). Any plain movement leaves column mode.
- Drawing: `SetHighlight` fills `render_sel` per row from the block (a short line selects up to its end).
- Edits on the block, in a module where possible: copy (each row's piece, joined with line feeds), delete
  (each row's piece, bottom up so positions above don't move), paste a copied block row by row.
- Typing into the block (a character on every row) must stay in the OS, per keystroke: insert at each row's
  column bottom up, one undo step for all of them (`undo_join` between rows).
- OS cost estimate: 400 to 700 bytes, after the browser's move.
- **Done (2026-12-01)**, in `src/editor/column.asm`: `column` (`COLUMN_KEYS`: the corners' columns in `col_a` and
  `col_c`, so a short line in between doesn't narrow the block; `COLUMN_MOUSE`: a drag, the columns read from
  the anchor and cursor) with `anchor`/`cursor` as the corners. Edits go top to bottom, each line's undo
  record joined to the first. Typing, Tab, Backspace and Delete on a block of no width act at the column
  (Backspace and Delete skip lines too short to reach it); Ctrl+V gives each line the clipboard's next line,
  in turn; Ctrl+C/X take each line's part, joined with line feeds. Enter does nothing in a column.
  Plain movement or a click without Alt leaves it.
- Its real cost was 2 KB of C, then 1,154 bytes of asm; at 960 bytes it sits in FIXED, with `ColumnHighlight`
  on page 6 and `ColumnMove` on page 11 (both then 98%), its scratch in 24 bytes taken from `str_buffer` (only
  the tests used it). FIXED is down to about 150 bytes free. `SetRows` moved to page 6 for page 5's hooks.
- Help: "Alt+Shift+arrows column" (Ctrl+S and Ctrl+N share a line now).
- Left: a block of no width draws only the cursor's caret (render_sel can't draw a 1 px span); mouse Alt+Shift+drag
  is tested only by writing `kb_modifiers` (check a real Alt on hardware).

## Step 3: multiple carets

- State: a list of ranges in PSRAM (start, end), kept sorted and non-overlapping, plus the primary one in
  `anchor`/`cursor`.
- Alt+click adds a caret, Alt+drag adds a selection, Ctrl+D adds the next instance; Escape drops back to one.
- Every edit applies to each range, last to first so earlier positions stay valid, as one undo step: typing,
  backspace and delete, paste (the same text, or a line each if the clipboard has as many lines as carets),
  cut and copy (joined with line feeds).
- Drawing: one span per row covers carets on different rows; two on the same row need `render_sel` to take a
  list (or a second span per row).
- Large documents: ranges only within the loaded window; a window move drops back to one.
- Column selection becomes a special case: one caret per row.
- OS cost: the most of the three; the edit loop and undo grouping in the OS, everything else in modules.
- **Done, Ctrl+D (2026-12-01)**, in `src/editor/carets.asm` (page 4, made room for by NAME.MOD: `AskName` moved
  out, about 1.2 KB): Ctrl+D keeps the selection and selects the next instance too (`Find` calls `CaretPush` before
  FIND.MOD and `CaretFound` after: coming round to a kept one doesn't keep it twice). Up to 8 kept selections in
  `caret_table` (page 4's RAM, in order), valid while `selecting`; typing, Backspace, Delete, Ctrl+X/C/V act on
  each and the selection, first to last with a running shift, through column.asm's `ColReplace`, as one undo
  step; then each is a caret with a sprite of its own (4-11). Copy joins them with line feeds; paste gives each
  the clipboard's next line, in turn. A plain arrow, a click, Shift+arrows, SELECT ALL, a column, undo or
  another search drops them.
- **Alt+click (2026-12-01)**, VS Code's gestures (the user writes Beisbol in VS Code; the GB should edit the same):
  Alt+click adds a caret, Alt+Shift+drag (like Alt+Shift+arrows) is the column. `CaretClick` (page 4, called by
  the mouse driver at the press) keeps the selection, or the cursor, and makes the click a caret (`selecting` with
  `anchor` = `cursor`), so a drag goes on from it: Alt+drag adds a selection. Alt+click on a kept one takes it out.
  No help line (the page is full; the help has no mouse section).
- **Two on a row (2026-12-01)**: `render_spans` (5 entries: screen row, first, end; 15 bytes taken from `str_buffer`)
  holds the spans of rows that have one in `render_sel` already: `SetHighlight` draws the selection first, then
  `CaretHighlight`, whose `CaretSpan` puts a span there when its row is taken. The renderer ORs the row's spans
  into its mask (`RenderSelectionMask`, the box's mask as scratch) and keeps a hash of them in `block_sel`
  (`$FF`, hash) so the row is drawn again only when they change. `_ColumnEdit` moved to page 4 for FIXED's room.
  More than 5 extra spans on screen: the rest aren't drawn.
- **Overlaps (2026-12-01)**: `CaretAll` (before each edit and copy) merges the table's entries that overlap or
  touch, the selection's included (an Alt+drag over a kept one, a caret at a selection's edge): each piece of text
  is edited once. The selection becomes its merged entry, anchor at its start (a backward one turns forward).
- **Enter (2026-12-01)**: Enter puts a line feed at each caret, or over each selection, as VS Code does.
  `CaretEdit` calls `ColCheckKey.any`, which takes a line feed; a column's `ColCheckKey` still turns it away
  (its lines would stop being lines). (A message box, such as the save's, takes Enter and Escape for itself.)
- **SGB fullscreen (2026-12-01)**: ROW ends with up to `SGBFS_ROW_SPANS` (2) more selections, (first, end) in
  characters in both text modes, from `render_spans` (src/sgb/display.asm's `FsSpans`, in the row's CRC too).
  CURSOR ends with the caret sprites that show (`CARET_SPRITE` on, `FsPlace`). The kernel keeps the spans in
  its Row (137 bytes now: they move with SCROLL and ROW_SAME). In 256x224, mouse.s's `FarSpans` turns columns into
  pixels from the row's own widths and calls `SelectRaster` (which moved to the resident part, the image full).
  In 512x448, char.s's `Select` paints them. `FarPresentCursor` (the resident part, `CharCursor`'s job too) puts the
  carets at OAM entries 120 on (the scroll bar uses 2 on). A third extra selection on one row isn't drawn there.
  Tests: test_sgb_text.cpp (Ctrl+D's spans, Alt+click's caret, in the model), text_replay.py (the real kernel in
  Mesen: 512x448 against its reference, 256x224 spans against rows' own selections).
- **Blinking (2026-12-02)**: `CaretBlink` (carets.asm) runs with the cursor's blink (editor.c) and when
  `PlaceCursor` shows it. Off, a caret sprite's y moves into its tile byte (always 0 while it shows), so no RAM is
  needed; on, it moves back. `CaretHighlight` clears y, x and tile, so an unused sprite isn't brought back. SGB
  fullscreen blinks for free: FsCursor sends only sprites with a y, and the cursor's change already sends CURSOR.
  Tests: test_igkb.cpp (sprites 4 and 5 off and on with sprite 0), test_sgb_text.cpp (CURSOR's tail empty, then back).
- Left: Enter in a column does nothing; large documents' window moves aren't handled (a window move drops the
  selection: `selecting` 0).
