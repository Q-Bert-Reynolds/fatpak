; The SNES mouse in port 2 (resident part: segment RES, run at $7E:A000, copied there by Boot). Capture calls
; MouseRead each frame once automatic reading is done: the mouse's signature in JOY2, its remaining 16 bits
; (Y then X motion, sign and magnitude) clocked from $4017, a pointer in 256x224 pixels (512x448 text uses the
; same space), and its events at the input queue's tail as the protocol has them: DOWN or UP when buttons change,
; DRAG with a button held, MOVE without; motion coalesced into the tail event of the same kind and buttons.
; A = (buttons << SGBFS_MOUSE_BUTTON_SHIFT) | row (y / 8, or y / 4 in TEXT 1's 56 rows), B = x. PresentCursor
; calls FarPointer in VBlank: the arrow (OBJ tile 2, palette 2: black outline, white) as OAM entry 1, and with it
; the view's scroll bar (SCROLLBAR, kernel.c's scroll_bar): its thumb as entry 2, its track as entries 3 on.
.setcpu "65816"
.include "protocol.inc"
.export MouseRead, FarPointer, FarHide, HdmaMap, FarPresentCursor, FarSelectRaster, FarSpans
.export MouseX, MouseY ; (tests/sgb/mouse.lua)
.import _raster, _pixel_start, _pixel_end, FarCapture, _cursor_row, _cursor_x, _cursor_look, _carets, _caret_bytes
.import _scroll_bar, _text_mode, _cursor_dirty, _queue, _qhead, _qcount, _active_event, _hw_frames

QUEUE_MASK = SGBFS_INPUT_QUEUE - 1
RESERVE = 4 ; (kernel.c's PAD_QUEUE_RESERVE: room kept for pad releases)
CARET_OAM = 120 ; the carets' first OAM entry (the scroll bar's track takes entries 3 on)
ROW_N = 4 ; kernel.c's Row: n, attrs, spans
ROW_ATTRS = 69
ROW_SPANS = 133
POINTER_TILE = $6020 ; VRAM word: OBJ tile 2 (the cursor's is 0, 512x448's 1)

