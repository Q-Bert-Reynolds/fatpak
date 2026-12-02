; Column selection (notes/MULTISELECT.md, step 2): Alt+Shift+arrows, or Alt+Shift with a click and drag
; (src/keyboard/driver_mouse.asm), select the same columns of every line from the anchor's to the cursor's.
; Columns count characters from the line's start: in the proportional font they don't line up on screen, as in
; other editors' column modes on proportional text. A line shorter than the block has what it has. Typing,
; Backspace, Delete, cut and paste act on each line, top to bottom, as one undo step.
; In asm for size (the C was 2 KB), resident but for ColumnMove and ColumnHighlight (on the pages with room); its
; scratch is in wram.asm, after str_buffer.
; C functions (src/editor/column.h):
;   InColumn                    returns a = the column mode, 0 if nothing is selected
;   ColumnMove                  a = KEY_LEFT, KEY_RIGHT, KEY_UP or KEY_DOWN (Alt+Shift+arrows)
;   ColumnHighlight             render_sel from the block
;   ColumnCopy                  returns a = 0 if it doesn't fit (the message shown)
;   ColumnEdit                  a = the key typed, KEY_BACKSPACE, KEY_DELETE (cut), or 0: paste

SECTION "Column vars", WRAM0
_column:: DB;0, COLUMN_KEYS (_col_a and _col_c are the anchor's and cursor's columns) or COLUMN_MOUSE (a drag: the
           ;anchor's and cursor's own, ColCorners)
_col_a:: DB
_col_c:: DB;(after _col_a: ColBlock)

