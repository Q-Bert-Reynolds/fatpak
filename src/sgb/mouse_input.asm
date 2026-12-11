; Read the SNES bridge mailbox. B/E = before/after commit, C = X, D = Y.
SNESMouseRead:
  call SGBInputBegin; protect P1 without missing the LCD's raster interrupts
  push af
  call SNESMouseSelectOne
  call .nextRead
  ld b, a
  call .nextRead
  ld c, a
  call .nextRead
  ld d, a
  call .next
  call .nextRead
  ld e, a
  ld l, 3
.last
  call .next
  dec l
  jr nz, .last
  pop af
  jp SGBInputEnd
.next
  ld a, $10
  ldh [rP1], a
  ld a, $30
  ldh [rP1], a
  ret
.nextRead
  call .next
.read;(H its low nibble)
  ld a, $20
  ldh [rP1], a
REPT 6
  ldh a, [rP1]
ENDR
  and 15
  ld h, a
  ld a, $10
  ldh [rP1], a
REPT 6
  ldh a, [rP1]
ENDR
  and 15
  swap a
  or h
  ret

