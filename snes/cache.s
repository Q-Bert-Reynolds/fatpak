; Unselected 4bpp rows, indexed by the physical BG1 ring slot.
; Slots 0..15: $7E:6000..9FFF; slots 16..31: $7F:C000..FFFF.
; kernel.cfg reserves both intervals. Scratch $1160..1170 and DP $E6..E8
; are separate from the raster, glyph, ICD2 and cc65 runtime scratch.
.setcpu "65816"
.export _CacheRaster, _RestoreRaster, _SelectRaster, _Spans
.import _raster, _pixel_start, _pixel_end, _Capture, FarSelectRaster, FarSpans
.segment "CODE"
.a8
.i8

; A=slot. Called with 16-bit A/X/Y; returns 16-bit A/X/Y.
.a16
.i16
CacheAddress:
 and #255
 cmp #16
 bcc @low
 and #15
 xba
 asl
 asl
 clc
 adc #$C000
 sta $E6
 sep #$20
.a8
 lda #$7F
 bra @bank
@low:
.a16
 xba
 asl
 asl
 clc
 adc #$6000
 sta $E6
 sep #$20
.a8
 lda #$7E
@bank:
 sta $E8
 rep #$20
.a16
 ldy #0
 rts

; Long indirect addressing reaches both cache banks without changing DBR.
.macro CopyRaster Name, Store
.a8
.i8
Name:
 php
 rep #$30
.a16
.i16
 jsr CacheAddress
@chunk:
 .repeat 16
  .if Store
   lda _raster,y
   sta [$E6],y
  .else
   lda [$E6],y
   sta _raster,y
  .endif
  iny
  iny
 .endrepeat
 tya
 and #255
 bne @copied
 phy
 sep #$30
.a8
.i8
 jsr _Capture
 rep #$30
.a16
.i16
 ply
@copied:
 cpy #1024
 bcs @done
 jmp @chunk
@done:
 plp
 rts
.endmacro
CopyRaster _CacheRaster, 1
CopyRaster _RestoreRaster, 0

; Selection over the cached row (pixel_start up to pixel_end), and Spans: mouse.s's
.a8
.i8
_SelectRaster: ; (mouse.s's, the image full)
 jsl $7E0000+FarSelectRaster
 rts
_Spans: ; (mouse.s's)
 jsl $7E0000+FarSpans
 rts
