# Multiple selections

Column selection and multiple carets are implemented. Ctrl+D first selects the word at
the cursor, then adds successive matches. The primary range uses `anchor`/`cursor`; up
to eight additional ranges live in `caret_table`.

## Controls

| Input | Action |
| --- | --- |
| Ctrl+D | Select the current word, or add the next case-insensitive match |
| Alt+Shift+arrows | Extend a column selection |
| Alt+Shift+drag | Draw a column selection |
| Alt+click | Add a caret; click a kept caret again to remove it |
| Alt+drag | Add a selection |
| Plain arrow or click | Return to one caret |

Ctrl+D uses FIND.MOD (`FIND_NEXT`) without opening a prompt. It wraps without adding an
already-kept match and updates the last search for F3. Words contain letters, digits,
Latin-1 letters and `_`. Selections longer than 40 characters or containing control
characters are not used as search text.

## Editing

Typing, Tab, Backspace, Delete, cut and paste apply to every range as one undo step.
Copy joins the selected pieces with line feeds; paste distributes clipboard lines across
the ranges. Enter inserts a line feed at each ordinary caret or selection; it does
nothing in column mode.

`src/editor/column.asm` supplies shared replacement operations. Keyboard column
selection stores its two columns separately, so short intervening lines do not narrow
the block. Backspace and Delete skip lines too short to reach the column.

`src/editor/carets.asm` keeps extra ranges sorted and merges touching or overlapping
ranges before editing or copying, so each piece is changed once. Edits run from first to
last with a running position adjustment. Afterwards, selections become carets. Plain
movement, Shift+arrows, Select All, starting a column, undo or another search clears the
extra ranges.

## Rendering and limits

`render_sel` supplies one highlight per row. `render_spans` supplies up to five extra
spans across the visible screen. Extra carets use sprites 4–11 and blink with the main
cursor. A zero-width column shows only the main caret.

SGB fullscreen sends up to two extra spans per row in ROW and visible caret sprites in
CURSOR. The raster kernel derives pixel boundaries from row widths; the character kernel
paints selected cells. Additional spans beyond those limits are not drawn.

Large-document window moves clear the selection; multiple ranges are not maintained
across windows. Physical Alt+Shift mouse gestures still need a hardware check; automated
tests set the modifier state directly.

## Related implementation

Moving the browser to BROWSER.MOD and filename prompts to NAME.MOD made room for these
features. Browser state stays in the host's `BrowseContext` across module calls; the
browser handles its list and menu, then yields for operations that need another module.
See [MODULES.md](MODULES.md).

## Verification

`tests/test_igkb.cpp` covers Ctrl+D, edits, mouse gestures, spans and caret blinking.
`tests/test_sgb_text.cpp` checks fullscreen spans and CURSOR payloads;
`tests/sgb/text_replay.py` checks real SNES rendering in Mesen.
