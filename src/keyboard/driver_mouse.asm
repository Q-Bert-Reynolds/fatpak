IF !DEF(SYS_INFO_SGBFS)
DEF SYS_INFO_SGBFS EQU %00000100 ; (src/gbdk.asm's: fullscreen terminal active)
ENDC
DEF IGKB_POINTER_TILE EQU 122
DEF IGKB_POINTER_TIMEOUT EQU 120; two seconds at 60 Hz
DEF IGKB_DOUBLE_TIMEOUT EQU 24; 400 ms between presses

IF !DEF(SNES_MOUSE_DRIVER) ; (the SNES mouse driver has its reports whole: IGKBMouseReport)
; Mouse firmware: $40|buttons|signs, $80|abs(x), $80|abs(y).
; A header can restart an incomplete packet; idle zero bytes do not advance it.
IGKBMouseByte:
  bit 7, a
  jr nz, .move
  bit 6, a
  ret z
  ld [igkb_flags], a
  ld a, 1
  ld [igkb_packet], a
  ret
.move
  and $7F
  ld b, a
  ld a, [igkb_packet]
  cp 1
  jp z, .x
  cp 2
  ret nz
  xor a
  ld [igkb_packet], a
  ld a, [igkb_flags]
  bit 5, a
  ld a, b
  jr nz, .yPos
  cpl
  inc a
.yPos
  ld e, a
  ld a, [_mouse_y]
  call .add
  cp 144
  jr c, .yStore
  ld a, 143
.yStore
  ld [_mouse_y], a
  ld a, [igkb_dx]
  ld e, a
  ld a, [_mouse_x]
  call .add
  cp 160
  jr c, .xStore
  ld a, 159
.xStore
  ld [_mouse_x], a
  jr IGKBMouseReport
.x
  ld a, b
  ld [igkb_dx], a
  ld a, [igkb_flags]
  bit 4, a
  ld a, b
  jr nz, .xPos
  cpl
  inc a
.xPos
  ld [igkb_dx], a
  ld a, 2
  ld [igkb_packet], a
  ret
.add; A + signed E, saturated at 0..255
  bit 7, e
  jr z, .positive
  add e
  ret c
  xor a
  ret
.positive
  add e
  ret nc
  ld a, 255
  ret
ENDC

IGKBMouseReport:
  ld a, [igkb_flags]
  and 7
  ld b, a
  ld a, [_mouse_buttons]
  xor b
  and b
  ld c, a; newly pressed buttons
  ld a, b
  ld [_mouse_buttons], a
  push bc
  call IGKBFullscreen
  jr nz, .noPointer ; fullscreen: the SNES draws it, VRAM is the transport's
  ; Tile 122 is in the unused gap between the DMG text blocks. It is
  ; also free in GBC bank 0, and does not borrow either existing sprite tile.
  xor a
  ldh [rVBK], a
  ld hl, IGKBPointerTile
  ld de, _VRAM8000 + IGKB_POINTER_TILE*16
  ld bc, 16
  call mem_CopyVRAM
  pop bc
  ld a, IGKB_POINTER_TIMEOUT
  ld [igkb_timeout], a
  ld hl, oam_buffer+8
  ld a, [_mouse_y]
  add 16
  ld [hli], a
  ld a, [_mouse_x]
  add 8
  ld [hli], a
  ld [hl], IGKB_POINTER_TILE
  inc hl
  ld [hl], 0; palette 0: independent of insertion cursor inversion
  jp IGKBMouseAction
.noPointer
  pop bc
  ld a, IGKB_POINTER_TIMEOUT
  ld [igkb_timeout], a
  jp IGKBMouseAction


; Age visibility and the double-click window once per displayed frame.
IGKBFullscreen:;nz in the SGB's fullscreen
  ldh a, [sys_info]
  and SYS_INFO_SGBFS
  ret

IGKBMouseFrame:
  di
  ld a, [_render_frames]
  ld e, a
  ld a, [_render_frames+1]
  ld d, a
  ei
  ld hl, igkb_tick
  ld a, e
  sub [hl]
  ld b, a
  ld [hl], e
  inc hl
  ld a, d
  sbc [hl]
  ld [hl], d
  and a
  ld a, 255
  jr nz, .elapsed
  ld a, b
.elapsed
  ld b, a
  ld hl, igkb_double
  call .age
  ld hl, igkb_timeout
  call .age
  ld a, [hl]
  and a
  jr nz, .service
  ld [oam_buffer+8], a
  jr .service
.age
  ld a, [hl]
  sub b
  jr nc, .store
  xor a
.store
  ld [hl], a
  ret
.service
  jp IGKBMouseNavigate

; Browser reports select a row in one event. Menu navigation waits for
; consumption and confirms the requested row before performing an action.
IGKBMouseAction:
  ld a, [_render_box_top]
  cp $FF
  jp nz, .menu
  call ScrollBarHit ; the scroll bar's press or drag, not the text's (src/ui/scrollbar.asm)
  ret c
  ld a, [_mouse_y] ; a click on the find bar's close button is KEY_CLOSE (src/editor/editor.asm's FieldClick)
  call MouseRow
  call FieldClick
  ld a, KEY_CLOSE
  jp c, KBHandleEditorKey
  ld a, [_module_busy] ; a module's own screen (2 is BROWSER.MOD's list: clicks are the browser's)
  dec a
  ret z
  ld a, [_render_text]
  and a
  jp z, .browser
  bit 1, c
  ld a, KEY_MENU
  jp nz, KBHandleEditorKey
  ld a, [_mouse_buttons]
  bit 0, a
  ret z
  ld a, [_mouse_y]
  call MouseRow
  ld hl, _render_text_top
  sub [hl]
  ld hl, _tb_rows
  cp [hl]
  ret nc
  push bc
  ld hl, _mouse_x
  ld e, [hl]
  call _PosAtX__far
  ld d, b
  ld e, c
  pop bc
  bit 0, c
  jr z, .drag
  ld a, [kb_modifiers];as VS Code's: Alt + a click adds a caret, and a drag a selection (src/editor/carets.asm)
  and a, KB_MOD_ALT | KB_MOD_SHIFT
  cp a, KB_MOD_ALT
  jr nz, .press
  call _CaretClick
  jr .moved
