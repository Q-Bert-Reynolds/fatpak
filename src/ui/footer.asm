FIXED "Footer dispatch"
_FooterTick:: BANKED_C _footer_Tick
_FooterPoll:: BANKED_C _footer_Poll
_FooterCompose::
  call FarCallInline
  DB BANK(FooterCompose)
  DW FooterCompose

DEF FOOTER_PAGE EQU 4
PAGE FOOTER_PAGE
; Compose the right-aligned clock without a row-sized temporary. The marker
; and seven clock characters occupy the last eight cells of either stride.
FooterCompose:
  push de;the hints' button icons as the last input's (input_keys): the pad's buttons, or the keyboard's keys
  ld hl, FooterPadIcons
  ldh a, [input_keys]
  and a
  jr z, .icons
  ld hl, FooterKeyIcons
.icons
  ld a, [_screen_stride]
  sub 8
  ld b, a
.iconChar
    push hl
  .pair
      ld a, [hli]
      and a
      jr z, .iconNext
      ld c, a
      ld a, [de]
      cp a, c
      ld a, [hli]
      jr nz, .pair
    ld [de], a
  .iconNext
    pop hl
    inc de
    dec b
    jr nz, .iconChar
  pop de
  ld a, [_footer_ready]
  and a
  jr nz, .ready
  push de
  call _footer_Poll
  pop de
.ready
  ld a, [_screen_stride]
  sub 8
  ld b, a
  ld c, 1
.scan
  ld a, b
  and a
  jr z, .fill
  ld a, [de]
  cp FOOTER_MARKER
  jr z, .fill
  ld l, a
  ld a, [_screen_cells];512x448: a column each, as RenderTextWidth has it (a call each cost a fifth of
  and a;a frame a key, 2026-11-26)
  jr z, .measure
  ld a, l
  and a
  jr z, .measured;(no width)
  ld l, 4
  jr .measured
.measure
  ld h, 0
  push bc
  push de
  push hl;char followed by zero, for RenderTextWidth
  ld hl, sp+0
  ld d, h
  ld e, l
  call _RenderTextWidth
  pop hl
  pop de
  pop bc
  ld l, a;width
.measured
  ld a, [_screen_width]
  sub 48
  sub c
  cp l
  jr c, .fill
  ld a, c
  add l
  ld c, a
  inc de
  dec b
  jr .scan
.fill
  inc b;include the clock-position marker itself
  ld a, FOOTER_MARKER
.marker
  ld [de], a
  inc de
  dec b
  jr nz, .marker
  push de
  ld b, 7
  ld a, ' '
.blank
  ld [de], a
  inc de
  dec b
  jr nz, .blank
  pop de
  ld hl, _footer_time
.time
  ld a, [hli]
  and a
  ret z
  ld [de], a
  inc de
  jr .time

;the hints' icons, each another's: a button's and the key that does the same (A: Enter, B: Backspace, Select: Tab,
;Start: Escape's menu), 0 ends
FooterKeyIcons:
  DB  1, "↵", 2, "⌫", 3, "⭾", 4, "", 0
FooterPadIcons:
  DB "↵", 1, "⌫", 2, "⭾", 3, "", 4,  0
END_PAGE