.segment "RES"
MouseX: .byte 128
MouseY: .byte 112
Buttons: .byte 0
Shown: .byte 0 ; 1 once the mouse has moved or clicked, 0 when it's gone
Motion: .word 0 ; Y motion (high byte), X (low)
Limit: .byte 0
Read: .word $FFFF ; the NMI frame (_hw_frames) of the last read: a latch's 16 extra bits are there once
Magnitude: .byte 0
Changed: .byte 0
EventType: .byte 0
EventA: .byte 0
New: .byte 0
HdmaMap: .byte 0 ; the HDMA channels map.s has on ($420C is write-only): FarPointer adds its own
Window: .res 3 * 12 ; HDMA 5's table: window 1's left and right a line at a time (FarPointer)
BarY: .byte 0 ; (Bar's) the next track OBJ's top line
BarLeft: .byte 0 ; and the track's lines from there

.a8
.i16
; A: motion (bit 7 negative, bits 0-6 magnitude) onto the coordinate at X, kept to 0-Limit. Changed: nonzero if it moved
Step:
 pha
 and #$7F
 beq @none
 sta Magnitude
 inc Changed
 pla
 bmi @negative
 lda a:0, x
 clc
 adc Magnitude
 bcs @limit
 cmp Limit
 bcc @store
 beq @store
@limit:
 lda Limit
@store:
 sta a:0, x
 rts
@negative:
 lda a:0, x
 sec
 sbc Magnitude
 bcs @store
 lda #0
 bra @store
@none:
 pla
 rts

; From Capture (A8, I16, DBR $7E), JOY2 just read
MouseRead:
 php
 phb ; (Capture is reached with other data banks too: the extension's FarCapture)
 lda #$7E
 pha
 plb
 rep #$20
.a16
 lda _hw_frames
 cmp Read
 sta Read
 sep #$20
.a8
 beq @done ; (Capture's pad sample can come twice a frame; the second would clock past the report)
 lda f:$00421B
 bne @gone
 lda f:$00421A
 and #$0F
 cmp #1 ; the mouse's signature
 beq @mouse
@gone:
 lda Shown
 beq @done
 stz Shown
 lda #1
 sta _cursor_dirty
@done:
 plb
 plp
 rtl
@mouse:
 rep #$20
.a16
 ldy #16
@bit:
 lda f:$004017
 lsr a
 rol Motion
 dey
 bne @bit
 sep #$20
.a8
 stz Changed
 lda #255
 sta Limit
 ldx #MouseX
 lda Motion
 jsr Step
 lda #223
 sta Limit
 ldx #MouseY
 lda Motion + 1
 jsr Step
 ; buttons: JOY2 bit 6 left, 7 right -> left 1, right 2
 lda f:$00421A
 and #$C0
 lsr a
 lsr a
 lsr a
 lsr a
 lsr a
 lsr a
 sta New
 cmp Buttons
 beq @motion
 lda Buttons
 eor #$FF
 and New ; newly pressed: DOWN; else a release: UP
 beq @released
 lda #SGBFS_EVENT_MOUSE_DOWN
 bra @button
@released:
 lda #SGBFS_EVENT_MOUSE_UP
@button:
 sta EventType
 lda New
 sta Buttons
 clc ; (a button's event is never merged)
 bra @event
@motion:
 lda Changed
 beq @done
 lda Buttons
 beq @hover
 lda #SGBFS_EVENT_MOUSE_DRAG
 bra @kind
@hover:
 lda #SGBFS_EVENT_MOUSE_MOVE
@kind:
 sta EventType
 sec
@event:
 php
 lda _text_mode
 bne @cells
 lda MouseY
 lsr a
 lsr a
 lsr a
 bra @row
@cells:
 lda MouseY
 lsr a
 lsr a
@row:
 sta EventA
 lda Buttons
 asl a
 asl a
 asl a
 asl a
 asl a
 asl a
 ora EventA
 sta EventA
 plp
 jsr Queue
 lda #1
 sta Shown
 sta _cursor_dirty
 plb
 plp
 rtl

; The event (EventType, EventA, MouseX) at the queue's tail. Carry: motion, merged into the tail event if it has
; the same kind and buttons and isn't the one being published (the queue's head while active_event)
Queue:
 php
 lda _qcount
 cmp #SGBFS_INPUT_QUEUE - RESERVE
 bcs @full
 plp
 bcc @append
 lda _qcount
 cmp _active_event
 beq @append
 bcc @append
 lda _qhead
 clc
 adc _qcount
 dec a
 and #QUEUE_MASK
 jsr Entry
 lda _queue, x
 cmp EventType
 bne @append
 lda _queue + 1, x
 eor EventA
 and #$C0
 bne @append
 lda EventA
 sta _queue + 1, x
 lda MouseX
 sta _queue + 2, x
 rts
@full:
 plp
 rts
@append:
 lda _qhead
 clc
 adc _qcount
 and #QUEUE_MASK
 jsr Entry
 lda EventType
 sta _queue, x
 lda EventA
 sta _queue + 1, x
 lda MouseX
 sta _queue + 2, x
 inc _qcount
 rts
; A: a queue index; X: its first byte's offset (index * 3)
Entry:
 rep #$20
.a16
 and #$00FF
 sta Motion ; (scratch)
 asl a
 adc Motion
 tax
 sep #$20
.a8
 rts

; From PresentCursor (A8, I8, in VBlank, the OAM address 0): the whole OAM hidden (y 240) and small, x below 256, by
; DMA (channel 1, as PresentPalette's): a CPU loop's 640 writes took a dozen lines of VBlank, the bar's sprites none
FarHide:
 lda #$00 ; one register, $2104
 sta f:$004310
 lda #$04
 sta f:$004311
 lda #$7E
 sta f:$004314
 rep #$20
.a16
 lda #Hidden
 sta f:$004312
 lda #544
 sta f:$004315
 sep #$20
.a8
 lda #2
 sta f:$00420B
 rtl
Hidden:
 .repeat 128
 .byte 0, $F0, 0, 0
 .endrepeat
 .res 32, 0

; From PresentCursor (A8, I8, DBR $7E, in VBlank, after it rewrote the OAM): the pointer, if shown
.i8
FarPointer:
 php
 phb
 lda #$7E
 pha
 plb
 lda Shown
 bne @shown
 jmp @hidden
@shown:
 rep #$10
.i16
 lda #$80
 sta f:$002115
 rep #$20
.a16
 lda #POINTER_TILE
 sta f:$002116
 sep #$20
.a8
 ldx #0
@tile:
 lda Arrow, x
 sta f:$002118
 lda Arrow + 1, x
 sta f:$002119
 inx
 inx
 cpx #32
 bne @tile
 lda #161 ; OBJ palette 2, colours 1 and 2
 sta f:$002121
 lda #0
 sta f:$002122
 sta f:$002122
 lda #$FF
 sta f:$002122
 lda #$7F
 sta f:$002122
 lda #2 ; OAM entry 1
 sta f:$002102
 lda #0
 sta f:$002103
 lda MouseX
 sta f:$002104
 lda MouseY
 dec a ; (an OBJ shows a line below its Y)
 sta f:$002104
 lda #2
 sta f:$002104
 lda #$34 ; priority 3, palette 2
 sta f:$002104
 lda _scroll_bar + 1
 beq @bar
 jsr Bar
@bar:
 ; 256x224's BG3 (menus, boxes, the OSK) is in front of every OBJ (mode 1 with its priority bit): window 1
 ; takes it away under the arrow's pixels, a line at a time (HDMA 5), so the pointer shows over it
 lda _text_mode
 beq @window
 jmp @hidden ; (512x448's text has no BG3)
@window:
 ldx #0
 lda MouseY
@above: ; the lines above the arrow, 127 at most an entry
 beq @arrow
 cmp #128
 bcc @last
 sbc #127
 pha
 lda #127
 jsr Unmasked
 pla
 bra @above
@last:
 jsr Unmasked
@arrow:
 ldy #0
@line:
 lda #1
 sta Window, x
 lda MouseX
 sta Window + 1, x
 clc
 adc Widths, y
 bcc @right
 lda #$FF
@right:
 sta Window + 2, x
 inx
 inx
 inx
 iny
 cpy #8
 bne @line
 lda #1
 jsr Unmasked
 stz Window, x ; the end
 lda #$01 ; HDMA 5: two registers once a line, $2126 and $2127
 sta f:$004350
 lda #$26
 sta f:$004351
 lda #$7E
 sta f:$004354
 rep #$20
.a16
 lda #Window
 sta f:$004352
 sep #$20
.a8
 lda #$02 ; BG3 in window 1
 sta f:$002124
 lda #$04 ; masked on the main screen
 sta f:$00212E
 lda HdmaMap
 ora #$20
 sta f:$00420C
 plb
 plp
 rtl
@hidden:
 lda #0
 sta f:$00212E
 lda HdmaMap
 sta f:$00420C
 plb
 plp
 rtl

; (A8, I16, DBR $7E, the OAM address at entry 2) the scroll bar at the screen's right edge, as the GB's at 160x144
; (src/ui/scrollbar.asm): the thumb (OBJ tile 3, the pointer's palette) 6 pixels wide over the track's 2 pixel line
; (palette 0's colour 1, the cursor's). The track is 32x32 OBJs whose first column alone is on screen (tiles 4,
; 20, 36 and 52), 32 lines apart, the last ending at the track's end: 7 at most, not 28 8x8 ones (VBlank is short)
Bar:
 lda #$01 ; the tiles by DMA (channel 1, as PresentPalette's): VMAIN is the pointer's
 sta f:$004310
 lda #$18
 sta f:$004311
 lda #$7E
 sta f:$004314
 ldx #0
@tile:
 rep #$20
.a16
 lda BarVram, x
 sta f:$002116
 lda BarSource, x
 sta f:$004312
 lda #32
 sta f:$004315
 sep #$20
.a8
 lda #2
 sta f:$00420B
 inx
 inx
 cpx #10
 bne @tile
 lda #256 - 6 ; the thumb
 sta f:$002104
 lda _scroll_bar + 2
 dec a
 sta f:$002104
 lda #3
 sta f:$002104
 lda #$34
 sta f:$002104
 ldy #0 ; the track's OBJs
 lda _scroll_bar
 sta BarY
 lda _scroll_bar + 1
 sta BarLeft
@track:
 lda #256 - 4
 sta f:$002104
 lda BarLeft
 cmp #32
 lda BarY
 bcs @y
 cpy #0
 beq @y
 clc ; the last: 32 lines up from the end
 adc BarLeft
 sec
 sbc #32
@y:
 dec a
 sta f:$002104
 lda #4
 sta f:$002104
 lda #$30 ; priority 3, palette 0
 sta f:$002104
 iny
 lda BarY
 clc
 adc #32
 sta BarY
 lda BarLeft
 sec
 sbc #32
 sta BarLeft
 beq @high
 bcs @track
@high: ; their size bits (large) in the high table, every other entry small as PresentCursor left it
 lda #0
 sta f:$002102
 lda #1
 sta f:$002103
 lda High0, y
 sta f:$002104
 lda High1, y
 sta f:$002104
 lda High2, y
 sta f:$002104
 rts

; by the track's OBJ count (entries 3 on): the high table's bytes for entries 0-3, 4-7 and 8-11
High0: .byte 0, $80, $80, $80, $80, $80, $80, $80
High1: .byte 0, 0, $02, $0A, $2A, $AA, $AA, $AA
High2: .byte 0, 0, 0, 0, 0, 0, $02, $0A
BarVram: .word $6030, $6040, $6140, $6240, $6340 ; OBJ tiles 3, 4, 20, 36, 52
BarSource: .word Thumb, Track, Track, Track, Track

; 4bpp. The thumb: the GB's (the UI font's tile 10), its colours 3 and 1 black (1), 2 white (2)
Thumb:
 .byte %11111100, %00000000
 .byte %10000100, %01111000
 .byte %01111000, %10000100
 .byte %10000100, %01111000
 .byte %11111100, %00000000
 .res 6, 0
 .res 16, 0
; the track's line: pixels 1 and 2 of the 4 on screen, colour 1
Track:
 .repeat 8
 .byte %01100000, 0
 .endrepeat
 .res 16, 0

; A = lines without the window (left 255, right 0: no pixels) at Window + X, X past it
Unmasked:
 sta Window, x
 lda #$FF
 sta Window + 1, x
 stz Window + 2, x
 inx
 inx
 inx
 rts

; the arrow's pixels on each line, less one (Arrow below)
Widths: .byte 0, 1, 2, 3, 4, 5, 3, 1

; 8x8, 4bpp: plane 0 the outline (colour 1), plane 1 the fill (colour 2); hot spot at the top left
Arrow:
 .byte %10000000, %00000000
 .byte %11000000, %00000000
 .byte %10100000, %01000000
 .byte %10010000, %01100000
 .byte %10001000, %01110000
 .byte %10000100, %01111000
 .byte %10110000, %01000000
 .byte %11000000, %00000000
 .res 16, 0

; From PresentCursor (kernel.c, A8 I8, DBR $7E, in VBlank): the OAM hidden, the cursor as entry 0, the pointer and the
; scroll bar (FarPointer), then the kept selections' carets (CURSOR's tail: kernel.c's carets) from entry CARET_OAM
.a8
.i8
FarPresentCursor:
 lda #0
 sta f:$002102
 sta f:$002103
 jsl $7E0000+FarHide
 lda #0
 sta f:$002102
 sta f:$002103
 lda _cursor_row
 ldx _cursor_x
 ldy _cursor_look
 jsr Sprite
 jsl $7E0000+FarPointer
 lda #CARET_OAM * 2 ; a word address
 sta f:$002102
 lda #0
 sta f:$002103
 tax
@caret:
 cpx _caret_bytes
 bcs @done
 phx
 lda _carets + 1,x
 pha
 lda _carets,x
 plx
 ldy #SGBFS_CURSOR_NORMAL
 jsr Sprite
 plx
 inx
 inx
 bra @caret
@done:
 rtl

; A8 I8: A = a row, X = x, Y = a look (SGBFS_CURSOR_*): the next OAM entry, the cursor's tile (TEXT 1's: a row 4
; lines and tile 1, 4 lines)
Sprite:
 pha
 txa
 sta f:$002104
 pla
 cpy #SGBFS_CURSOR_HIDDEN
 beq @hide
 asl
 asl
 ldx _text_mode
 bne @y
 asl
 bra @y
@hide:
 lda #$F0
@y:
 sta f:$002104
 lda _text_mode
 sta f:$002104
 lda #$30
 cpy #SGBFS_CURSOR_WHITE
 bcc @look
 ora #2 ; white: OBJ palette 1
@look:
 sta f:$002104
 rts

; From draw (kernel.c's Spans: A8 I8, DBR $7E, the Row in A (low) and X): its other selections (Row.spans, ROW's
; tail: columns, end 255 the right edge) over its raster, as pixels() puts its own; a column's x is the widths of the
; characters before it (their attributes' low nibbles), past them the row's end
FarSpans:
 php
 sta $1166
 stx $1167
 rep #$30
.a16
.i16
 lda #ROW_SPANS
@pair:
 sta $1168 ; the pair's offset in the row
 clc
 adc $1166
 tax
 lda a:0,x
 sta $116A ; first, end
 and #$00FF
 jsr Column
 sta _pixel_start
 lda $116B
 and #$00FF
 jsr Column
 sta _pixel_end
 jsr SelectRaster
 lda $1168
 inc
 inc
 cmp #ROW_SPANS + 2 * SGBFS_ROW_SPANS
 bcc @pair
 plp
 rtl

; A16 I16: A = a column of row $1166 (255: the right edge) -> A = its x
Column:
 cmp #255
 bne @chars
 lda #SGBFS_WIDTH
 rts
@chars:
 ldx $1166
 sep #$20
.a8
 cmp a:ROW_N,x
 bcc @in
 lda a:ROW_N,x
@in:
 rep #$20
.a16
 and #$00FF
 tay ; the characters before it
 txa
 clc
 adc #ROW_ATTRS
 tax
 stz $116C
@add:
 dey
 bmi @x
 lda a:0,x
 and #$000F
 clc
 adc $116C
 sta $116C
 inx
 bra @add
@x:
 lda $116C
 rts

; From the image's SelectRaster (cache.s): it moved here, the image full
.a8
.i8
FarSelectRaster:
 jsr SelectRaster
 rtl

; Recolor selected pixels directly in the cached row's working bitplanes (pixel_start up to pixel_end).
; ShadeColors maps selected paper 0->1, preserves 1/2/3, and maps accents 4..7->3.
; For selection mask m: p0 |= m & (~p1 | p2), p1 |= m & p2, p2 &= ~m.
; Color 2 is always dim ink (BlitGlyph never emits accent color 2).
; This preserves dim glyphs, icons, clipping and italic overlaps exactly.
SelectRaster:
 php
 rep #$30
.a16
.i16
 lda _pixel_start
 cmp _pixel_end
 bcc @range
 plp
 rts
@range:
 and #$FFF8
 asl
 asl
 sta $1160 ; first tile's byte offset
 lda _pixel_end
 dec
 and #$FFF8
 asl
 asl
 sta $1162 ; last tile's byte offset
 ldx $1160
@tile:
 sep #$20
.a8
 lda #$FF
 sta $1164
 rep #$20
.a16
 cpx $1160
 bne @right
 lda _pixel_start
 and #7
 tay
 sep #$20
.a8
 lda LeftMasks,y
 sta $1164
@right:
 rep #$20
.a16
 cpx $1162
 bne @maskReady
 lda _pixel_end
 and #7
 tay
 sep #$20
.a8
 lda RightMasks,y
 and $1164
 sta $1164
@maskReady:
 sep #$20
.a8
 ldy #8
@scanline:
 lda _raster+16,x
 sta $1165 ; original plane 2
 lda _raster+1,x
 eor #$FF
 ora $1165
 and $1164
 ora _raster,x
 sta _raster,x
 lda $1165
 and $1164
 ora _raster+1,x
 sta _raster+1,x
 lda $1164
 eor #$FF
 and $1165
 sta _raster+16,x
 inx
 inx
 dey
 bne @scanline
 ; X now points halfway through this tile; advance over planes 2/3.
 rep #$20
.a16
 txa
 clc
 adc #16
 tax
 phx
 sep #$30
.a8
.i8
 jsl $7F0000+FarCapture
 rep #$30
.a16
.i16
 plx
 cpx $1162
 bcc @more
 beq @more
 plp
 rts
@more:
 jmp @tile
LeftMasks: .byte $FF,$7F,$3F,$1F,$0F,7,3,1
RightMasks: .byte $FF,$80,$C0,$E0,$F0,$F8,$FC,$FE
