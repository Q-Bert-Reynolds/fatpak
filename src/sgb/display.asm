; Independently linked at the renderer interval, with imports bound to this OS.
INCLUDE "src/hardware.inc"
INCLUDE "src/constants.asm"
INCLUDE "src/sgb/protocol.asm"
INCLUDE "build/sgb/host.inc"
SECTION "Terminal head", ROMX[$4000], BANK[1]
FsEntry:
  jp FsInit
  jp FsDraw
  jp FsRedraw
  jp FsBackground ; ModBackground (module ABI 13)
  jp FsInput
  jp FsInterrupt
  jp FsPalette
  jp FsText ; A = TEXT's mode (src/sgb/client.c's SGBText)
  jp FsExit ; back to the BIOS (SGBBOOT.MOD's exit): A = 0 once EXIT's page is ACKed

; Emitter: no command buffer in WRAM. Sequence zero keeps the page unpublished.
FsByte:
  push hl
  push af
  push af
  ldh a, [fs_write]
  ld l, a
  ldh a, [fs_write+1]
  ld h, a
.wait
  ldh a, [rSTAT]
  and STATF_BUSY
  jr nz, .wait
  pop af
  ld [hli], a
  ld a, l
  ldh [fs_write], a
  ld a, h
  ldh [fs_write+1], a
  pop af
  pop hl
  ret
FsBytes: ; HL bytes, B (nonzero) of them -> HL past them, B 0; keeps C and DE (FsByte's cost a run of them
  push de ; costs a frame of a key at 512x448, 2026-11-26)
  ldh a, [fs_write]
  ld e, a
  ldh a, [fs_write+1]
  ld d, a
.wait
  ldh a, [rSTAT]
  and STATF_BUSY
  jr nz, .wait
  ld a, [hli]
  ld [de], a
  inc de
  dec b
  jr nz, .wait
  ld a, e
  ldh [fs_write], a
  ld a, d
  ldh [fs_write+1], a
  pop de
  ret
FsBegin:
  ld a, 0
  ld hl, $8000
  call FsStore
  ld a, 3
  ldh [fs_write], a
  ld a, $80
  ldh [fs_write+1], a
  ret
FsStore: ; HL address, A byte, preserves DE/BC
  push af
.wait
  ldh a, [rSTAT]
  and STATF_BUSY
  jr nz, .wait
  pop af
  ld [hli], a
  ret
FsCRC: ; DE CRC, A byte; preserves BC/HL
  push hl
  xor d
  ld l, a
  ld h, HIGH(FsCRCHigh)
  ld a, [hl]
  xor e
  ld d, a
  inc h
  ld e, [hl]
  pop hl
  ret
FsHashRow: ; HL 64-byte source, DE CRC; BC clobbered
  ld a, 8
  ldh [fs_count], a
  ld b, HIGH(FsCRCHigh)
.loop
REPT 8
  ld a, [hli]
  xor d
  ld c, a
  ld a, [bc]
  xor e
  ld d, a
  inc b
  ld a, [bc]
  ld e, a
  dec b
ENDR
  ldh a, [fs_count]
  dec a
  ldh [fs_count], a
  jr nz, .loop
  ret
FsFlush:
  ldh a, [fs_write]
  ld c, a
  ldh a, [fs_write+1]
  sub $80
  ld b, a
  ld hl, -3
  add hl, bc
  ld b, h
  ld c, l
  ld a, b
  or c
  ret z
  ld hl, $8001
  ld a, c
  call FsStore
  ld a, b
  call FsStore
  inc bc
  inc bc
  ld de, $FFFF
  ldh a, [fs_seq]
  inc a
  jr nz, .seq
  inc a
.seq
  ldh [fs_seq], a
  call FsCRC
  ld hl, $8001
  ld b, HIGH(FsCRCHigh) ; FsCRC's, inline: to fs_write (the page read back cost most of a frame, 2026-11-26)
.crc
  ldh a, [rSTAT]
  and STATF_BUSY
  jr nz, .crc
  ld a, [hli]
  xor d
  ld c, a
  ld a, [bc]
  xor e
  ld d, a
  inc b
  ld a, [bc]
  ld e, a
  dec b
  ldh a, [fs_write]
  cp l
  jr nz, .crc
  ldh a, [fs_write+1]
  cp h
  jr nz, .crc
  ld a, e
  call FsStore
  ld a, d
  call FsStore
  ld a, 1
  ldh [fs_pending], a
  ld hl, $8000
  ldh a, [fs_seq]
  call FsStore ; commit last
  ldh [fs_committed], a
  ld a, 2
  call FsLog
FsWait:
  ld a, 8
  call FsLog
  ld a, [_render_frames]
  ld b, a
.wait
  push bc
  call FsPoll
  ldh a, [fs_pending]
  and a
  jr nz, .notAcknowledged
  pop bc
  jp FsBegin
.notAcknowledged
  ld a, [kb_event_write]
  inc a
  and 15
  ld hl, kb_event_read
  cp [hl]
  jr nz, .inputSpace
  pop bc
  ld a, 1
  ldh [fs_deferred], a
  ret ; keep the page committed; let the editor consume queued input
.inputSpace
  call FsFrame
  pop bc
  ldh a, [fs_pending]
  and a
  jp z, FsBegin
  ld a, [_render_frames]
  sub b
  cp SGBFS_PAGE_TIMEOUT_FRAMES
  jr c, .wait
  ld a, 1
  ldh [fs_fault], a
  ld a, 4
  call FsLog
  ; A stalled repaint may never return to FsInput. Persist its timeout here;
  ; FsLogFlush still excludes active modules and rate-limits SD access.
  call FsLogFlush
  scf
  ret
FsTLV: ; A opcode, BC payload size
  call FsByte
  ld a, c
  call FsByte
  ld a, b
  jp FsByte
FsLayout:
  ld a, SGBFS_CMD_LAYOUT
  ld bc, 4
  call FsTLV
  ld a, [_render_text_top]
  call FsByte
  ld a, [_tb_rows]
  call FsByte
  ld a, [_bars]
  and a
  ld a, 0
  jr z, .bars
  ld a, 3
.bars
  call FsByte
  ld a, [_osk_shown]
  and a
  ld a, 0
  jr z, .keyboard
  ld a, OSK_ROWS
.keyboard
  jp FsByte

FsScroll:
  ld a, [_ring_top]
  ld b, a
  ldh a, [fs_ring]
  ld c, a
  ld a, b
  ldh [fs_ring], a
  sub c
  and 31
  ld d, a
  ldh a, [fs_force]
  and a
  ret nz
  ld a, d
  cp 1
  jr z, .emit
  cp 31
  ret nz
  ld d, $FF
.emit
  push de
  call FsScrollHashes
  pop de
  ld a, SGBFS_CMD_SCROLL
  ld bc, 2
  call FsTLV
  ld a, d
  call FsByte
  xor a
  jp FsByte

; The SNES rotates retained text rows, so their published hashes must follow.
; Bars and overlay rows stay fixed. Invalidate only the newly exposed row.
FsScrollHashes: ; D = 1 (down) or $FF (up)
  ld a, [_tb_rows]
  dec a
  add a
  ld b, a
  ld a, [_bars]
  add a
  ld c, a
  ld a, d
  cp 1
  jr nz, .up
  ld d, 0
  ld e, c
  ld hl, wide_row_hashes
  add hl, de
  ld d, h
  ld e, l
  inc de
  inc de
  ld a, b
  and a
  jr z, .invalidate
.forward
  ld a, [de]
  inc de
  ld [hli], a
  dec b
  jr nz, .forward
  jr .invalidate
.up
  ld a, b
  add c
  inc a
  ld e, a
  ld d, 0
  ld hl, wide_row_hashes
  add hl, de
  ld d, h
  ld e, l
  dec de
  dec de
  ld a, b
  and a
  jr z, .firstByte
.backward
  ld a, [de]
  dec de
  ld [hld], a
  dec b
  jr nz, .backward
.firstByte
  dec hl
.invalidate
  ld a, $FF
  ld [hli], a
  ld [hl], a
  ret
FsRedraw:
  call RowsTouchAll
  ld a, 1
  ldh [fs_force], a
  ld hl, wide_row_hashes
  ld bc, MAX_SCREEN_ROWS*2
  ld a, $FF
  jp mem_Set
; RenderRowRead (src/ui/geometry.asm) points the PSRAM window at the row it's asked for, instead of copying
; the row into WRAM (a copy for each row's hash cost most of a key's frames, 2026-11-25): the window and its
; config are put back here, once the rows are sent
FsDraw:
  ld a, [$BD06] ; EDX_CONFIG
  push af
  ld a, [$BD02] ; EDX_BLOCK
  ld c, a
  ld a, [$BD03]
  ld b, a
  push bc
  call FsDrawRows
  pop bc
  ld a, b
  ld [$BD03], a ; high byte first: the low byte's write switches the window
  ld a, c
  ld [$BD02], a
  pop af
  ld [$BD06], a
  ret
FsDrawRows:
  ldh a, [fs_pending]
  and a
  jr z, .idle
  call FsWait
  ldh a, [fs_pending]
  and a
  ret nz
.idle
  ldh a, [fs_fault]
  and a
  ret nz
  ld a, 1
  ldh [fs_deferred], a
  call FsBegin
  call FsLayout
  call FsScroll
  call RowsSame
  xor a
  ldh [fs_row], a
.row
  call RowsNext ; (src/ui/geometry.asm) past the rows as sent
  jr c, .rows
  call FsEncodeRow
  ldh a, [fs_pending]
  and a
  ret nz
  ldh a, [fs_fault]
  and a
  ret nz
  ldh a, [fs_row]
  inc a
  ldh [fs_row], a
  jr .row
.rows
  call FsUI
  ldh a, [fs_pending]
  and a
  ret nz
  call FsCursorSent
  call FsFlush
  ldh a, [fs_pending]
  and a
  ret nz
  ldh a, [fs_fault]
  and a
  ret nz
  call RowsSnap ; (src/ui/geometry.asm's RowsSame) before fs_force goes
  xor a
  ldh [fs_deferred], a
  ldh [fs_force], a
  ret
; A = a row's line -> HL = its characters (fs_chars), fs_attrs its styles: the window on it
FsRowSource:
  call RenderRowRead;(staged from PSRAM, for reading)
  ld de, tile_buffer
  add hl, de
  ld a, l
  ldh [fs_chars], a
  ld a, h
  ldh [fs_chars+1], a
  push hl
  ld a, [_tile_attrs]
  ld e, a
  ld a, [_tile_attrs+1]
  ld d, a
  ld a, l
  sub LOW(tile_buffer)
  ld l, a
  ld a, h
  sbc HIGH(tile_buffer)
  ld h, a
  add hl, de
  ld a, l
  ldh [fs_attrs], a
  ld a, h
  ldh [fs_attrs+1], a
  pop hl
  ret
; Build row geometry and merge equal attributes into runs. Worst-case ROW
; remains 202 bytes, so the existing page reservation bounds a whole command.
FsEncodeRow:
  ldh a, [fs_write+1]
  cp $86
  jr c, .space
  call FsFlush
  ldh a, [fs_pending]
  and a
  ret nz
.space
  ldh a, [fs_row]
  ld c, a
  ld b, 0
  ld hl, _render_row_fonts
  add hl, bc
  ld a, [hl]
  ldh [fs_font], a
  ld hl, _render_row_lines
  add hl, bc
  ld a, [hl]
  push af
  call RenderLineStyled
  ld a, 0
  adc 0
  ldh [fs_styled], a
  pop af
  push af
  ld c, a
  ldh a, [fs_styled]
  and a
  jr z, .fontChosen
  ld a, c
  add a
  ld c, a
  ld b, 0
  ld hl, tb_row_states+1
  add hl, bc
  ld a, [hl]
  and 7 ; MD_HEADING
  jr z, .fontChosen
  cp 5
  jr nc, .fontChosen
  add 2
  ldh [fs_font], a
.fontChosen
  pop af
  ldh [fs_hash], a ; the row's line (in PSRAM), until .changed
  ; Hash fixed-size source rows first. Only changed rows need width/RLE work.
  ; Bytes past the visible edge may cause a harmless extra redraw, never stale text.
  ; The content's hash is kept until the row is written (RowHashCached, src/ui/geometry.asm), and the
  ; window only set on a row to hash or send. Its look and selection go on from the content's CRC.
  ldh a, [fs_row]
  add a
  ld c, a
  ld b, 0
  ld hl, _render_sel
  add hl, bc
  ld a, [hli]
  ldh [fs_sel_start], a
  ld a, [hl]
  ldh [fs_sel_end], a
  ldh a, [fs_hash]
  call RowHashCached
  jr nc, .cached
  ldh a, [fs_hash]
  call FsRowSource
  ld de, $FFFF
  call FsHashRow
  ldh a, [fs_styled]
  and a
  jr z, .store
  ldh a, [fs_attrs]
  ld l, a
  ldh a, [fs_attrs+1]
  ld h, a
  call FsHashRow
.store
  ldh a, [fs_hash]
  call RowHashStore
.cached
  ldh a, [fs_font]
  add a
  ld b, a
  ldh a, [fs_styled]
  or b
  call FsCRC
  ldh a, [fs_sel_start]
  call FsCRC
  ldh a, [fs_sel_end]
  call FsCRC
  ld a, 1
  call FsSpans
  ldh a, [fs_row]
  add a
  ld c, a
  ld b, 0
  ld hl, wide_row_hashes
  add hl, bc
  ldh a, [fs_force]
  and a
  jr nz, .forced
  ld a, [hli]
  cp e
  jr nz, .changed
  ld a, [hl]
  cp d
  ret z
  jr .changed ; HL already points at the high byte after a partial match
.forced
  inc hl
.changed
  ld [hl], d
  dec hl
  ld [hl], e
  ldh a, [fs_hash]
  call FsRowSource
  xor a
  ldh [fs_count], a
  ldh [fs_x], a
  ldh [fs_hash], a ; previous attribute, then run count
  ldh [fs_hash+1], a
  ldh a, [fs_styled]
  and a
  jp nz, FsStyledCount
.count
  call FsAttr
  ld c, a
  and 15
  ld b, a
  ldh a, [fs_x]
  add b
  jr c, .counted
  cp 249
  jr nc, .counted
  ldh [fs_x], a
  inc hl
  ldh a, [fs_hash]
  cp c
  jr z, .sameAttr
  ld a, c
  ldh [fs_hash], a
  ldh a, [fs_hash+1]
  inc a
  ldh [fs_hash+1], a
.sameAttr
  ldh a, [fs_count]
  inc a
  ldh [fs_count], a
  cp 64
  jr c, .count
.counted
  ld a, [_bars]
  and a
  jr z, .textRow
  ldh a, [fs_row]
  and a
  jp z, FsBar
  inc a
  ld hl, _screen_rows
  cp [hl]
  jp z, FsBar
.textRow
  xor a
  call FsSpans
  ld c, a
  ldh a, [fs_count]
  add c
  ld c, a
  ldh a, [fs_hash+1]
  add a
  add c
  add 7
  ld c, a
  ld b, 0
  ld a, SGBFS_CMD_ROW
  call FsTLV
  ldh a, [fs_row]
  call FsByte
  ldh a, [fs_font]
  call FsByte
  ldh a, [fs_styled]
  call FsByte
  ; Convert immutable character boundaries into half-open pixel boundaries.
  ldh a, [fs_sel_start]
  ldh [fs_sel_cols], a
  ldh a, [fs_sel_end]
  ldh [fs_sel_cols+1], a
  ld a, [_screen_cells] ; 512x448: TEXT 1's selection is in columns, as it is here
  and a
  jp nz, .selectionDone
  ; Empty and whole-row selections need no character-to-pixel walk. These
  ; dominate normal typing and browser navigation; partial spans keep it.
  ldh a, [fs_sel_start]
  and a
  jr nz, .slowSelection
  ldh a, [fs_sel_end]
  and a
  jr z, .simpleSelection
  cp $FF
  jr z, .simpleSelection
.slowSelection
  ldh a, [fs_sel_end]
  cp $FF
  jr z, .defaultEnd
  ld a, 248
.defaultEnd
  ldh [fs_sel_end], a
  ld a, 248
  ldh [fs_sel_start], a
  xor a
  ldh [fs_x], a
  ldh [fs_width], a
.sel
  ldh a, [fs_x]
  ld b, a
  ldh a, [fs_sel_cols]
  cp b
  jr nz, .end
  ldh a, [fs_width]
  ldh [fs_sel_start], a
.end
  ldh a, [fs_sel_cols+1]
  cp b
  jr nz, .next
  ldh a, [fs_width]
  ldh [fs_sel_end], a
.next
  ldh a, [fs_count]
  cp b
  jr z, .selectionDone
  call FsAttrAtX
  and 15
  ld b, a
  ldh a, [fs_width]
  add b
  ldh [fs_width], a
  ldh a, [fs_x]
  inc a
  ldh [fs_x], a
  jr .sel
.simpleSelection
  ldh [fs_sel_end], a
  xor a
  ldh [fs_sel_start], a
.selectionDone
  ldh a, [fs_sel_start]
  call FsByte
  ldh a, [fs_sel_end]
  call FsByte
  ldh a, [fs_count]
  call FsByte
  ldh a, [fs_hash+1]
  call FsByte
  ldh a, [fs_chars]
  ld l, a
  ldh a, [fs_chars+1]
  ld h, a
  ldh a, [fs_count]
  ld b, a
  and a
  jr z, .done
.chars
  call FsBytes
  ldh a, [fs_styled]
  and a
  jp nz, FsStyledRuns
  xor a
  ldh [fs_x], a
.runs
  call FsAttrAtX
  ld d, a
  ld e, 0
.sameRun
  inc e
  ldh a, [fs_x]
  inc a
  ldh [fs_x], a
  ld b, a
  ldh a, [fs_count]
  cp b
  jr z, .lastRun
  call FsAttrAtX
  cp d
  jr z, .sameRun
  ld a, e
  call FsByte
  ld a, d
  call FsByte
  jr .runs
.lastRun
  ld a, e
  call FsByte
  ld a, d
  call FsByte
.done
  ld a, 2
  jp FsSpans
FsAttr:
  ldh a, [fs_count]
  jr FsAttrIndex
FsAttrAtX:
  ldh a, [fs_x]
; Clobbers HL/BC; DE holds the live RLE run in the emitter.
FsAttrIndex:
  push de
  ld c, a
  ld b, 0
  ldh a, [fs_styled]
  and a
  jr z, .plain
  ldh a, [fs_attrs]
  ld l, a
  ldh a, [fs_attrs+1]
  ld h, a
  add hl, bc
  ld a, [hl]
  and 15
  jr nz, .styled
  ld a, 4 ; padding is a space with a real width, never an invalid zero RLE attr
  jr .return
.styled
  ld a, [hl]
  jr .return
.plain
  ld a, [_screen_cells] ; 512x448: a column each
  and a
  ld a, 4
  jr nz, .return
  ldh a, [fs_chars]
  ld l, a
  ldh a, [fs_chars+1]
  ld h, a
  add hl, bc
  ld a, [hl]
  cp FOOTER_MARKER
  ld a, 1
  jr z, .return
  ldh a, [fs_font]
  cp 1
  ld a, 8
  jr c, .return
  ld a, 4
  jr nz, .return
  ldh a, [fs_chars]
  ld l, a
  ldh a, [fs_chars+1]
  ld h, a
  add hl, bc
  ld l, [hl]
  ld h, 0
  ld de, FontVWFWidths
  add hl, de
  ld a, [hl]
.return
  pop de
  ret
; FsCursor, noting what it sends for FsInput, which sends the cursor again when it differs: unnoted,
; each draw that moved it was followed by a page of just the cursor, a second ACK for every key
FsCursorSent:
  ld hl, oam_buffer
  ld de, fs_cursor
  ld a, [hli]
  ld [de], a
  inc de
  ld a, [hl]
  ld [de], a
  inc de
  ld a, [cursor_white]
  ld [de], a
FsCursor: ; and the carets: the kept selections' sprites (src/editor/carets.asm) that show
  ld hl, oam_buffer + 4 * CARET_SPRITE
  ld bc, (CARETS_MAX << 8) | 3
.count
  ld a, [hl]
  and a
  jr z, .counted
  inc c
  inc c
.counted
  ld a, l
  add 4
  ld l, a
  dec b
  jr nz, .count
  ld a, SGBFS_CMD_CURSOR
  call FsTLV
  ld hl, oam_buffer
  ld a, [hl]
  and a
  jr z, .hidden
  call FsPlace
  ld a, [cursor_white]
  inc a
  call FsByte
  jr .carets
.hidden
  xor a
  call FsByte
  xor a
  call FsByte
  xor a
  call FsByte
.carets
  ld l, 4 * CARET_SPRITE
  ld b, CARETS_MAX
.caret
  ld a, [hl]
  and a
  call nz, FsPlace
  ld a, l
  add 4
  ld l, a
  dec b
  jr nz, .caret
  ret
FsPalette:
  ldh a, [fs_pending]
  and a
  call nz, FsWait
  ldh a, [fs_pending]
  and a
  ret nz
  call FsBegin
  ld a, SGBFS_CMD_PALETTE
  ld bc, 18
  call FsTLV
  xor a
  call FsByte
  ld a, 8
  call FsByte
  ld hl, _fs_colors;the theme's (src/ui/theme.asm's ThemeLoad)
  ld b, 16
.loop
  call FsBytes
  jp FsFlush

; ModBackground in fullscreen (render.asm's _ModuleAPIBackground jumps here): the GB's LCD is the transport,
; so the module's background is the SNES's (SGBFS_CMD_MAP*), never the GB's VRAM. A = mode:
;   0 the text again, 1 the map under the bars, 2 full screen, | SGBFS_MAP_HIRES for 512x448 (bits 6-7: x's
;     256s, bit 5: y's), D = y, E = x: with what modes 4-7 added to the page, sent before anything else draws
;     (FsDraw starts a page)
;   4 a row of cells from x = D, y = E (D bit 7: a column), 33 or 29 cells (the view's; 65 or 57 at 512x448),
;     each one mode 5's
;   5 a cell: D = tile, E = palette
;   6 32 tiles from the PSRAM window, the first E
;   7 8 palettes of 4 colours from DE
; Each of 4, 6 and 7 is one command, whole on a page (flushed first if it can't fit). Returns A = the buttons
; held.
DEF FS_MAP_COLS EQU SGBFS_WIDTH / 8 + 1
DEF FS_MAP_ROWS EQU SGBFS_HEIGHT / 8 + 1
DEF FS_MAP_COLS_HI EQU FS_MAP_COLS * 2 - 1
FsBackground:
  ld b, a
  and $0F
  cp 4
  jp nc, FsMapData
  ld a, b
  and 3 | SGBFS_MAP_HIRES
  ld c, a
  call FsMapReady
  jp c, .buttons
  ldh a, [fs_map]
  cp c
  jr z, .scroll
  and a
  jr nz, .mode ; from a map: the extension is still there
  push bc
  push de
  ld a, 1 ; 512x448 text gives way to 256x224's (TEXT 0, 28 rows) while the map is open
  call _SGBCellsMap
  call FsSendExt
  ld a, $FF ; MAP_SCROLL sent even if unchanged: it puts BG1 where the map is (the first one's no glide),
  ldh [fs_map_y+1], a ; not where the text left it (512x448's character text leaves it 256 lines down)
  pop de
  pop bc
.mode
  ld a, c
  ldh [fs_map], a
  ld a, SGBFS_CMD_MAP
  push bc
  ld bc, 1
  call FsTLV
  pop bc
  ld a, c
  call FsByte
.scroll
  ld a, c
  and a
  jp z, .text
  ld a, b ; bits 6-7: x's 256s, bit 5: y's
  swap a
  ld c, a
  rrca
  rrca
  and 3
  ld b, a
  ld a, c
  rrca
  and 1
  ld c, a
  ldh a, [fs_map_x]
  cp e
  jr nz, .moved
  ldh a, [fs_map_x+1]
  cp b
  jr nz, .moved
  ldh a, [fs_map_y+1]
  cp c
  jr nz, .moved
  ldh a, [fs_map_y]
  cp d
  jr z, .flush
.moved
  ld a, e
  ldh [fs_map_x], a
  ld a, b
  ldh [fs_map_x+1], a
  ld a, d
  ldh [fs_map_y], a
  ld a, c
  ldh [fs_map_y+1], a
  ld a, SGBFS_CMD_MAP_SCROLL
  push bc
  ld bc, 4
  call FsTLV
  pop bc
  ld a, e
  call FsByte
  ld a, b
  call FsByte
  ld a, d
  call FsByte
  ld a, c
  call FsByte
.flush
  call FsFlush ; returns at once if the page is empty
  jr .buttons
.text
  call FsFlush
  xor a ; and comes back (TEXT 1 after MAP 0) if it gave way
  call _SGBCellsMap
.buttons
  ldh a, [button_state]
  ret
FsMapData:
  cp 5
  jr nz, .command
  ld a, d ; a cell, in the room its row's command made
  call FsByte
  ld a, e
  jp FsByte
.command
  ld c, a
  cp 6
  ld hl, 3 + 2 + 512
  jr z, .room
  ld hl, 3 + 2 + 64
  jr nc, .room
  ld hl, 3 + 4 + 2 * FS_MAP_COLS_HI ; enough for any row or column
.room
  push bc
  push de
  call FsMapRoom
  pop de
  pop bc
  ret c
  ld a, c
  cp 6
  jr z, .tiles
  jr nc, .colors
  ld a, d
  rlca
  and 1
  ld c, a ; vertical
  ld b, FS_MAP_COLS
  jr z, .row
  ld b, FS_MAP_ROWS
.row
  ldh a, [fs_map]
  and SGBFS_MAP_HIRES
  jr z, .cells
  ld a, b ; 512x448's: 65 and 57
  add a
  dec a
  ld b, a
.cells
  push bc
  ld a, b
  add a
  add 4
  ld c, a
  ld b, 0
  ld a, SGBFS_CMD_MAP_CELLS
  call FsTLV
  pop bc
  ld a, d
  and $7F
  call FsByte
  ld a, e
  call FsByte
  ld a, c
  call FsByte
  ld a, b
  jp FsByte
.tiles
  ld a, SGBFS_CMD_MAP_TILES
  ld bc, 2 + 512
  call FsTLV
  ld a, e
  call FsByte
  ld a, 32
  call FsByte
  ld de, TB_BASE
  ld bc, 512
  jr .copy
.colors
  push de
  ld a, SGBFS_CMD_MAP_COLORS
  ld bc, 2 + 64
  call FsTLV
  xor a
  call FsByte
  ld a, SGBFS_MAP_PALETTES
  call FsByte
  pop de
  ld bc, 64
.copy
  ld a, [de]
  inc de
  call FsByte
  dec bc
  ld a, b
  or c
  jr nz, .copy
  ret
; HL = a command's bytes: the page flushed first if they don't fit; carry if the transport faulted
FsMapRoom:
  call FsMapReady
  ret c
  ldh a, [fs_write]
  ld c, a
  ldh a, [fs_write+1]
  ld b, a
  add hl, bc
  ld a, l
  sub LOW($8003 + SGBFS_PAGE_PAYLOAD + 1)
  ld a, h
  sbc HIGH($8003 + SGBFS_PAGE_PAYLOAD + 1)
  ccf
  ret nc
  call FsFlush
; carry if the transport faulted (nothing may be sent), else no page waiting for its ACK. A map's commands
; can't wait for the module to read a full key queue (FsWait's way out for the editor): it's emptied
FsMapReady:
  ldh a, [fs_fault]
  and a
  scf
  ret nz
  ldh a, [fs_pending]
  and a
  ret z
  call FsWait
  ldh a, [fs_pending]
  and a
  ret z
  ldh a, [fs_fault]
  and a
  scf
  ret nz
  ld a, [kb_event_write]
  ld [kb_event_read], a
  jr FsMapReady

; The kernel's extension (the map engine, $7E:DC00) before a map: the SNES's 4 px cache shares its WRAM, so it
; goes each time a map starts from the text. It's SGB.DAT's last part, read from the copy SGBBOOT left in
; PSRAM, in CODE commands of up to SGBFS_CODE_MAX bytes, each whole on a page
FsSendExt:
  ld a, [$BD06]
  push af
  and ~2 ; PSRAM, not save RAM
  ld [$BD06], a
  ld a, [$BD03]
  ld h, a
  ld a, [$BD02]
  ld l, a
  push hl
  xor a
.chunk
  push af
  call FsExtChunk
  pop bc
  jr c, .sent
  ld a, b
  add HIGH(SGBFS_CODE_MAX)
  jr .chunk
.sent
  pop hl
  ld a, h
  ld [$BD03], a
  ld a, l
  ld [$BD02], a
  pop af
  ld [$BD06], a
  ret
; A = the offset's high byte (its low byte 0): that part's CODE command; carry once all of it is sent (or none
; can be: a fault). The extension's first word is its length
FsExtChunk:
  ld b, a
  push bc
  ld b, 0
  call FsExtPlace
  call FsExtRead
  ld e, a
  call FsExtRead
  ld d, a
  pop bc
  ld a, d ; DE = what's left: C = 1 if it fits this one, else DE = SGBFS_CODE_MAX
  sub b
  ld d, a
  ret c
  or e
  scf
  ret z
  ld c, 0
  ld a, d
  cp HIGH(SGBFS_CODE_MAX)
  jr c, .last
  jr nz, .full
  ld a, e
  and a
  jr nz, .full
.last
  inc c
  jr .sized
.full
  ld de, SGBFS_CODE_MAX
.sized
  push bc
  push de
  ld hl, 3 + 3
  add hl, de
  call FsMapRoom
  pop de
  pop bc
  ret c
  push bc
  push de
  ld hl, 3
  add hl, de
  ld b, h
  ld c, l
  ld a, SGBFS_CMD_CODE
  call FsTLV
  pop de
  pop bc
  ld a, c
  call FsByte
  xor a
  call FsByte
  ld a, b
  call FsByte
  push bc
  call FsExtPlace
.copy
  call FsExtRead
  call FsByte
  dec de
  ld a, d
  or e
  jr nz, .copy
  pop bc
  ld a, c
  rrca
  ret
; B = the offset's high byte: HL = that byte of the extension in the PSRAM window. It follows the overlay's
; page, whose body the overlay loader's request still points at (past its 16-byte header). The log reuses
; SGB.DAT's first blocks, its header too, never these
FsExtPlace:
  ld a, HIGH(SGB_FILE_BLOCK)
  ld [$BD03], a
  ld a, [_overlay_request+2]
  add LOW(SGBFS_OVERLAY_PAGE_SIZE - 16)
  ld l, a
  ld a, [_overlay_request+3]
  adc HIGH(SGBFS_OVERLAY_PAGE_SIZE - 16)
  add b
  ld h, a
  srl a
  ld c, a
  ld a, [_overlay_request]
  add c
  ld [$BD02], a
  ld a, h
  and 1
  add $BE
  ld h, a
  ret
; TEXT A (1: the extension first), then every row again; the rows (cleared) are the caller's to lay out
FsText:
  ld b, a
  push bc
  and a
  call nz, FsSendExt
  ld hl, 3 + 1
  call FsMapRoom
  pop bc
  ret c
  ld a, SGBFS_CMD_TEXT
  push bc
  ld bc, 1
  call FsTLV
  pop af
  call FsByte
  call FsFlush
  jp FsRedraw
; EXIT, if HELLO offered it (the kernel saved the BIOS): the extension (the return is its code), whatever is
; pending, then EXIT alone in its page and its ACK. A = 0 once ACKed (the SNES goes back to the BIOS), else 1
FsExit:
  ldh a, [fs_ready]
  and SGBFS_FEATURE_BIOS
  jr z, .no
  call FsSendExt
  call FsFlush
  call FsMapReady
  jr c, .no
  ld a, SGBFS_CMD_EXIT
  ld bc, 0
  call FsTLV
  call FsFlush
  call FsMapReady
  jr c, .no
  xor a
  ret
.no
  ld a, 1
  ret
FsExtRead: ; A = [HL+], the window on to the next block past its end
  ld a, [hli]
  push af
  ld a, h
  cp $C0
  jr nz, .same
  ld h, $BE
  ld a, [$BD02]
  inc a
  ld [$BD02], a
.same
  pop af
  ret

ASSERT @ <= FontVWFWidths, "terminal head overlaps retained font metrics"

SECTION "Terminal tail", ROMX[FontVWFWidths+256], BANK[1]
FsInit:
  xor a
  ldh [fs_log_active], a
  ld hl, fs_ready
  ld bc, fs_state_end-fs_ready
  call mem_Set
  ldh [rIE], a
  ldh [rSTAT], a
  ldh [rIF], a
  ldh a, [rLCDC]
  bit 7, a
  jr z, .off
.wait
  ldh a, [rLY]
  cp 144
  jr c, .wait
.off
  xor a
  ldh [rLCDC], a
  ldh [rSCX], a
  ldh [rSCY], a
  ldh [rWY], a
  ld hl, $8000
  ld bc, $1800
  call mem_Set
  ld hl, $9800
  ld bc, $400
  ld a, $FF
  call mem_Set
  ld hl, $9800
  xor a
  ld c, 12
.maprow
  ld b, 20
.mapcol
  ld [hli], a
  inc a
  dec b
  jr nz, .mapcol
  ld de, 12
  add hl, de
  dec c
  jr nz, .maprow
  ld b, 16
.statusmap
  ld [hli], a
  inc a
  dec b
  jr nz, .statusmap
  ld a, $E4
  ldh [rBGP], a
  ld a, $91
  ldh [rLCDC], a
  ld b, SGBFS_HELLO_TIMEOUT_FRAMES
.hello
  push bc
  call FsPoll
  call FsFrame
  pop bc
  ldh a, [fs_ready]
  and a
  jr nz, .ready
  dec b
  jr nz, .hello
  ld a, 1
  ret
.ready
  ; Own VBlank before any helper can restore interrupts during startup.
  ; The initial redraw uses P1 for the mailbox; the BIOS-mode handler's
  ; LatchPad would otherwise change controller selection in the middle of it.
  ; The bootstrap clears this flag and restores the renderer on failure.
  ldh a, [sys_info]
  or 4
  ldh [sys_info], a
  call FsLogInit
  ; Upload and its file read are finished. Persist this build's header before
  ; any page wait, while the bootstrap still owns an otherwise idle filesystem.
  call FsLogWrite
  call FsPalette
  ldh a, [fs_fault]
  and a
  ret nz
  call _GeometryWide
  ld a, [_screen_cells]
  and a
  call nz, FsText ; 512x448 text: the extension and TEXT 1 first
  ld a, [_bars]
  add a
  ld b, a
  ld a, [_screen_rows]
  sub b
  ld [_tb_rows], a
  call _Layout__far
  call RowsClear;(the rows are in PSRAM)
  call FsRedraw
  xor a
  ldh [fs_fault], a
  ld [_render_pending], a
  ldh [button_state], a
  ldh [last_button_state], a
  ldh [pad_latch], a
  ldh [pad_latch_last], a
  call FsBegin
  xor a
  ret
FsInput:
  ; The bootstrap and its initial draw are over. Later module callbacks may
  ; have a file open, so only the ordinary idle/timeout flush may write now.
  ldh a, [fs_log_active]
  cp 2
  jr nz, .loggingReady
  dec a
  ldh [fs_log_active], a
.loggingReady
  ldh a, [button_state]
  ldh [last_button_state], a
  call FsPoll
  call FsLogFlush
  ldh a, [fs_deferred]
  and a
  call nz, FsDraw
  ldh a, [fs_pending]
  and a
  jr nz, .keyboard
  ldh a, [fs_fault]
  and a
  jr nz, .keyboard
  call FsBegin
  call FsUI
  ld hl, oam_buffer
  ld de, fs_cursor
  ld b, 2
  ld c, 0
.compare
  ld a, [de]
  cp [hl]
  jr z, .same
  inc c
.same
  ld a, [hli]
  ld [de], a
  inc de
  dec b
  jr nz, .compare
  ld a, [cursor_white]
  ld b, a
  ld a, [de]
  cp b
  jr z, .cursorLook
  inc c
.cursorLook
  ld a, b
  ld [de], a
  ld a, c
  and a
  jr z, .flush
  call FsCursor
.flush
  call FsFlush
.keyboard
  ; Physical PS/2/iGKB can continue supplying the normal event queue.
  ld b, HOST_BANK_ProcessKeyCodes
  ld hl, ProcessKeyCodes
  call Trampoline
  jp UpdateInputReturn
FsInterrupt:
  ; FsTick's CRC takes about 0.5 ms: a PS/2 byte's last 3 bits come about 80 us after its serial
  ; interrupt (src/keyboard/ps2_interrupt.asm), so the serial interrupt (if on) may come in meanwhile
  ldh a, [rIE]
  push af
  and IEF_SERIAL
  ldh [rIE], a
  ei
  call FsTick
  di
  pop af
  ldh [rIE], a
  jp VBLContinue
FsFrame:
  ld a, [_render_frames]
  push bc
  ld b, a
  ldh a, [rLY]
  cp 144
  jr c, .vblank
.visible
  ; The interrupt may cover all of VBlank. Do not require foreground code
  ; to observe LY >= 144 after its handler has already advanced the clock.
  ld a, [_render_frames]
  cp b
  jr nz, .advanced
  ldh a, [rLY]
  cp 144
  jr nc, .visible
.vblank
  ld a, [_render_frames]
  cp b
  jr nz, .advanced
  ldh a, [rLY]
  cp 144
  jr c, .vblank
  ; IE does not tell us whether IME allowed the VBlank handler to run.
  ; After a physical frame, publish status ourselves if it did not advance.
  ld a, [_render_frames]
  cp b
  pop bc
  ret nz
  jp FsTick
.advanced
  pop bc
  ret
FsTick:
  ld hl, _render_frames
  inc [hl]
  jr nz, .counted
  inc hl
  inc [hl]
.counted
  ld hl, fs_status
  ld a, $53
  ld [hli], a
  ld a, 1
  ld [hli], a
  ld a, [_render_frames]
  ld [hli], a
  ld a, [_render_frames+1]
  ld [hli], a
  ldh a, [fs_ack]
  ld [hli], a
  xor a
  ld [hli], a
  ldh a, [fs_committed]
  ld [hli], a
  xor a
  ld [hli], a
  ld b, 6
.zero
  ld [hli], a
  dec b
  jr nz, .zero
  ld hl, fs_status
  ld de, $FFFF
  ld b, 14
.crc
  ld a, [hli]
  call FsCRC
  dec b
  jr nz, .crc
  ld [hl], e
  inc hl
  ld [hl], d
  ld hl, fs_status
  ld de, $8F00
  ld b, 16
.copy
  ld a, [hli]
  ld [de], a
  inc de
  dec b
  jr nz, .copy
  ret
FsPoll:
  ; Four-player byte order is commit/type/A/B; bound controller selection so
  ; absent/broken hardware cannot trap the OS in a P1-selection loop.
  ld a, $30
  ldh [rP1], a
  ld b, 4
.select
  call FsSettle
  and 15
  cp 15
  jr z, .one
  ld a, $10
  ldh [rP1], a
  call FsSettle
  ld a, $30
  ldh [rP1], a
  dec b
  jr nz, .select
  ret
.one
  call FsRead
  ld c, a
  ld hl, fs_mb
  ld b, 4
.read
  ld [hli], a
  ld a, $30
  ldh [rP1], a
  call FsRead
  dec b
  jr nz, .read
  cp c
  ret nz
  and a
  ret z
  bit 7, a
  ret nz
  ld b, a
  ldh a, [fs_ack]
  cp b
  ret z
  ldh a, [fs_mb+1]
  and a
  ret z
  cp SGBFS_EVENT_DIAG_GOOD
  jr c, .ordinary
  cp SGBFS_EVENT_DIAG_BIOS+1
  ret nc
  call FsLog
  jp .consumed
.ordinary
  cp SGBFS_EVENT_HELLO
  jr z, .hello
  cp SGBFS_EVENT_ACK
  jr z, .ack
  cp SGBFS_EVENT_KEY
  jr z, .key
  cp SGBFS_EVENT_PAD
  jr z, .pad
  cp SGBFS_EVENT_MOUSE_MOVE+1
  ret nc
  cp SGBFS_EVENT_MOUSE_UP+1
  jr c, .mouse ; DOWN, DRAG, UP
  cp SGBFS_EVENT_MOUSE_MOVE
  jp nz, .consumed
.mouse ; fs_mouse for the SNES mouse driver: A = (buttons << 6) | row, B = x (B the register: the sequence .consumed acks)
  ldh a, [fs_mb+2]
  ld d, a
  and SGBFS_MOUSE_ROW_MASK
  add a
  add a
  ld e, a
  ld a, [_screen_cells]
  and a
  jr nz, .cells
  sla e
.cells
  ld a, e
  ld [fs_mouse+2], a
  ldh a, [fs_mb+3]
  ld [fs_mouse+1], a
  ld a, [fs_mouse]
  add 8
  and $78
  ld e, a
  ld a, d
  rlca
  rlca
  rlca
  and 6 ; left bit 1, right bit 2
  or e
  or 1
  ld [fs_mouse], a
  jp .consumed
.pad
  ldh a, [fs_mb+2]
  ldh [button_state], a
  ldh a, [fs_mb+3]
  ld c, a
  ldh a, [pad_latch]
  or c
  ldh [pad_latch], a
  ld a, 9
  call FsLog
  jr .consumed

.hello
  ldh a, [fs_mb+2]
  cp 1
  ret nz
  ldh a, [fs_mb+3]
  or $80 ; (nonzero) with its features: SGBFS_FEATURE_BIOS for FsExit
  ldh [fs_ready], a
  jr .consumed
.ack
  ldh a, [fs_mb+2]
  and a
  ret nz
  ldh a, [fs_mb+3]
  ld c, a
  ldh a, [fs_seq]
  cp c
  ret nz
  xor a
  ldh [fs_pending], a
  ; A matching late ACK completes the preserved page. Resume publication
  ; even if FsWait previously reached its deadline; unrelated ACKs cannot.
  ldh [fs_fault], a
  ld a, 3
  call FsLog
  jr .consumed
.key
  ldh a, [fs_mb+2]
  and a
  ret z
  ldh a, [fs_mb+3]
  cp 8
  ret nc
  ld a, [kb_event_write]
  ld c, a
  inc a
  and 15
  ld hl, kb_event_read
  cp [hl]
  ret z ; no echo until input can be kept
  ld [kb_event_write], a
  ld l, c
  ld h, 0
  add hl, hl
  ld de, kb_event_buffer
  add hl, de
  ldh a, [fs_mb+2]
  ld [hli], a
  ldh a, [fs_mb+3]
  ld c, a
  xor a
  bit 0, c
  jr z, .ctrl
  or $40
.ctrl
  bit 1, c
  jr z, .alt
  or $20
.alt
  bit 2, c
  jr z, .modifiers
  or $10
.modifiers
  ld [hl], a
  ld a, 5
  call FsLog
.consumed
  ld a, b
  ldh [fs_ack], a
  ret
FsRead:
  ; Match the slow, hardware-tested bench reader, including the released
  ; selection between slots. VBlank never writes P1 in fullscreen mode.
  call FsSettle
  ld a, $20
  ldh [rP1], a
  call FsSettle
  and 15
  ld e, a
  ld a, $10
  ldh [rP1], a
  call FsSettle
  and 15
  swap a
  or e
  ret
FsSettle:
  push bc
  ld b, 32
.wait
  ldh a, [rP1]
  dec b
  jr nz, .wait
  pop bc
  ret


FsBar:
  ldh a, [fs_count]
  add 3
  ld c, a
  ld b, 0
  ld a, SGBFS_CMD_BAR
  call FsTLV
  ldh a, [fs_row]
  and a
  ld a, 0
  jr z, .which
  inc a
.which
  call FsByte
  ldh a, [fs_font]
  call FsByte
  ldh a, [fs_count]
  call FsByte
  ld b, a
  ldh a, [fs_chars]
  ld l, a
  ldh a, [fs_chars+1]
  ld h, a
  ld a, b
  and a
  ret z
.loop
  call FsBytes
  ret
FsUI:
  ; Reserve the entire largest UI update; BOX lines never split a TLV.
  ldh a, [fs_write+1]
  cp $85
  jr c, .room
  call FsFlush
  ldh a, [fs_pending]
  and a
  ret nz
.room
  ldh a, [fs_force]
  and a
  jr nz, .box
  ld a, [_render_box_top]
  ld b, a
  ldh a, [fs_box_top]
  cp b
  jr nz, .box
  ld a, [_render_box_gen]
  ld b, a
  ldh a, [fs_box_gen]
  cp b
  jp z, .highlight
.box
  ld a, SGBFS_CMD_BOX
  ld bc, 5
  call FsTLV
  ld a, [_render_box_top]
  cp $FF
  jr nz, .open
  ld b, 5
.close
  xor a
  call FsByte
  dec b
  jr nz, .close
  jp .rememberBox
.open
  ld a, [_render_box_x]
  call FsByte
  ld a, [_render_box_w]
  call FsByte
  xor a
  call FsByte
  ld a, [_render_box_top]
  call FsByte
  ld a, [_render_box_rows]
  call FsByte
  xor a
  ldh [fs_box_line], a
.lines
  ldh a, [fs_box_line]
  and a
  jr z, .empty
  ld b, a
  ld a, [_render_box_rows]
  dec a
  cp b
  jr z, .empty
  ld a, b
  dec a
  call _BoxLine
  ld h, b
  ld l, c
  ld b, 0
.count
  ld a, [hli]
  and a
  jr z, .counted
  inc b
  ld a, b
  cp BOX_STRIDE-1
  jr c, .count
.counted
  push bc
  ld a, b
  add 3
  ld c, a
  ld b, 0
  ld a, SGBFS_CMD_BOX_LINE
  call FsTLV
  ldh a, [fs_box_line]
  call FsByte
  ld a, 1
  call FsByte
  pop bc
  ld a, b
  call FsByte
  ld hl, wide_scratch
  and a
  jr z, .next
.chars
  call FsBytes
  jr .next
.empty
  ld a, SGBFS_CMD_BOX_LINE
  ld bc, 3
  call FsTLV
  ldh a, [fs_box_line]
  call FsByte
  ld a, 1
  call FsByte
  xor a
  call FsByte
.next
  ldh a, [fs_box_line]
  inc a
  ldh [fs_box_line], a
  ld b, a
  ld a, [_render_box_rows]
  cp b
  jp nz, .lines
.rememberBox
  ld a, [_render_box_top]
  ldh [fs_box_top], a
  ld a, [_render_box_gen]
  ldh [fs_box_gen], a
  ld a, $FE
  ldh [fs_box_sel], a
.highlight
  ld a, [_render_box_top]
  cp $FF
  jr z, .osk
  ld a, [_render_box_sel]
  ld b, a
  ldh a, [fs_box_sel]
  cp b
  jr z, .osk
  ld a, b
  ldh [fs_box_sel], a
  push af
  ld a, SGBFS_CMD_BOX_HI
  ld bc, 1
  call FsTLV
  pop af
  call FsByte
.osk
  ld a, [oam_buffer+4]
  and a
  ld a, $FF
  jr z, .key
  ld a, [_osk_y]
  ld b, a
  add a
  add a
  add b
  add a
  ld b, a
  ld a, [_osk_x]
  add b
.key
  ld c, a
  ld a, [_panel_state]
  and $10
  ld hl, _osk_layer
  or [hl]
  ld b, a
  ldh a, [fs_force]
  and a
  jr nz, .oskChanged
  ldh a, [fs_osk_key]
  cp c
  jr nz, .oskChanged
  ldh a, [fs_osk_layer]
  cp b
  jr z, .busyState
.oskChanged
  ld a, c
  ldh [fs_osk_key], a
  ld a, b
  ldh [fs_osk_layer], a
  ld a, SGBFS_CMD_OSK
  ld bc, 2
  call FsTLV
  ldh a, [fs_osk_layer]
  call FsByte
  ldh a, [fs_osk_key]
  call FsByte
.busyState
  ld a, [_module_busy] ; BUSY while a module works (1), not the browser's list (2, BROWSER.MOD)
  cp 1
  ld a, 0
  jr nz, .notBusy
  inc a
.notBusy
  ld b, a
  ldh a, [fs_busy]
  cp b
  jr z, .progress
  ld a, b
  ldh [fs_busy], a
  and a
  ld a, 0
  jr z, .busy
  inc a
.busy
  push af
  ld a, SGBFS_CMD_BUSY
  ld bc, 1
  call FsTLV
  pop af
  call FsByte
.progress
  call FsScrollBar
  ld hl, fs_progress_loaded
  ld de, fs_progress_sent
  ld b, 4
.compareProgress
  ld a, [de]
  cp [hl]
  jr nz, .sendProgress
  inc hl
  inc de
  dec b
  jr nz, .compareProgress
  ret
.sendProgress
  ld hl, fs_progress_loaded
  ld de, fs_progress_sent
  ld b, 4
.rememberProgress
  ld a, [hli]
  ld [de], a
  inc de
  dec b
  jr nz, .rememberProgress
  ld a, SGBFS_CMD_PROGRESS
  ld bc, 8
  call FsTLV
  ld hl, fs_progress_loaded
  call FsKiB
  ld hl, fs_progress_total
  jp FsKiB
FsKiB:
  inc hl
  ld a, [hld]
  srl a
  ld b, a
  ld a, [hl]
  rra
  call FsByte
  ld a, b
  call FsByte
  xor a
  call FsByte
  jp FsByte
; Binary flight recorder. The first 16 KiB of SGB_FILE staging is free once
; upload finishes. Records never touch document, undo, or assembler scratch.
; SD writes happen only from ordinary input, never from the VBlank handler.
FsLogInit:
IF DEF(SGB_LOG_DISABLE)
  ret ; FsInit cleared fs_log_active; control build performs no recorder I/O.
ENDC
  xor a
  ldh [fs_log_size], a
  ldh [fs_log_size+1], a
  ldh [fs_log_dirty], a
  ldh [fs_log_tick], a
  ldh [fs_log_tick+1], a
  ld a, 2 ; bootstrap owns an idle filesystem until the first input callback
  ldh [fs_log_active], a
  call FsLogWindow
  push bc
  ld de, FsLogHeader
  ld b, 16
.header
  ld a, [de]
  inc de
  call FsLogByte
  dec b
  jr nz, .header
  ld a, [$014E]
  ld [$BE08], a
  ld a, [$014F]
  ld [$BE09], a
  ; Preserve the validated SGB.DAT CRC before records reuse its staging area.
  ld a, [$BE1A]
  ld [$BE0B], a
  ld a, [$BE1B]
  ld [$BE0C], a
  pop bc
  call FsLogRestore
  ld a, 1
  jp FsLog
FsLogHeader:
  DB "SGBLOG1", 0, 0, 0, 12, 0, 0, 0, 0, 0
FsLogPath:
  DB "/GBCSYS/SGB.LOG", 0
FsLogWindow:
  ld a, [$BD03]
  ld b, a
  ld a, [$BD02]
  ld c, a
  ld a, HIGH(SGB_FILE_BLOCK)
  ld [$BD03], a
  ldh a, [fs_log_size+1]
  srl a
  add LOW(SGB_FILE_BLOCK)
  ld [$BD02], a
  ldh a, [fs_log_size]
  ld l, a
  ldh a, [fs_log_size+1]
  and 1
  add $BE
  ld h, a
  ret
FsLogRestore:
  ld a, b
  ld [$BD03], a
  ld a, c
  ld [$BD02], a
  ret
FsLogByte:
  ld [hli], a
  ldh a, [fs_log_size]
  inc a
  ldh [fs_log_size], a
  jr nz, .counted
  ldh a, [fs_log_size+1]
  inc a
  ldh [fs_log_size+1], a
.counted
  ld a, h
  cp $C0
  ret nz
  ld h, $BE
  ld a, [$BD02]
  inc a
  ld [$BD02], a
  ret
FsLog:
  push af
  push bc
  push de
  push hl
  ld d, a
  ldh a, [fs_log_active]
  and a
  jp z, .done
  ldh a, [fs_log_size+1]
  cp $3F ; 16 KiB (32 staging blocks; with the kernel the overlay page and extension are far past them)
  jp nc, .done
  ld a, [_overlay_request] ; and short of the overlay page's block (SGBBOOT's copy, the extension after it: a
  sub LOW(SGB_FILE_BLOCK)  ; small SNES program puts them in those 32, as the tests' hello.bin does), a record's
  cp 32                    ; 256 bytes to spare
  jr nc, .room
  add a
  dec a
  ld e, a
  ldh a, [fs_log_size+1]
  cp e
  jp nc, .done
.room
  call FsLogWindow
  push bc
  ld a, d
  call FsLogByte
  ldh a, [fs_seq]
  call FsLogByte
.frame
  ld a, [_render_frames+1]
  ld b, a
  ld a, [_render_frames]
  ld c, a
  ld a, [_render_frames+1]
  cp b
  jr nz, .frame
  ld a, d ; a key or a press: the next flush (an SD write, ~9 frames) waits for a second without one.
  cp 5    ; Flushing every 4 s whatever the input stalled a key in the middle of typing (2026-11-26)
  jr z, .input
  cp 9
  jr nz, .logged
.input
  push hl
  ldh a, [fs_log_tick]
  ld l, a
  ld a, c
  sub l
  ld l, a
  ldh a, [fs_log_tick+1]
  ld h, a
  ld a, b
  sbc h ; frames since the tick
  jr nz, .later
  ld a, l
  cp 240 - 60 + 1
  jr c, .soon
.later
  ld a, c
  sub 240 - 60
  ldh [fs_log_tick], a
  ld a, b
  sbc 0
  ldh [fs_log_tick+1], a
.soon
  pop hl
.logged
  ld a, c
  call FsLogByte
  ld a, b
  call FsLogByte
  ldh a, [fs_pending]
  call FsLogByte
  ldh a, [fs_fault]
  call FsLogByte
  ldh a, [fs_mb]
  call FsLogByte
  ldh a, [fs_mb+1]
  call FsLogByte
  ld a, d
  cp 8
  jr z, .waitState
  ldh a, [fs_mb+2]
  call FsLogByte
  ldh a, [fs_mb+3]
  call FsLogByte
  ld a, d
  cp 7
  jr z, .writeError
  cp 6
  jr z, .flushTime
  ldh a, [fs_row]
  call FsLogByte
  ldh a, [fs_deferred]
  jr .last
.flushTime
  ldh a, [fs_log_tick]
  call FsLogByte
  ldh a, [fs_log_tick+1]
  jr .last
.writeError
  ld a, e ; FatFs result supplied by FsLogFlush
  call FsLogByte
  xor a
  jr .last
.waitState
  ldh a, [rLCDC]
  call FsLogByte
  ldh a, [rLY]
  call FsLogByte
  ldh a, [rIE]
  call FsLogByte
  ldh a, [rIF]
.last
  call FsLogByte
  pop bc
  call FsLogRestore
  ld a, 1
  ldh [fs_log_dirty], a
  ; Initial drawing can stall before reaching FsInput, with module_busy set
  ; (FsLogFlush skips it). Its source file is already closed: a timeout saves
  ; the log now, the records before it with it. (Saving each page exchange
  ; rewrote the whole file several times a page, seconds of startup.)
  ldh a, [fs_log_active]
  cp 2
  jr nz, .done
  ld a, d
  cp 4
  call z, FsLogWrite
.done
  pop hl
  pop de
  pop bc
  pop af
  ret
FsLogFlush:
  ldh a, [fs_log_active]
  and a
  ret z
  ldh a, [fs_log_dirty]
  and a
  ret z
  ld a, [_module_busy] ; not while a module may be in FatFs (1); the browser's list (2) is between its calls
  dec a
  ret z
  ldh a, [fs_pending]
  and a
  jr z, .idle
  ldh a, [fs_fault]
  and a
  ret z
.idle
  ld a, [_render_frames]
  ld e, a
  ldh a, [fs_log_tick]
  ld c, a
  ld a, e
  sub c
  ld e, a
  ld a, [_render_frames+1]
  ld d, a
  ldh a, [fs_log_tick+1]
  ld c, a
  ld a, d
  sbc c
  jr nz, FsLogWrite
  ld a, e
  cp 240
  ret c
FsLogWrite:
  ldh a, [fs_log_active]
  and a
  ret z
  ld a, [_render_frames]
  ldh [fs_log_tick], a
  ld a, [_render_frames+1]
  ldh [fs_log_tick+1], a
  ld a, [$BD03]
  ld b, a
  ld a, [$BD02]
  ld c, a
  push bc
  ld de, FsLogPath
  ldh a, [fs_log_size]
  ld c, a
  ldh a, [fs_log_size+1]
  or $C0
  ld b, a
  ; The first hardware trace stopped at the first write with VBlank active.
  ; Keep the SPI/file operation isolated from interrupt callbacks without
  ; changing the caller's IME or discarding its pending interrupt requests.
  ldh a, [rIE]
  push af
  and IEF_SERIAL ; (a PS/2 byte: its handler is ROM0's and WRAM0's)
  ldh [rIE], a
  call _FileWriteImage
  ld d, a
  pop af
  ldh [rIE], a
  pop bc
  call FsLogRestore
  xor a
  ldh [fs_log_dirty], a
  ld a, d
  and a
  jr z, .ok
  ; A transient SD failure must not discard the rest of the hardware trace.
  ; Keep recording and retry on the next interval; preserve the error code.
  ld e, a
  ld a, 7
  jp FsLog
.ok
  ret ; (a successful write isn't recorded: its record made the log dirty again, so it was rewritten
      ; every 4 s for the whole session and its records filled it before any input, 2026-11-25)
ASSERT @ <= _RenderOverlayEnd, "terminal exceeds audited renderer interval"

; Split, page-aligned CCITT tables avoid a multiply/add for each lookup.
; They occupy existing overlay space, without additional WRAM or upload bytes.
SECTION "Terminal CRC tables", ROMX[$5000], BANK[1]
FsCRCHigh:
FOR index, 256
  DEF value = index << 8
  REPT 8
    IF value & $8000
      REDEF value = ((value << 1) ^ $1021) & $FFFF
    ELSE
      REDEF value = (value << 1) & $FFFF
    ENDC
  ENDR
  DB HIGH(value)
  PURGE value
ENDR
FsCRCLow:
FOR index, 256
  DEF value = index << 8
  REPT 8
    IF value & $8000
      REDEF value = ((value << 1) ^ $1021) & $FFFF
    ELSE
      REDEF value = (value << 1) & $FFFF
    ENDC
  ENDR
  DB LOW(value)
  PURGE value
ENDR
ASSERT LOW(FsCRCHigh) == 0 && FsCRCLow == FsCRCHigh+256
ASSERT @ <= _RenderOverlayEnd, "CRC tables exceed audited renderer interval"

; FsEncodeRow's styled rows (the terminal head is full)
SECTION "Terminal styled rows", ROMX[FsCRCLow+256], BANK[1]
; As FsEncodeRow's .count, walking a styled row's attributes (FsAttrIndex's lookups, twice a character, cost about half
; a frame of each key at 512x448, 2026-11-26). B runs, C characters, D x, E the previous attribute
FsStyledCount:
  ldh a, [fs_attrs]
  ld l, a
  ldh a, [fs_attrs+1]
  ld h, a
  ld bc, 0
  ld de, 0
.styledChar
  ld a, [hl]
  and 15
  jr z, .padding
  add d
  jr c, .styledCounted
  cp 249
  jr nc, .styledCounted
  ld d, a
  ld a, [hli]
  jr .styledAttr
.padding ; a space with a real width, never an invalid zero RLE attr (FsAttrIndex)
  ld a, d
  add 4
  jr c, .styledCounted
  cp 249
  jr nc, .styledCounted
  ld d, a
  inc hl
  ld a, 4
.styledAttr
  cp e
  jr z, .styledSame
  ld e, a
  inc b
.styledSame
  inc c
  ld a, c
  cp 64
  jr c, .styledChar
.styledCounted
  ld a, d
  ldh [fs_x], a
  ld a, e
  ldh [fs_hash], a
  ld a, b
  ldh [fs_hash+1], a
  ld a, c
  ldh [fs_count], a
  jp FsEncodeRow.counted
; As FsEncodeRow's .runs, walking a styled row's attributes: D the run's attribute, E its length, B characters left
FsStyledRuns:
  ldh a, [fs_count]
  ld b, a
  ldh a, [fs_attrs]
  ld l, a
  ldh a, [fs_attrs+1]
  ld h, a
  call .styledNext
  ld d, a
  ld e, 1
.styledRun
  ld a, b
  and a
  jr z, .styledLast
  call .styledNext
  cp d
  jr nz, .styledEmit
  inc e
  jr .styledRun
.styledEmit
  push af
  ld a, e
  call FsByte
  ld a, d
  call FsByte
  pop af
  ld d, a
  ld e, 1
  jr .styledRun
.styledLast
  ld a, e
  call FsByte
  ld a, d
  call FsByte
  ld a, 2
  jp FsSpans
.styledNext ; HL's attribute, as FsAttrIndex gives it -> HL past it, B one less
  dec b
  ld a, [hl]
  and 15
  ld a, 4
  jr z, .styledPadding
  ld a, [hl]
.styledPadding
  inc hl
  ret

; SCROLLBAR when the view's bar (src/ui/scrollbar.asm's ScrollBarFrame) changed: the track's top line and its
; lines (0 without the bar), the thumb's top line
FsScrollBar:
  ld bc, 0
  ld e, c
  ld a, [scroll_shown]
  and a
  jr z, .state
  call ScrollTrack ; B = the track's top, C = the thumb's travel
  ld a, c
  add 5 ; (the thumb's lines: SCROLL_THUMB_LINES)
  ld c, a
  ld a, [scroll_top]
  ld e, a
.state
  ld hl, fs_bar_sent
  ldh a, [fs_force]
  and a
  jr nz, .send
  ld a, [hli]
  cp b
  jr nz, .send
  ld a, [hli]
  cp c
  jr nz, .send
  ld a, [hl]
  cp e
  ret z
.send
  ld hl, fs_bar_sent
  ld a, b
  ld [hli], a
  ld a, c
  ld [hli], a
  ld [hl], e
  ld a, SGBFS_CMD_SCROLLBAR
  ld bc, 3
  call FsTLV
  ld a, [fs_bar_sent]
  call FsByte
  ld a, [fs_bar_sent+1]
  call FsByte
  ld a, [fs_bar_sent+2]
  jp FsByte
;A 0: returns A = 2 x the row's other selections (render_spans' on fs_row, CaretSpan's; up to SGBFS_ROW_SPANS),
;1: their columns into the CRC in DE too, 2: sent (ROW's tail). Keeps DE; BC, HL clobbered
FsSpans:
  ld b, a
  ld c, 0
  ld hl, _render_spans
.span
  ldh a, [fs_row]
  cp [hl]
  inc hl
  jr nz, .next
  ld a, c
  cp 2 * SGBFS_ROW_SPANS
  jr nc, .next
  add 2
  ld c, a
  ld a, b
  and a
  jr z, .next
  push bc
  ld c, 2
.byte
  ld a, b
  dec a
  ld a, [hli]
  jr nz, .send
  call FsCRC
  jr .sent
.send
  call FsByte
.sent
  dec c
  jr nz, .byte
  pop bc
  jr .entry
.next
  inc hl
  inc hl
.entry
  ld a, l
  cp LOW(_render_spans + 3 * RENDER_SPANS)
  jr nz, .span
  ld a, c
  ret

;HL = a sprite that shows: its row and x sent (as FsCursor's: x without the GB's 8); keeps HL, B
FsPlace:
  ld a, [hli]
  sub 16
  rrca
  rrca
  ld c, a
  ld a, [_screen_cells] ; 512x448's rows are 4 lines (EditorShowCursor)
  and a
  ld a, c
  jr nz, .row
  rrca
.row
  and 63
  call FsByte
  ld a, [hld]
  sub 8 ; remove the GB sprite offset; SNES text starts at screen X=0
  jp FsByte
ASSERT SGBFS_CARETS == CARETS_MAX
ASSERT @ <= _RenderOverlayEnd, "styled rows exceed audited renderer interval"