DEF COLUMN_DRAW_PAGE EQU 6;ColumnHighlight
DEF COLUMN_MOVE_PAGE EQU 11;ColumnMove
DEF COLUMN_EDIT_PAGE EQU 4;ColumnEdit (FIXED's full)

FIXED "Column"

_ColumnMove:: FAR_THUNK ColumnMove
_ColumnHighlight:: FAR_THUNK ColumnHighlight

_InColumn::;(every way into a selection sets _column: Shift+arrows, Select All, ModGoto, a click)
  ld a, [_selecting]
  and a, a
  ret z
  ld a, [_column]
  ret

;de = pos, z if it's at its line's end (a line feed or the text's end), keeps de
ColAtEnd:
  call _tb_Length
  ld a, e
  sub a, c
  ld a, d
  sbc a, b
  jr nc, .end
  call _tb_GetChar
  cp a, ASCII_LF
  ret
.end
  xor a, a
  ret

;de = pos, b = columns: de moved on by them, or to the line's end if it comes first
ColAt:
  inc b
.loop
  dec b
  ret z
  push bc
  call ColAtEnd
  pop bc
  ret z
  inc de
  jr .loop

;de = pos, returns its line's end in de, z
ColLineEnd:
  call ColAtEnd
  ret z
  inc de
  jr ColLineEnd

;hl = a position's address, returns its column in a (255 at most)
ColColumn:
  ld a, [hli]
  ld d, [hl]
  ld e, a
  push de
  call _tb_LineStart
  pop hl
  ld a, l
  sub a, c
  ld l, a
  ld a, h
  sbc a, b
  ld a, l
  ret z
  ld a, 255
  ret

;_col_a and _col_c from the anchor and cursor while the mouse drags
ColCorners:
  ld a, [_column]
  cp a, COLUMN_MOUSE
  ret nz
  ld hl, _anchor
  call ColColumn
  ld [_col_a], a
  ld hl, _cursor
  call ColColumn
  ld [_col_c], a
  ret

;de stored at hl, hl after it
ColPut:
  ld [hl], e
  inc hl
  ld [hl], d
  inc hl
  ret

;the block: col_lo, col_hi, col_down, col_first and col_start (its first line's start), col_last, col_lines
ColBlock:
  call ColCorners
  ld hl, _col_a
  ld a, [hli]
  ld b, [hl]
  cp a, b
  jr c, .ordered
  ld c, a
  ld a, b
  ld b, c
.ordered
  ld hl, col_lo
  ld [hli], a
  ld [hl], b
  ld hl, _cursor
  ld a, [hli]
  ld d, [hl]
  ld e, a
  ld hl, _anchor
  ld a, [hli]
  ld h, [hl]
  ld l, a
  ld a, l
  sub a, e
  ld a, h
  sbc a, d
  sbc a, a
  ld [col_down], a
  jr nz, .top;the anchor is above
  push hl
  push de
  pop hl
  pop de
.top;hl = the top corner, de = the bottom one
  push hl
  call _tb_LineStart
  ld d, b
  ld e, c
  ld hl, col_last
  call ColPut
  pop de
  call _tb_LineStart
  ld d, b
  ld e, c
  ld hl, col_first
  call ColPut
  call ColPut;col_start
  ld a, [hli];col_last
  ld b, [hl]
  ld c, a
  call _tb_CountLines
  ld d, b
  ld e, c
  ld hl, col_lines
  jr ColPut

;col_pos and col_end on the line at col_start, then ColPart
ColRange:
  ld hl, col_start
  ld a, [hli]
  ld d, [hl]
  ld e, a
  ld hl, col_lo
  ld b, [hl]
  call ColAt
  ld hl, col_pos
  call ColPut
  ld hl, col_lo
  ld a, [hli]
  ld b, a
  ld a, [hl]
  sub a, b
  ld b, a
  call ColAt
  ld hl, col_end
  call ColPut
  ;fall through

;returns de = col_pos, bc = col_end - col_pos, z if it's 0
ColPart:
  ld hl, col_pos
  ld a, [hli]
  ld e, a
  ld a, [hli]
  ld d, a
  ld a, [hli];col_end
  sub a, e
  ld c, a
  ld a, [hl]
  sbc a, d
  ld b, a
  or a, c
  ret

;nz and col_start on the next line (col_lines counted down), de = the line feed before it; z if there's none
ColNextLine:
  ld hl, col_lines
  ld a, [hli]
  or a, [hl]
  ret z
  dec hl
  ld a, [hl]
  sub a, 1
  ld [hli], a
  jr nc, .counted
  dec [hl]
.counted
  ld hl, col_end
  ld a, [hli]
  ld d, [hl]
  ld e, a
  call ColLineEnd
  push de
  inc de
  ld hl, col_start
  call ColPut
  pop de
  or a, 1
  ret

;a = a column, de = a row's first column, c = its characters: the column on the row, from 0 to c
ColClip:
  ld l, a
  ld a, d
  and a, a
  jr nz, .before
  ld a, l
  sub a, e
  jr c, .before
  cp a, c
  ret c
  ld a, c
  ret
.before
  xor a, a
  ret

;a = an index, hl = an array: hl = the address
ColIndex:
  add a, l
  ld l, a
  adc a, h
  sub a, l
  ld h, a
  ret

;Ctrl+C: each line's columns, joined by line feeds, returns a = 0 if they don't fit
_ColumnCopy::
  call ColBlock
  call _tb_ClipStart
.line
  call ColRange
  call _tb_ClipAppend
  and a, a
  jr z, ColTooBig
  call ColNextLine
  ld a, 1
  ret z
  ld bc, 1
  call _tb_ClipAppend;the line feed
  and a, a
  jr nz, .line
ColTooBig:;the message, returns a = 0
  ld de, S_TOO_BIG_TO_COPY
  call _Str
  ld d, b
  ld e, c
  call _ShowMessage__far
  xor a, a
  ret

;undo_join for the next undo record: the block's first edit starts an undo step, the others join it
ColJoin:
  ld hl, col_join
  ld a, [hl]
  ld [_undo_join], a
  ld [hl], 1
  ret

;a = a character inserted at col_end, which moves past it; z if the text is full
ColInsert:
  ld b, a
  ld hl, col_end
  ld a, [hli]
  ld d, [hl]
  ld e, a
  ld a, b
  call _tb_Insert
  and a, a
  ret z
  ld hl, col_end
  inc [hl]
  ret nz
  inc hl
  inc [hl]
  ret

;returns de = col_clip, carry if it's before the clipboard's end
ColClipLeft:
  ld hl, col_clip
  ld a, [hli]
  ld e, a
  ld a, [hli]
  ld d, a
  ld a, e
  sub a, [hl]
  inc hl
  ld a, d
  sbc a, [hl]
  ret

;a = a key: col_key, col_clip and col_clip_length (Ctrl+V's: the clipboard), col_join and undo_merge for a new
;undo step; z if it does nothing: a line feed (but at .any) or a key that isn't typed, or a paste with the clipboard
;empty
ColCheckKey:
  cp a, ASCII_LF;(a column's lines stay lines)
  jr z, .no
.any;CaretEdit's: Enter too
  ld [col_key], a
  and a, a
  jr z, .ok
  cp a, ASCII_LF
  jr z, .ok
  cp a, KEY_BACKSPACE
  jr z, .ok
  cp a, ASCII_TAB
  jr z, .ok
  cp a, $20;a space
  jr c, .no
  cp a, KEY_LEFT
  jr c, .ok;(and KEY_DELETE)
  cp a, $A0
  jr nc, .ok
.no
  xor a, a
  ret
.ok
  call _tb_ClipLength
  ld hl, col_clip
  xor a, a
  ld [hli], a
  ld [hli], a
  ld [hl], c;col_clip_length
  inc hl
  ld [hl], b
  xor a, a
  ld [col_join], a
  ld [_undo_merge], a
  ld a, [col_key]
  or a, b
  or a, c
  ret;(z: paste with nothing to paste)

;[col_pos, col_end) replaced by col_key's character, or by nothing (KEY_BACKSPACE, KEY_DELETE), or by the clipboard's
;next line (0), each change an undo record joined to the block's first (ColJoin); col_end after what was put there
ColReplace:
  call ColPart
  jr z, .insert
  call ColJoin
  push de
  push bc
  call _UndoDeleting
  pop bc
  pop de
  call _tb_DeleteRange
.insert
  ld hl, col_pos
  ld a, [hli]
  ld d, [hl]
  ld e, a
  inc hl
  call ColPut;col_end
  ld a, [col_key]
  and a, a
  jr nz, .key
.clip;the clipboard's line
  call ColClipLeft
  jr nc, .wrap
  inc de
  ld hl, col_clip
  call ColPut
  dec de
  call _tb_ClipGet
  cp a, ASCII_LF
  jr z, .wrap
  call ColInsert
  jr nz, .clip
.wrap;at the clipboard's end, its first line next
  call ColClipLeft
  jr c, .inserted
  xor a, a
  ld [col_clip], a
  ld [col_clip+1], a
  jr .inserted
.key
  cp a, KEY_BACKSPACE
  jr z, .inserted
  cp a, KEY_DELETE
  call nz, ColInsert
.inserted
  call ColPart
  ret z
  call ColJoin
  call _UndoInserted
  ret

_ColumnEdit:: FAR_THUNK ColumnEdit

  PAGE COLUMN_DRAW_PAGE

;render_sel from the block, for each row on screen
ColumnHighlight:
  call ColBlock
  ld hl, _tb_row_starts
  ld a, [hli]
  ld d, [hl]
  ld e, a
  call _tb_LineStart
  ld d, b
  ld e, c
  ld hl, col_start;the row's line
  call ColPut
  xor a, a
.row;a = the row
  ld [col_key], a
  ld hl, _tb_rows
  cp a, [hl]
  ret nc
  ld a, [_tb_end_row];past the text's end ($FF: not on screen)
  ld hl, col_key
  cp a, [hl]
  ret c
  ld a, [hl]
  add a, a
  ld hl, _tb_row_starts
  call ColIndex
  ld a, [hli]
  ld d, [hl]
  ld e, a
  ld a, [col_key]
  and a, a
  jr z, .line
  dec de
  call _tb_GetChar
  inc de
  cp a, ASCII_LF
  jr nz, .line
  ld hl, col_start;a new line
  call ColPut
.line;de = the row's start
  ld hl, col_start
  ld a, [hli]
  ld c, a
  ld a, [hli]
  ld b, a;bc = its line's
  ld a, [hli];col_last: past it, done
  sub a, c
  ld a, [hl]
  sbc a, b
  ret c
  ld hl, col_first;before it: the next row
  ld a, c
  sub a, [hl]
  inc hl
  ld a, b
  sbc a, [hl]
  jr c, .next
  ld a, e;de = the row's first column: its start - the line's, + tb_left
  sub a, c
  ld e, a
  ld a, d
  sbc a, b
  ld d, a
  ld a, [_tb_nowrap]
  and a, a
  jr z, .columns
  ld hl, _tb_left
  ld a, [hli]
  ld h, [hl]
  ld l, a
  add hl, de
  ld d, h
  ld e, l
.columns
  ld a, [col_key]
  ld hl, _tb_row_counts
  call ColIndex
  ld c, [hl]
  ld a, [col_lo]
  call ColClip
  ld b, a
  ld a, [col_hi]
  call ColClip
  cp a, b
  jr z, .next
  jr c, .next
  ld c, a
  ld a, [_bars]
  ld hl, col_key
  add a, [hl]
  add a, a
  ld hl, _render_sel
  call ColIndex
  ld a, b
  ld [hli], a
  ld [hl], c
.next
  ld a, [col_key]
  inc a
  jp .row

  PAGE COLUMN_MOVE_PAGE

;Alt+Shift+arrows: a column selection from the cursor, or the cursor's corner moved
ColumnMove:
  ld [col_key], a
  call _InColumn
  and a, a
  jr nz, .on
  ld [_carets], a;(no kept selections in a column)
  inc a
  ld [_selecting], a
  ld hl, _cursor
  ld a, [hli]
  ld [_anchor], a
  ld a, [hl]
  ld [_anchor+1], a
  ld a, COLUMN_MOUSE;its columns from the positions, once
  ld [_column], a
.on
  call ColCorners
  ld a, COLUMN_KEYS
  ld [_column], a
  ld hl, _cursor
  ld a, [hli]
  ld d, [hl]
  ld e, a
  call _tb_LineStart
  ld d, b
  ld e, c
  ld hl, _col_c
  ld a, [col_key]
  sub a, KEY_LEFT
  jr nz, .right
  or a, [hl]
  jr z, .place
  dec [hl]
  jr .place
.right
  dec a
  jr nz, .up
  inc [hl]
  jr nz, .place
  dec [hl]
  jr .place
.up
  dec a
  jr nz, .down
  ld a, d
  or a, e
  jr z, .place
  dec de
  call _tb_LineStart
  ld d, b
  ld e, c
  jr .place
.down
  push de
  call ColLineEnd
  call _tb_Length
  ld a, e
  sub a, c
  ld a, d
  sbc a, b
  pop hl
  inc de
  jr c, .place;a line after it
  ld d, h
  ld e, l
.place
  ld a, [_col_c]
  ld b, a
  call ColAt
  ld hl, _cursor
  call ColPut
  ld a, 1
  ld [_moved], a
  ld [_redraw], a
  ret

  PAGE COLUMN_EDIT_PAGE

;on each line: the columns replaced by the key typed, deleted (KEY_DELETE; or the character after them if there are
;none), deleted or the character before them (KEY_BACKSPACE), or replaced by the clipboard's next line (0, Ctrl+V:
;its lines in turn, so one line goes on every line). Then a column of no width after what was typed
ColumnEdit:
  call ColCheckKey
  ret z
  call ColBlock
  ld a, COLUMN_KEYS
  ld [_column], a
.line
  call ColRange
  jr nz, .delete
  ld a, [col_key];no columns: Delete takes the character after, Backspace the one before if the line reaches
  cp a, KEY_DELETE
  jr nz, .back
  call ColAtEnd
  jr z, .delete
  inc de
  ld hl, col_end
  call ColPut
  jr .delete
.back
  cp a, KEY_BACKSPACE
  jr nz, .delete
  ld a, [col_lo]
  and a, a
  jr z, .delete
  ld b, a
  ld hl, col_start
  ld a, e
  sub a, [hl]
  ld c, a
  inc hl
  ld a, d
  sbc a, [hl]
  jr nz, .delete
  ld a, c
  cp a, b
  jr nz, .delete
  dec de
  ld hl, col_pos
  call ColPut
.delete
  call ColReplace
  call ColNextLine
  jr nz, .line
  ld hl, col_lo;the new column: after what was typed or pasted on the last line, or one back for a Backspace
  ld a, [col_key]
  cp a, KEY_BACKSPACE
  ld a, [hli]
  jr nz, .grow
  cp a, [hl]
  jr nz, .grow
  and a, a
  jr z, .grow
  dec a
  jr .set
.grow
  ld b, a
  ld hl, col_pos
  ld a, [col_end]
  sub a, [hl]
  add a, b
.set
  ld hl, _col_a
  ld [hli], a
  ld [hl], a
  ld b, a
  ld hl, col_first
  ld a, [hli]
  ld d, [hl]
  ld e, a
  call ColAt
  push de
  ld a, [_col_a]
  ld b, a
  ld hl, col_start
  ld a, [hli]
  ld d, [hl]
  ld e, a
  call ColAt
  pop hl;hl = the top corner, de = the bottom one
  ld a, [col_down]
  and a, a
  jr nz, .corners
  push hl
  push de
  pop hl
  pop de
.corners
  ld a, l
  ld [_anchor], a
  ld a, h
  ld [_anchor+1], a
  ld hl, _cursor
  call ColPut
  xor a, a;the line count is found again (Uncount)
  ld [_counted_pos], a
  ld [_counted_pos+1], a
  ld [_counted_lines], a
  ld [_counted_lines+1], a
  inc a
  ld [_modified], a
  ld [_dirty], a
  ret

  END_PAGE
