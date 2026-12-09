; iGKBv2: the adapter with the raw HID event firmware (~/Projects/insideGadgetsUSB, README "Wire behavior",
; protocol/input_events.c). A press is its HID usage, F0 <usage> its release; modifiers are keys (E0-E7);
; E8 <dx> <dy> mouse motion, E9 <wheel>, EA <pan>, EB-EF mouse buttons; A5-AF, F1-F4, F9 gamepad buttons,
; F5/F6 <x> <y> sticks, F7/F8 <value> triggers, FA-FD the player. Payload bytes take every value, 00 and FF
; too: 00 is the link's idle byte only between events. The firmware repeats nothing, so held keys repeat here.
; IGKB2.DRV alone (KB_TYPE_IGKB2), SGBIGKB2.DRV with the SNES mouse (KB_TYPE_SNES_IGKB2, SNES_IGKB2_DRIVER).
IF !DEF(SYS_INFO_SGBFS)
DEF SYS_INFO_SGBFS EQU %00000100 ; (src/gbdk.asm's: fullscreen terminal active)
ENDC
DEF IGKB2_BUDGET EQU 4;bytes a frame (each about 1 ms); an event begun is finished past it
DEF IGKB2_CAPS EQU 1;IGKB2Keys: Caps Lock (the GB keeps it: the firmware sends the key)

IGKB2Process::
  ld a, [kb_type]
IF DEF(SNES_IGKB2_DRIVER)
  cp KB_TYPE_SNES_IGKB2
  ret nz
  ld a, [igkb_ready];(the SNES mouse's code sets it after this, the frame's first)
  and a
  call z, IGKB2Reset
ELSE
  cp KB_TYPE_IGKB2
  ret nz
  ld a, [igkb_ready]
  and a
  jr nz, .frame
  inc a
  ld [igkb_ready], a
  ld a, 80
  ld [_mouse_x], a
  ld a, 72
  ld [_mouse_y], a
  xor a
  ld [igkb_timeout], a
  ld [igkb_double], a
  ld [igkb_nav], a
  ld [igkb_action], a
  call IGKB2Reset
  ld a, [_render_frames]
  ld [igkb_tick], a
  ld a, [_render_frames+1]
  ld [igkb_tick+1], a
.frame
  call IGKBMouseFrame
ENDC
  call IGKB2Repeat
  ld a, IGKB2_BUDGET
  ld [igkb_budget], a
.read
  ldh a, [rSC]
  bit 7, a
  ret nz
  ldh a, [rSB]
  ld b, a
  xor a
  ldh [rSB], a
  ld a, SCF_START | SCF_SOURCE
  ldh [rSC], a
  ld a, [igkb2_prefix]
  or b
  ret z;idle: 00 between events
  ld a, [kb_buffer_write];every byte of an event for TEST, 00 and FF too
  ld e, a
  ld d, 0
  ld hl, kb_scan_code_buffer
  add hl, de
  ld [hl], b
  ld hl, kb_error_buffer
  add hl, de
  ld [hl], d
  inc a
  and KB_SCAN_CODE_COUNT-1
  ld [kb_buffer_write], a
  ld hl, kb_interrupt_count
  inc [hl]
  ld a, b
  call IGKB2Byte
  ld hl, igkb_budget
  dec [hl]
  jr nz, .next
  inc [hl]
  ld a, [igkb2_prefix]
  and a
  ret z
.next
  ldh a, [rSC]
  bit 7, a
  jr nz, .next;internal clock: one byte time
  jr .read

IGKB2Reset:
  xor a
  ld hl, igkb2_prefix
  ld c, igkb2_end - igkb2_prefix
.clear
  ld [hli], a
  dec c
  jr nz, .clear
  ld [igkb_flags], a
  ret

; A = a byte of the stream
IGKB2Byte:
  ld hl, igkb2_prefix
  ld c, [hl]
  inc c
  dec c
  jr nz, .payload
  ; F0 E9 EA F7 F8 take a byte, E8 F5 F6 two
  cp $E8
  jr z, .prefix
  cp $E9
  jr z, .prefix1
  cp $EA
  jr z, .prefix1
  cp $F0
  jr z, .prefix1
  cp $F5
  jp c, IGKB2Key
  cp $F7
  jr c, .prefix
  cp $F9
  jp nc, IGKB2Key
.prefix1
  ld [hli], a
  ld [hl], 1;payload bytes still to come
  ret
.prefix
  ld [hli], a
  ld [hl], 2
  ret
.payload
  inc hl
  dec [hl]
  jr z, .event
  inc hl
  ld [hl], a;igkb2_first
  ret
.event
  ld b, a;the last byte
  xor a
  ld [igkb2_prefix], a
  ld a, c
  cp $F0
  jr z, .release
  cp $E8
  jr z, IGKB2MouseMove
  cp $E9
  jr z, IGKB2Wheel
  cp $F5
  ret nz;the pan, right stick and triggers: unused
  ; the left stick as the d-pad, half way out (up is positive)
  ; (+ 64: -64 to 63 are 0 to 127, out right or up 128 to 191, left or down 192 to 255)
  ld a, [igkb2_first];x
  ld c, 0
  add 64
  bit 7, a
  jr z, .y
  ld c, PADF_RIGHT
  bit 6, a
  jr z, .y
  ld c, PADF_LEFT
.y
  ld a, b
  add 64
  bit 7, a
  jr z, .stick
  ld e, PADF_UP
  bit 6, a
  jr z, .vertical
  ld e, PADF_DOWN
.vertical
  ld a, c
  or e
  ld c, a
.stick
  ld a, c
  ld [igkb2_stick], a
  jp IGKB2Pad
.release
  ld a, KB_FLAG_RELEASE
  ld [kb_flags], a
  ld a, b
  call IGKB2Key
  xor a
  ld [kb_flags], a
  ret

; B = the wheel: positive up, a line a notch (KEY_UP or KEY_DOWN; the menus' and lists' selection too)
IGKB2Wheel:
  ld a, b
  and a
  ret z
  ld c, KEY_UP
  bit 7, a
  jr z, .count
  cpl
  inc a
  ld c, KEY_DOWN
.count
  cp 4
  jr c, .key
  ld a, 3;(a fast spin: the queue's 16 events stay the keys')
.key
  ld b, a
.loop
  push bc
  ld a, c
  call KBHandleEditorKey
  pop bc
  dec b
  jr nz, .loop
  ret

; [igkb2_first] = dx, B = dy, signed; the pointer stays on the GB's 160x144 (in the SGB's fullscreen the
; SNES mouse's: the kernel draws that pointer)
IGKB2MouseMove:
  call IGKB2Fullscreen
  ret nz
  ld a, [igkb2_first]
  ld e, a
  ld a, [_mouse_x]
  ld c, 160
  call .add
  ld [_mouse_x], a
  ld e, b
  ld a, [_mouse_y]
  ld c, 144
  call .add
  ld [_mouse_y], a
  jp IGKBMouseReport
.add; A + signed E, within 0 to C - 1
  bit 7, e
  jr z, .positive
  add e
  ret c
  xor a
  ret
.positive
  add e
  jr c, .limit
  cp c
  ret c
.limit
  ld a, c
  dec a
  ret

IGKB2Fullscreen:;nz in the SGB's fullscreen
  ldh a, [sys_info]
  and SYS_INFO_SGBFS
  ret

; A = a usage pressed, or released with KB_FLAG_RELEASE
IGKB2Key:
  cp $66
  jp c, IGKB2Keyboard
  sub $A5
  ret c
  cp $AF+1-$A5
  jr c, .gamepad
  sub $DE-$A5
  ret c
  cp 2
  jr c, .layer
  sub 2
  cp 8
  jr c, .modifier
  sub $EB-$E0
  ret c
  cp 3
  jr c, .mouse
  sub $F1-$EB
  ret c
  cp 4
  ret nc;F9 misc and FA-FD the player: unused
  add $AF+1-$A5;the d-pad after the buttons
.gamepad
  ld e, a
  ld d, 0
  ld hl, IGKB2PadBits
  add hl, de
  ld b, [hl]
  ld hl, igkb2_pad
  call IGKB2SetBits
  jr IGKB2Pad
.layer;the chatpad's Green and Orange, held like modifiers
  inc a
  ld b, a
  ld hl, igkb2_layer
  jr IGKB2SetBits
.mouse
  call IGKB2Bit
  ld hl, igkb_flags
  call IGKB2SetBits
  call IGKB2Fullscreen
  ret nz
  jp IGKBMouseReport
.modifier;E0-E7: left Ctrl, Shift, Alt, GUI, then the right ones
  call IGKB2Bit
  ld hl, igkb2_mods
  call IGKB2SetBits
  ld c, a;both sides together
  swap a
  or c
  ld c, a
  ld hl, kb_modifiers
  ld a, [hl]
  ld e, a;was Super held
  and KB_MOD_SCROLL_LOCK | KB_MOD_NUM_LOCK | KB_MOD_CAPS_LOCK
  bit 0, c
  jr z, .shift
  or KB_MOD_CTRL
.shift
  bit 1, c
  jr z, .alt
  or KB_MOD_SHIFT
.alt
  bit 2, c
  jr z, .super
  or KB_MOD_ALT
.super
  bit 3, c
  jr z, .store
  or KB_MOD_SUPER
.store
  ld [hl], a
  ld a, e
  cpl
  and [hl]
  and KB_MOD_SUPER
  ret z
  ld a, KEY_MENU;Super pressed: the menu, as PS/2's (KBHandleEditorKey ignores releases)
  jp KBHandleEditorKey

IGKB2Pad:;the gamepads' buttons and left stick as the GB's (UpdateInput adds them to the pad's)
  ld a, [igkb2_pad]
  ld hl, igkb2_stick
  or [hl]
  ldh [kb_button_state], a
  ret

IGKB2Bit:;B = 1 << A
  ld b, 1
  inc a
.shift
  dec a
  ret z
  sla b
  jr .shift

; [HL] |= B when pressed, &= ~B with KB_FLAG_RELEASE; returns it in A
IGKB2SetBits:
  ld a, [kb_flags]
  and KB_FLAG_RELEASE
  ld a, b
  jr z, .press
  cpl
  and [hl]
  ld [hl], a
  ret
.press
  or [hl]
  ld [hl], a
  ret

; A = a keyboard usage below $66, pressed or released
IGKB2Keyboard:
  sub 4
  ret c
  ld c, a
  ld b, 0
  ld a, [igkb2_layer]
  and a
  jr z, .plain
  ld hl, IGKB2Chatpad;the chatpad's symbol for the layer held (the ASCII ones: Latin-1 isn't a key)
.find
  ld a, [hli]
  and a
  jr z, .plain
  sub 4
  cp c
  jr z, .symbol
  inc hl
  inc hl
  jr .find
.symbol
  ld a, [igkb2_layer]
  rra
  jr c, .green
  inc hl
.green
  ld a, [hl]
  and a
  jr nz, .key
.plain
  ld hl, IGKB2Keys
  add hl, bc
  ld a, [hl]
  and a
  ret z
  cp IGKB2_CAPS
  jp z, .caps
  ld b, a
  ld a, [kb_modifiers]
  ld e, a
  ld a, c
  cp $1E-4
  jr nc, .shifted
  ; a letter: Shift or Caps Lock, not both
  ld a, e
  and KB_MOD_CAPS_LOCK
  jr z, .noCaps
  ld a, KB_MOD_SHIFT
.noCaps
  xor e
  and KB_MOD_SHIFT
  ld a, b
  jr z, .key
  sub 'a'-'A'
  jr .key
.shifted
  cp $38+1-4
  ld a, b
  jr nc, .key
  bit 6, e;KB_MOD_SHIFT
  jr z, .key
  ld hl, IGKB2Shifted-($1E-4)
  ld d, 0
  ld e, c
  add hl, de
  ld a, [hl]
  and a
  jr nz, .key
  ld a, b
.key
  ; a pressed key repeats while held: characters, Backspace, Tab, Enter, Delete and the arrows to
  ; Page Down (not Escape, Insert, the menu or the function keys)
  ld b, a
  ld a, [kb_flags]
  and KB_FLAG_RELEASE
  jr nz, .released
  ld a, b
  cp KEY_INSERT
  jr nc, .dispatch
  cp KEY_ESCAPE
  jr z, .dispatch
  ld hl, igkb2_held
  ld [hl], c;its usage - 4 + 1 (0 is none)
  inc [hl]
  inc hl
  ld [hl], a;igkb2_held_key
  inc hl
  ld [hl], PAD_REPEAT_DELAY;igkb2_timer
  jr .dispatch
.released
  ld hl, igkb2_held
  ld a, [hl]
  dec a
  cp c
  jr nz, .dispatch
  ld [hl], 0
.dispatch
  ld a, b
  cp KEY_BACKSPACE
  jp z, KBHandleBackspace
  cp KEY_TAB
  jp z, KBHandleTab
  cp KEY_ENTER
  jp z, KBHandleEnter
  cp KEY_ESCAPE
  jp z, KBHandleEscape
  cp KEY_DELETE
  jp z, KBHandleDelete
  cp KEY_LEFT
  jp c, KBHandleCharacter
  cp KEY_DOWN+1
  jp nc, KBHandleEditorKey
  ld e, a;an arrow: the d-pad outside the editor (pressed and released)
  ld a, [kb_mode]
  cp KB_MODE_EDITOR
  ld a, e
  jp z, KBHandleEditorKey
  sub KEY_LEFT
  ld e, a
  ld d, 0
  ld hl, IGKB2Arrows
  add hl, de
  ld a, [hl]
  jp KBHandleArrowKey
.caps
  ld a, [kb_flags]
  and KB_FLAG_RELEASE
  ret nz
  ld hl, kb_modifiers
  ld a, [hl]
  xor KB_MOD_CAPS_LOCK
  ld [hl], a
  ret

; once a frame: the held key again at the d-pad's rate, while its last one has been taken
IGKB2Repeat:
  ld hl, igkb2_held
  ld a, [hli]
  and a
  ret z
  ld a, [hli];igkb2_held_key
  dec [hl];igkb2_timer
  ret nz
  inc [hl]
  ld b, a
  ld a, [kb_event_read]
  ld hl, kb_event_write
  cp [hl]
  ret nz
  ld a, PAD_REPEAT_RATE
  ld [igkb2_timer], a
  ld a, b
  jp KBHandleEditorKey

IGKB2Arrows:;KEY_LEFT, KEY_RIGHT, KEY_UP, KEY_DOWN
  DB PADF_LEFT, PADF_RIGHT, PADF_UP, PADF_DOWN
IGKB2PadBits:;A5-AF by position (east is the GB's A: Nintendo's layout), then F1-F4 the d-pad
  DB PADF_B, PADF_A, 0, 0, 0, 0, PADF_SELECT, PADF_START, 0, 0, 0
  DB PADF_UP, PADF_DOWN, PADF_LEFT, PADF_RIGHT

; HID usages 4 to $65: characters, KEY_*, IGKB2_CAPS or 0 (nothing)
IGKB2Keys:
  DB "abcdefghijklmnopqrstuvwxyz"
  DB "1234567890"
  DB KEY_ENTER, KEY_ESCAPE, KEY_BACKSPACE, KEY_TAB, " -=[]", 92, "#;'`,./"
  DB IGKB2_CAPS
  DB KEY_F1, KEY_F2, KEY_F3, KEY_F4, KEY_F5, KEY_F6, KEY_F7, KEY_F8, KEY_F9, KEY_F10, KEY_F11, KEY_F12
  DB 0, 0, 0, KEY_INSERT, KEY_HOME, KEY_PAGE_UP, KEY_DELETE, KEY_END, KEY_PAGE_DOWN;Print Screen, Scroll Lock, Pause
  DB KEY_RIGHT, KEY_LEFT, KEY_DOWN, KEY_UP
  DB 0, "/*-+", KEY_ENTER, "1234567890.";Num Lock, the keypad (digits whatever Num Lock: the GB can't light it)
  DB 92, KEY_MENU;the non-US backslash, Application
; with Shift: usages $1E to $38 (0: as without it)
IGKB2Shifted:
  DB "!@#$%^&*()"
  DB 0, 0, 0, 0, 0, "_+", 123, 125, "|~:", 34, "~<>?"

; the Xbox 360 chatpad: a usage, Green's and Orange's symbols (protocol/chatpad_symbols.c), 0 where that
; isn't ASCII: the plain key then (Orange+E, é, types e). Keys with neither aren't listed.
IGKB2Chatpad:
  DB $14, "!", 0, $1A, "@", 0, $15, "#$", $17, "%", 0, $1C, "^", 0, $18, "&", 0
  DB $0C, "*", 0, $12, "(", 0, $13, ")=", $04, "~", 0, $07, 123, 0, $09, 125, 0
  DB $0B, "/", 92, $0D, "'", 34, $0E, "[", 0, $0F, "]", 0, $36, ":;", $1D, "`", 0
  DB $19, "-_", $05, "|+", $11, "<", 0, $10, ">", 0, $37, "?", 0
  DB 0

; the driver's own page-15 RAM (WRAM0 is full); IGKB2Reset clears it
igkb2_prefix: DB 0;the event begun (its prefix), 0 between events
igkb2_count: DB 0;its payload bytes still to come
igkb2_first: DB 0;the first of two
igkb2_mods: DB 0;the modifiers held: bit n is usage $E0 + n
igkb2_layer: DB 0;the chatpad's Green (bit 0) and Orange (bit 1)
igkb2_pad: DB 0;the gamepads' buttons held (PADF_*)
igkb2_stick: DB 0;the left stick's d-pad
igkb2_held: DB 0;the key repeating: its usage - 3, 0 for none
igkb2_held_key: DB 0;its key
igkb2_timer: DB 0;frames to its next
igkb2_end:

INCLUDE "src/keyboard/driver_mouse.asm"
