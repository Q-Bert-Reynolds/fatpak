INCLUDE "src/fatpak.inc"

SECTION "Editor cursor vars", WRAM0
cursor_white:: DB;EditorInvertCursor's last argument, for theme changes

SECTION FRAGMENT "Editor ROM0", ROM0
;C functions (src/editor/editor.h)
;   EditorSetup
;   EditorShowCursor            a = show, uses tb_found_col/row
;   EditorInvertCursor          a = 1 for a white cursor (on selected text on DMG and SGB)

DEF CURSOR_SPRITE EQU 0

_EditorSetup::
  DISPLAY_OFF
  SET_DEFAULT_PALETTE
  call _ThemeApply
  CLEAR_SCREEN ' '
  call RenderSetup
  ld a, FONT_VWF
  call _SetFont

  ld a, %10000000;cursor is a 1 pixel vertical line on the left
  ld hl, _VRAM8000
  ld bc, 16
  call mem_SetVRAM
  ld c, CURSOR_SPRITE
  ld d, 0
  call gbdk_SetSpriteTile
  ld c, CURSOR_SPRITE
  ld d, OAMF_PAL1
  call gbdk_SetSpriteProp
  call OSKSetup
  ld a, KB_MODE_EDITOR
  TRAMPOLINE SetKeyboardMode
  call PadPressed;clear presses latched before the editor started

  DISPLAY_ON
  ret

_EditorInvertCursor::;a = 1 for a white cursor (0 black), as on a light theme
  ld [cursor_white], a
  ld b, a
  ld a, [_theme];DMG's dark theme inverts every shade, so the cursor's colour flips too
  and a
  jr z, .shade
  ldh a, [sys_info]
  and a, SYS_INFO_GBC | SYS_INFO_SGB;they keep DMG shades and change colours
  jr nz, .shade
  ld a, b
  xor a, 1
  ld b, a
.shade
  ld a, b
  and a
  ld a, DMG_PAL_BDLW
  jr z, .setPalette
  ld a, DMG_PAL_WLDB
.setPalette
  ldh [rOBP1], a
  ret

_FieldCaret::;the cursor sprite at a text field's caret (src/ui/panel.c's field_caret: screen row, 0 for none, and x)
  ld hl, _field_caret
  ld a, [hli]
  and a
  ret z
  add a, a
  add a, a
  add a, a
  add a, OAM_Y_OFS
  ld e, a
  ld a, [hl]
  add a, OAM_X_OFS
  ld d, a
  ld c, CURSOR_SPRITE
  jp gbdk_MoveSprite

;ModField (ABI 18, src/ui/panel.h): a = MOD_FIELD + n, e = the cursor's column (0xFF: none, nothing selected),
;d = the selection's other end. The field row's columns between them selected (field_sel, render_sel: NoHighlight
;keeps them), the cursor sprite at its column (field_caret: x the width of the row's text before it)
_ModuleAPIField::
  sub a, MOD_FIELD
  ld c, a
  ld a, [_panel_state]
  and a, PANEL_FIELDS
  dec a
  cp a, c
  ret c;not one of the panel's fields
  ld a, [_render_text_top]
  ld hl, _tb_rows
  add a, [hl]
  add a, c
  ld b, a
  push bc;b = its screen row, c = n
  ld a, e
  inc a
  jr z, .none
  push de
  ld a, [_tb_rows]
  add a, c
  call _RowAddress
  pop bc;c = the cursor's column, b = the other end
  push bc
  ld de, _buffer;the text before the cursor, measured
  inc c
  jr .count
.copy
    ld a, [hli]
    ld [de], a
    inc de
.count
    dec c
    jr nz, .copy
  xor a
  ld [de], a
  ld de, _buffer
  call _RenderTextWidth
  pop de
  pop bc
  push bc
  ld hl, _field_caret
  ld [hl], b
  inc hl
  ld [hl], a
  push de
  call _FieldCaret
  pop de
  ld a, d
  cp a, e
  jr nc, .select;e = the first column, d = the end
  ld d, e
  ld e, a
  jr .select
.none;the cursor goes if it's in this row
  ld hl, _field_caret
  ld a, [hl]
  cp a, b
  jr nz, .unselected
  ld [hl], 0
  ld de, 0
  ld c, CURSOR_SPRITE
  call gbdk_MoveSprite
.unselected
  ld de, 0
.select
  pop bc
  ld hl, _field_sel
  ld a, c
  add a, a
  add a, l
  ld l, a
  jr nc, .row
  inc h
.row
  ld [hl], e
  inc hl
  ld [hl], d
  ld l, b
  ld h, 0
  add hl, hl
  ld bc, _render_sel
  add hl, bc
  ld [hl], e
  inc hl
  ld [hl], d
  ret

_EditorShowCursor::;a = show
  and a
  jr z, .hide
  ld a, [_tb_found_row]
  cp a, $FF
  jr z, .hide
  ld hl, _render_text_top
  add a, [hl]
  add a, a
  add a, a
  ld e, a
  ld a, [_screen_cells];512x448's 56 rows: 4 lines a row (the fullscreen client's FsCursor reads it back)
  and a
  ld a, e
  jr nz, .cells
  add a, a
.cells
  add a, OAM_Y_OFS
  ld e, a;y
  push de
  ld a, [_tb_found_col]
  call RenderCursorX
  pop de
  add a, OAM_X_OFS
  ld d, a;x
  ld c, CURSOR_SPRITE
  jp gbdk_MoveSprite
.hide
  ld de, 0
  ld c, CURSOR_SPRITE
  jp gbdk_MoveSprite