.press
  cp a, KB_MOD_ALT | KB_MOD_SHIFT;Alt + Shift + a click and drag: a column selection from the click (column.asm)
  ld a, COLUMN_MOUSE
  jr z, .column
  xor a, a
.column
  ld [_column], a
  ld h, a
  xor a, a
  ld [_carets], a;a click drops the kept selections
  or a, h
  jr nz, .anchor
  ld a, [kb_modifiers];Shift + a click extends the selection from the cursor (the editor keeps the anchor there)
  and a, KB_MOD_SHIFT
  jr nz, .drag
.anchor
  xor a, a
  ld [_selecting], a
  ld hl, _anchor
  ld [hl], e
  inc hl
  ld [hl], d
  jr .cursor
.drag
  ld a, 1
  ld [_selecting], a
.cursor
  ld hl, _cursor
  ld [hl], e
  inc hl
  ld [hl], d
.moved
  ld a, 1
  ld [_moved], a
  ld [_redraw], a
  ret
.menu
  ld [igkb_box], a
  ld a, c
  and 3
  jr nz, .hit
  ld a, [igkb_action]
  and a
  ret nz
.hit
  ld a, [_mouse_x]
  ld hl, _render_box_x
  sub [hl]
  ld hl, _render_box_w
  cp [hl]
  jr nc, .outside
  ld a, [_mouse_y]
  call MouseRow
  ld hl, _render_box_top
  sub [hl]
  and a
  jr z, .outside
  ld hl, _render_box_rows
  inc a
  cp [hl]
  jr nc, .outside
  dec a
  ld [igkb_target], a
  ld a, [_render_box_sel]
  cp $FF
  jr z, .confirm; message boxes have no selection
  ld a, [igkb_target]
  ld hl, _render_box_first
  cp [hl]
  ret c
  bit 0, c
  ld a, KEY_ENTER
  jr nz, .schedule
  ; Releases must not erase a click still waiting for its navigation.
  ld a, [igkb_action]
  and a
  ret nz
  xor a
  jr .schedule
