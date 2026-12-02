; Multiple selections (notes/MULTISELECT.md, step 3): Ctrl+D keeps the selection and selects the next instance of it
; too (FIND.MOD; src/editor/find.c's Find calls CaretPush before it, CaretFound after). The kept ones are in
; caret_table, in order, while the editor is selecting (InCarets); typing, Backspace, Delete, cut, copy and paste act
; on each of them and the selection (anchor, cursor) as one undo step, through column.asm's ColReplace. Then each is a
; caret, drawn with a sprite of its own (the cursor's is sprite 0). Plain movement, a click, Shift+arrows, SELECT ALL,
; a column, undo or another search drop them.
; C functions (src/editor/carets.h):
;   InCarets                    returns a = the kept selections, 0 if they're gone
;   CaretPush                   before FIND_NEXT: the selection kept (none, or a column: none are kept)
;   CaretFound                  after it: the new selection isn't kept twice (the search came round)
;   CaretHighlight              hides the caret sprites, then render_sel and the sprites for the kept ones
;   CaretEdit                   a = the key typed (Enter too), KEY_BACKSPACE, KEY_DELETE (cut), or 0: paste
;   CaretCopy                   returns a = 0 if they don't fit (the message shown)
;   CaretBlink                  a = show: the caret sprites blink with the cursor

DEF CARET_PAGE EQU 4

SECTION "Caret vars", WRAM0
_carets:: DB;the kept selections in caret_table, while selecting

FIXED "Carets"
_InCarets::
  ld a, [_selecting]
  and a, a
  ret z
  ld a, [_carets]
  ret
_CaretPush:: FAR_THUNK CaretPush
_CaretFound:: FAR_THUNK CaretFound
_CaretHighlight:: FAR_THUNK CaretHighlight
_CaretEdit:: FAR_THUNK CaretEdit
_CaretCopy:: FAR_THUNK CaretCopy
_CaretClick:: FAR_THUNK CaretClick
_CaretBlink:: FAR_THUNK CaretBlink

  PAGE CARET_PAGE

caret_table: DS (CARETS_MAX + 1) * 4;start, end (start <= end) of each, in order; and the selection's during an edit
caret_index: DB
caret_count: DB;the table's entries during an edit or a copy
caret_primary: DB;the selection's entry then; CaretHighlight's next sprite
caret_shift: DW;what the edits before this entry added (or took away, negative)

;a = an index, returns hl = its entry
CaretAt:
  add a, a
  add a, a
  ld hl, caret_table
  jp ColIndex

;returns de = the selection's start, bc = its end, z if there's none
CaretSelection:
  ld hl, _anchor
  ld a, [hli]
  ld d, [hl]
  ld e, a
  ld hl, _cursor
  ld a, [hli]
  ld b, [hl]
  ld c, a
  ld a, e
  sub a, c
  ld a, d
  sbc a, b
  jr c, .ordered
  push de
  push bc
  pop de
  pop bc
.ordered
  ld a, e
  cp a, c
  ret nz
  ld a, d
  cp a, b
  ret

;de = start, bc = end: an entry, in order; returns a = its index (the entries counted in _carets)
CaretInsert:
  push bc
  push de
  ld a, [_carets]
  ld b, a
  ld c, 0
.find;c = the first entry starting after de
  ld a, c
  cp a, b
  jr z, .found
  call CaretAt
  ld a, e
  sub a, [hl]
  inc hl
  ld a, d
  sbc a, [hl]
  jr c, .found
  inc c
  jr .find
.found
  ld a, b;the entries from c on move up one
  sub a, c
  add a, a
  add a, a
  jr z, .put
  push bc
  ld b, a
  ld a, [_carets]
  add a, a
  add a, a
  ld hl, caret_table - 1
  call ColIndex
  ld d, h
  ld e, l
  inc de
  inc de
  inc de
  inc de
.move
  ld a, [hld]
  ld [de], a
  dec de
  dec b
  jr nz, .move
  pop bc
.put
  ld a, c
  call CaretAt
  pop de
  call ColPut
  pop de
  call ColPut
  ld hl, _carets
  inc [hl]
  ld a, c
  ret

;a = an index: its entry taken out
CaretRemove:
  ld c, a
  call CaretAt
  ld d, h
  ld e, l
  inc hl
  inc hl
  inc hl
  inc hl
  ld a, [_carets]
  dec a
  ld [_carets], a
  sub a, c
  add a, a
  add a, a
  ret z
  ld b, a
.move
  ld a, [hli]
  ld [de], a
  inc de
  dec b
  jr nz, .move
  ret

;Ctrl+D, before FIND.MOD's FIND_NEXT: the selection kept, if there's room (none, or a column: none are kept)
CaretPush:
  ld a, [_selecting]
  and a, a
  jr z, .none
  call _InColumn
  and a, a
  jr nz, .none
  call CaretSelection
  jr z, .none
  ld a, [_carets]
  cp a, CARETS_MAX
  ret nc
  jp CaretInsert
.none
  xor a, a
  ld [_carets], a
  ret

;de = where Ctrl was held and clicked (src/keyboard/driver_mouse.asm): the selection, or the cursor, kept; a caret
;there (the selection, so a drag goes on from it). Clicking on a kept one takes it out
CaretClick:
  push de
  ld a, [_selecting]
  and a, a
  jr nz, .selection
  ld [_carets], a;none kept: the cursor's the selection
  ld hl, _cursor
  ld a, [hli]
  ld d, [hl]
  ld e, a
  ld hl, _anchor
  call ColPut
.selection
  call _InColumn
  and a, a
  jr z, .keep
  xor a, a
  ld [_carets], a
  ld [_column], a
  jr .click
.keep
  call CaretSelection
  ld a, [_carets]
  cp a, CARETS_MAX
  call c, CaretInsert
.click
  pop de
  ld hl, _anchor
  call ColPut
  ld hl, _cursor
  call ColPut
  ld a, 1
  ld [_selecting], a
;after it: the new selection, if it's kept already (the search came round to it), isn't kept twice
CaretFound:
  call CaretSelection
  ld a, [_carets]
  ld c, a
.each
  ld a, c
  and a, a
  ret z
  dec c
  ld a, c
  call CaretAt
  ld a, [hli]
  cp a, e
  jr nz, .each
  ld a, [hl]
  cp a, d
  jr nz, .each
  ld a, c
  jp CaretRemove

;the selection into the table (caret_primary), the entries that overlap or touch merged (each edit then acts on
;its text once; the selection is its merged entry), caret_count its entries, caret_index and caret_shift 0
CaretAll:
  call CaretSelection
  call CaretInsert
  ld [caret_primary], a
  xor a, a
.merge;a = an entry, merged with the next while they overlap
  ld [caret_index], a
  inc a
  ld hl, _carets
  cp a, [hl]
  jr nc, .merged
  dec a
  call CaretAt
  inc hl
  inc hl
  ld a, [hli];bc = its end
  ld c, a
  ld a, [hli]
  ld b, a
  ld a, [hli];de = the next's start
  ld e, a
  ld d, [hl]
  ld a, c
  sub a, e
  ld a, b
  sbc a, d
  jr c, .apart
  inc hl
  ld a, [hli];de = the next's end, the merged one's if it's further
  ld e, a
  ld d, [hl]
  ld a, c
  sub a, e
  ld a, b
  sbc a, d
  jr nc, .take
  ld a, [caret_index]
  call CaretAt
  inc hl
  inc hl
  call ColPut
.take
  ld a, [caret_index];the next taken out: the selection's (or one after it) moves down one
  inc a
  ld hl, caret_primary
  cp a, [hl]
  jr z, .down
  jr nc, .remove
.down
  dec [hl]
.remove
  call CaretRemove
  ld a, [caret_index]
  jr .merge
.apart
  ld a, [caret_index]
  inc a
  jr .merge
.merged
  ld a, [caret_primary];the selection: its merged entry
  call CaretAt
  ld a, [hli]
  ld e, a
  ld a, [hli]
  ld d, a
  push hl
  ld hl, _anchor
  call ColPut
  pop hl
  ld a, [hli]
  ld d, [hl]
  ld e, a
  ld hl, _cursor
  call ColPut
  ld a, [_carets]
  ld [caret_count], a
  xor a, a
  ld [caret_index], a
  ld [caret_shift], a
  ld [caret_shift+1], a
  ret

;col_pos and col_end from caret_index's entry and caret_shift, then ColPart
CaretLoad:
  ld a, [caret_index]
  call CaretAt
  ld a, [caret_shift]
  ld c, a
  ld a, [caret_shift+1]
  ld b, a
  ld a, [hli]
  ld e, a
  ld a, [hli]
  ld d, a
  push hl
  ld h, d
  ld l, e
  add hl, bc
  ld d, h
  ld e, l
  ld hl, col_pos
  call ColPut
  pop hl
  ld a, [hli]
  ld h, [hl]
  ld l, a
  add hl, bc
  ld d, h
  ld e, l
  ld hl, col_end
  call ColPut
  jp ColPart

;nc when caret_index has passed the last entry
CaretNext:
  ld hl, caret_index
  inc [hl]
  ld a, [hl]
  ld hl, caret_count
  cp a, [hl]
  ret

;each kept selection and the selection: what the key does (ColumnEdit's keys), from the first to the last, each
;moved by what the ones before it changed. Then each is a caret after what was typed, the cursor at the selection's
CaretEdit:
  call ColCheckKey.any
  ret z
  call CaretAll
.item
  call CaretLoad
  jr nz, .replace
  ld a, [col_key];a caret: Delete takes the character after it, Backspace the one before
  cp a, KEY_DELETE
  jr nz, .back
  call _tb_Length
  ld hl, col_end
  ld a, [hli]
  ld d, [hl]
  ld e, a
  ld a, e
  sub a, c
  ld a, d
  sbc a, b
  jr nc, .replace
  inc de
  ld hl, col_end
  call ColPut
  jr .replace
.back
  cp a, KEY_BACKSPACE
  jr nz, .replace
  ld a, d
  or a, e
  jr z, .replace
  dec de
  ld hl, col_pos
  call ColPut
.replace
  ld hl, col_end;caret_shift - the end, then + the new end
  ld a, [hli]
  ld d, [hl]
  ld e, a
  ld hl, caret_shift
  ld a, [hl]
  sub a, e
  ld [hli], a
  ld a, [hl]
  sbc a, d
  ld [hl], a
  call ColReplace
  ld hl, col_end
  ld a, [hli]
  ld d, [hl]
  ld e, a
  ld hl, caret_shift
  ld a, [hl]
  add a, e
  ld [hli], a
  ld a, [hl]
  adc a, d
  ld [hl], a
  ld a, [caret_index];the entry a caret there
  call CaretAt
  call ColPut
  call ColPut
  call CaretNext
  jr c, .item
  ld a, [caret_primary];the cursor at the selection's caret
  call CaretAt
  ld a, [hli]
  ld d, [hl]
  ld e, a
  ld hl, _anchor
  call ColPut
  ld hl, _cursor
  call ColPut
  ld a, [caret_primary]
  call CaretRemove
  ld a, 1
  ld [_selecting], a;(the kept ones last while selecting)
  ld [_modified], a
  ld [_dirty], a
  xor a, a;the line count is found again (Uncount)
  ld [_counted_pos], a
  ld [_counted_pos+1], a
  ld [_counted_lines], a
  ld [_counted_lines+1], a
  ret

;Ctrl+C: each selection's text, in order, joined by line feeds
CaretCopy:
  call CaretAll
  call _tb_ClipStart
.item
  call CaretLoad
  call _tb_ClipAppend
  and a, a
  jr z, .full
  call CaretNext
  jr nc, .done
  ld a, ASCII_LF
  call _tb_ClipChar
  and a, a
  jr nz, .item
.full
  call .done
  jp ColTooBig
.done
  ld a, [caret_primary]
  call CaretRemove
  ld a, 1
  ret

;hl = a position, de = a row's first drawn one, c = its characters: the position's column on the row, from 0 to c
CaretClip:
  ld a, l
  sub a, e
  ld l, a
  ld a, h
  sbc a, d
  jr c, .zero
  jr nz, .count
  ld a, l
  cp a, c
  ret c
.count
  ld a, c
  ret
.zero
  xor a, a
  ret

;de = start, bc = end (start < end): render_sel on the rows it's on; a row with one already: render_spans (src/ui/render.asm)
CaretSpan:
  ld hl, col_pos
  call ColPut
  ld d, b
  ld e, c
  call ColPut;col_end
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
  ld e, a
  ld a, [hli]
  ld d, a;de = the row's start
  ld a, [hli]
  ld c, a
  ld b, [hl];bc = the next's
  ld hl, col_end;ends before the row: done
  ld a, e
  sub a, [hl]
  inc hl
  ld a, d
  sbc a, [hl]
  ret nc
  ld hl, col_pos;starts after it: the next row
  ld a, [hli]
  sub a, c
  ld a, [hl]
  sbc a, b
  jr nc, .next
  push bc
  ld a, [_tb_nowrap];de = the row's first drawn position
  and a, a
  jr z, .based
  ld hl, _tb_left
  ld a, [hli]
  ld h, [hl]
  ld l, a
  add hl, de
  ld d, h
  ld e, l
.based
  ld a, [col_key]
  ld hl, _tb_row_counts
  call ColIndex
  ld c, [hl]
  ld hl, col_pos
  ld a, [hli]
  ld h, [hl]
  ld l, a
  call CaretClip
  ld b, a;the first column
  pop hl;the next row's start
  ld a, [col_end];ends in this row (before the next, or the text's last row)?
  sub a, l
  ld a, [col_end+1]
  sbc a, h
  jr c, .ends
  ld a, [_tb_end_row]
  ld hl, col_key
  cp a, [hl]
  jr z, .ends
  ld a, $FF;on to the right edge (the line feed or the wrap selected)
  jr .set
.ends
  ld hl, col_end
  ld a, [hli]
  ld h, [hl]
  ld l, a
  call CaretClip
  cp a, b
  jr z, .next
  jr c, .next
.set
  ld c, a
  ld a, [_bars]
  ld hl, col_key
  add a, [hl]
  ld e, a;the screen row
  add a, a
  ld hl, _render_sel
  call ColIndex
  ld a, [hli]
  cp a, [hl]
  dec hl
  jr z, .put;the row's first span
  ld hl, _render_spans;else one of its others, if there's room
  ld d, RENDER_SPANS
.free
  ld a, [hl]
  inc a
  jr z, .spare
  inc hl
  inc hl
  inc hl
  dec d
  jr nz, .free
  jr .next
.spare
  ld [hl], e
  inc hl
.put
  ld a, b
  ld [hli], a
  ld [hl], c
.next
  ld a, [col_key]
  inc a
  jp .row

;de = a caret's position: the next caret sprite (caret_primary) there, if it's on screen
CaretSprite:
  ld a, [caret_primary]
  cp a, CARET_SPRITE + CARETS_MAX
  ret nc
  xor a, a
.row;a = the row
  ld [col_key], a
  ld hl, _tb_rows
  cp a, [hl]
  ret nc
  ld a, [_tb_end_row]
  ld hl, col_key
  cp a, [hl]
  ret c
  ld a, [hl]
  add a, a
  ld hl, _tb_row_starts
  call ColIndex
  ld a, e;bc = the position - the row's start
  sub a, [hl]
  ld c, a
  inc hl
  ld a, d
  sbc a, [hl]
  ld b, a
  ret c;above the screen, or a row before this one
  inc hl
  ld a, e
  sub a, [hl]
  inc hl
  ld a, d
  sbc a, [hl]
  jr c, .found;before the next row's start
  ld a, [_tb_end_row]
  ld hl, col_key
  cp a, [hl]
  jr z, .found;(the text's end)
  ld a, [hl]
  inc a
  jr .row
.found
  ld a, [_tb_nowrap]
  and a, a
  jr z, .column
  ld hl, _tb_left
  ld a, c
  sub a, [hl]
  ld c, a
  inc hl
  ld a, b
  sbc a, [hl]
  ld b, a
  ret c;left of the screen
.column
  ld a, b
  and a, a
  ret nz;right of it
  ld a, [col_key]
  ld hl, _tb_row_counts
  call ColIndex
  ld a, [hl]
  cp a, c
  ret c
  ld a, [col_key];y, as EditorShowCursor's
  ld hl, _render_text_top
  add a, [hl]
  add a, a
  add a, a
  ld e, a
  ld a, [_screen_cells]
  and a, a
  ld a, e
  jr nz, .cells
  add a, a
.cells
  add a, OAM_Y_OFS
  ld e, a
  ld hl, _tb_found_row;x: RenderCursorX on this row
  ld a, [hl]
  push af
  ld a, [col_key]
  ld [hl], a
  push de
  ld a, c
  call RenderCursorX
  pop de
  add a, OAM_X_OFS
  ld d, a
  pop af
  ld [_tb_found_row], a
  ld hl, caret_primary
  ld c, [hl]
  inc [hl]
  push bc
  push de
  ld d, 0;the cursor's tile (src/editor/editor.asm)
  call gbdk_SetSpriteTile
  pop de
  pop bc
  jp gbdk_MoveSprite

;a = show: a caret sprite blinks off with its y kept as its tile (always the cursor's 0 while it shows), so the
;fullscreen client's FsCursor, which sends the sprites with a y, blinks them too
CaretBlink:
  ld e, a
  ld hl, oam_buffer + 4 * CARET_SPRITE
  ld bc, CARETS_MAX << 8
.sprite
  ld a, [hl]
  and a, a
  jr z, .off
  dec e
  inc e
  jr nz, .next;shows
  ld [hl], c
  inc l
  inc l
  ld [hld], a
  dec l
  jr .next
.off
  dec e
  inc e
  jr z, .next;(or unused)
  inc l
  inc l
  ld a, [hl];the kept y: 0 if unused
  ld [hl], c
  dec l
  dec l
  ld [hl], a
.next
  ld a, l
  add a, 4
  ld l, a
  dec b
  jr nz, .sprite
  ret

;SetHighlight: the caret sprites hidden (CaretBlink's kept y too), then the kept selections drawn (before the
;selection's own)
CaretHighlight:
  ld hl, oam_buffer + 4 * CARET_SPRITE
  ld b, CARETS_MAX
  xor a, a
.hide
  ld [hli], a
  ld [hli], a
  ld [hli], a
  inc l
  dec b
  jr nz, .hide
  call _InCarets
  and a, a
  ret z
  ld [caret_count], a
  xor a, a
  ld [caret_index], a
  ld a, CARET_SPRITE
  ld [caret_primary], a
.item
  ld a, [caret_index]
  call CaretAt
  ld a, [hli]
  ld e, a
  ld a, [hli]
  ld d, a
  ld a, [hli]
  ld c, a
  ld b, [hl]
  ld a, e
  cp a, c
  jr nz, .span
  ld a, d
  cp a, b
  jr nz, .span
  call CaretSprite
  jr .next
.span
  call CaretSpan
.next
  call CaretNext
  jr c, .item
  ret

  END_PAGE