.confirm
  bit 0, c
  ld a, KEY_ENTER
  jp nz, KBHandleEditorKey
  ret
.outside
  bit 0, c
  ret z
  xor a
  ld [igkb_nav], a
  ld [igkb_action], a
  ld a, KEY_ESCAPE
  jp KBHandleEditorKey
.browser
  ld a, c
  and 3
  ret z; hovering leaves the browser selection alone
  ld a, [_mouse_y]
  call MouseRow
  and a
  ret z
  ld hl, _screen_rows ; (rows 1 to screen_rows - 2: the header and status bar aside)
  inc a
  cp [hl]
  ret nc
  dec a
  ld [igkb_target], a
  ; Browser text rows are stored at row-1; an empty row has no name.
  dec a
  call RenderRowAddress
  ld de, tile_buffer+1
  add hl, de
  ld a, [hl]
  and a
  ret z
  cp ' '
  ret z
  ld a, $FF
  ld [igkb_box], a
  bit 1, c
  jr z, .left
  xor a
  ld [igkb_double], a
  ld a, KEY_MENU
  jr .schedule
.left
  ld a, [igkb_target]
  ld hl, igkb_last_row
  cp [hl]
  ld [hl], a
  jr nz, .first
  ld a, [igkb_double]
  and a
  jr z, .first
  xor a
  ld [igkb_double], a
  ld a, KEY_ENTER
  jr .schedule
.first
  ld a, IGKB_DOUBLE_TIMEOUT
  ld [igkb_double], a
  xor a; single click only selects
.schedule
  ld [igkb_action], a
  ld a, 1
  ld [igkb_nav], a
  jp IGKBMouseNavigate

IGKBMouseNavigate:
  ld a, [igkb_nav]
  and a
  ret z
  ld a, [kb_event_read]
  ld hl, kb_event_write
  cp [hl]
  ret nz
  ld a, [igkb_box]
  ld hl, _render_box_top
  cp [hl]
  jr nz, .cancel; the menu changed before navigation completed
  cp $FF
  jr z, .browser
  ld a, [_render_box_sel]
  jr .target
.browser
  ld a, [_render_text]
  and a
  jr nz, .cancel
  ld a, [_module_busy] ; (2: BROWSER.MOD, the browser)
  dec a
  jr z, .cancel
  ld b, 1
  ld hl, _render_sel+3
.find
  ld a, [hli]
  inc hl
  cp $FF
  jr z, .found
  inc b
  ld a, b
  cp 17
  jr c, .find
  jr .cancel
.found
  ld a, [igkb_target]
  cp b
  jr z, .done
  add KEY_MOUSE_ROW-1
  jp KBHandleEditorKey
.target
  ld hl, igkb_target
  cp [hl]
  jr z, .done
  ld a, KEY_UP
  jp nc, KBHandleEditorKey
  ld a, KEY_DOWN
  jp KBHandleEditorKey
.done
  xor a
  ld [igkb_nav], a
  ld hl, igkb_action
  ld a, [hl]
  ld [hl], 0
  and a
  jp nz, KBHandleEditorKey
  ret
.cancel
  xor a
  ld [igkb_nav], a
  ld [igkb_action], a
  ret

IGKBPointerTile:
  INCBIN "img/ui_font.tiles", 16*16, 16

; A = a pointer y: its screen row (8 lines a row; 4 in fullscreen's 512x448 text, whose y is the row * 4)
MouseRow:
  srl a
  srl a
  push hl
  ld hl, _screen_cells
  bit 0, [hl]
  pop hl
  ret nz
  srl a
  ret
