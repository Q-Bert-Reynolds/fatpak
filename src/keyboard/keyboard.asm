INCLUDE "src/keyboard/ps2_keys.asm";PS/2 keys codes

;kb_type
DEF KB_TYPE_NONE EQU 0
DEF KB_TYPE_PS2  EQU 1
DEF KB_TYPE_IGKB EQU 2
DEF KB_TYPE_MOUSE EQU 3;legacy experimental mouse protocol, not a menu choice
DEF KB_TYPE_SNES_MOUSE EQU 4;the SGB's drivers, the SNES mouse in port 2 with: a PS/2 keyboard (SGBMOUSE.DRV),
DEF KB_TYPE_SNES_ONLY EQU 5;no keyboard (SGBMOUSE.DRV too),
DEF KB_TYPE_SNES_IGKB EQU 6;the iGKB (SGBIGKB.DRV)
DEF KB_TYPE_IGKB2 EQU 7;the iGKB with the raw HID event firmware, iGKBv2 (IGKB2.DRV)
DEF KB_TYPE_SNES_IGKB2 EQU 8;the SGB's, the SNES mouse with iGKBv2 (SGBIGKB2.DRV)
DEF KB_DRIVER_SIZE EQU $8C0;the SGB driver (PS/2 and the SNES mouse) is the biggest
DEF KB_DRIVER_BLOCKS EQU (KB_DRIVER_SIZE + 511) / 512;ModDriver(block) copies one

;kb_mode
DEF KB_MODE_NONE    EQU 0
DEF KB_MODE_BUTTONS EQU 1
DEF KB_MODE_EDITOR  EQU 4;key presses are queued as key events

DEF KB_EVENT_COUNT EQU 16;must be a power of 2
DEF KB_SCAN_CODE_COUNT EQU 64;must be a power of 2

;kb_error
DEF PS2_ERROR_TIMEOUT      EQU %100000
DEF PS2_ERROR_UNKNOWN_CODE EQU %010000
DEF PS2_ERROR_KEYBOARD     EQU %001000
DEF PS2_ERROR_START_BIT    EQU %000100
DEF PS2_ERROR_PARITY_BIT   EQU %000010
DEF PS2_ERROR_FINISH_BIT   EQU %000001

DEF KB_FLAG_RELEASE  EQU %00000001 ;$PS2 code $F0
DEF KB_FLAG_EXTENDED EQU %00000010 ;$PS2 code $E0

SECTION "Keyboard Vars", WRAM0
;PS/2 scan codes are 11 bits (S0123456 7PFxxxxx):
; - (S)tart (always 0)
; - Data Bits (0-7) in reverse order
; - Odd (P)arity Bit - if the sum of bits 1-A (data bits + parity) is even, error
; - (F)inish Bit (always 1)
;insideGadgets' USB scan codes are 8-bit
; - most data sent directly as ASCII, including shifted keys
; - some data comes through as USB HID codes
; - the rest are incorrectly converted ASCII codes that can sometimes be converted back to HID codes

kb_scan_code:: DB
_kb_scan_code_buffer::
kb_scan_code_buffer:: DS KB_SCAN_CODE_COUNT;holds last scan codes
_kb_error_buffer::
kb_error_buffer:: DS KB_SCAN_CODE_COUNT;holds last error codes
_kb_buffer_write::
kb_buffer_write:: DB
kb_buffer_read:: DB
_kb_interrupt_count::
kb_interrupt_count:: DB
kb_error:: DB;xxTUKSPF - (T)imeout, (U)nknown Scan Code, (K)eyboard $00 or $FF, (S)tart Bit, (P)arity Bit, (F)inish Bit
_kb_error_count::
kb_error_count:: DB
kb_modifiers:: DB ;FSCAUPNL - (F)unction, (S)hift, (C)trl, (A)lt, S(U)per, Ca(P)s Lock, (N)um Lock, Scro(L)l Lock
kb_flags:: DB;xxxxxxER - (E)xtended key flag, (R)elease key flag
_kb_type::
kb_type:: DB
_kb_driver:: DB;persisted choice; immediately follows kb_type (driver ABI 11)
kb_mode:: DB
kb_event_buffer:: DS KB_EVENT_COUNT*2;key, modifiers
kb_event_write:: DB
kb_event_read:: DB
kb_held_key: DB;PS/2 arrow key held in editor mode (d-pad flag), 0 = none
kb_repeat_timer: DB

SECTION "Keyboard Code Bank 0", ROM0
INCLUDE "src/keyboard/ps2_interrupt.asm"

_KBPeekKey::;returns the next event's key in a without popping it (KEY_NONE if queue is empty)
  ld a, [kb_event_read]
  ld hl, kb_event_write
  cp a, [hl]
  ld a, KEY_NONE
  ret z
  ld a, [kb_event_read]
  ld l, a
  ld h, 0
  add hl, hl
  ld de, kb_event_buffer
  add hl, de
  ld a, [hl]
  ret

_KBStopKey::;a = 1 if the next event is Escape, or C with Ctrl (popped); else 0, the queue as it was (BuildPoll)
  call _KBPeekKey;hl: the event's key, if there is one
  cp a, KEY_ESCAPE
  jr z, .pop
  or a, $20
  cp a, 'c'
  jr nz, .none
  inc hl
  ld a, [hl];its modifiers
  and a, KB_MOD_CTRL
  ret z
.pop
  call _KBPopEvent
  ld a, 1
  ret
.none
  xor a, a
  ret

_KBPopEvent::
KBPopEvent::;returns key in c (KEY_NONE if queue is empty), modifiers in b
  ld bc, 0
  ld a, [kb_event_read]
  ld hl, kb_event_write
  cp a, [hl]
  ret z
  ld l, a
  inc a
  and a, KB_EVENT_COUNT-1
  ld [kb_event_read], a
  ld h, 0
  add hl, hl
  ld de, kb_event_buffer
  add hl, de
  ld a, [hli]
  ld c, a
  ld b, [hl]
  ld a, 1;the keyboard's hints
  ldh [input_keys], a
  ret

_KBListen::;selected drivers start themselves; diagnostics must not change the selection
  ret

  KEYBOARD_SECTION
KeyboardDriverStart::
DetectKeyboard::
  jp KeyboardDriverInit
ProcessKeyCodes::
  jp PS2Process
  INCLUDE "src/keyboard/driver_common.asm"
  INCLUDE "src/keyboard/driver_ps2.asm"
  ASSERT @ - KeyboardDriverStart <= KB_DRIVER_SIZE
  ASSERT KB_DRIVER_BLOCKS < $40 ;(ModDriver's queries are $40 and up)
  DS KB_DRIVER_SIZE - (@ - KeyboardDriverStart), 0
KeyboardDriverEnd::

; Called through ModDriver, while its module is in page 13. This code stays
; outside the replaced slot. A = 0 to KB_DRIVER_BLOCKS - 1: that block of the slot from the window (the last
; one the slot's rest)
KBDriverInstall::
  bit 7, a
  jr nz, .init
  cp KB_DRIVER_BLOCKS
  jr nc, .query
  add a, a
  add a, HIGH(KeyboardDriverStart)
  ld d, a
  ld e, 0
  ld bc, 512
  cp HIGH(KeyboardDriverStart)+(KB_DRIVER_BLOCKS-1)*2
  jr nz, .copy
  ld bc, KB_DRIVER_SIZE-(KB_DRIVER_BLOCKS-1)*512
.copy
  ld hl, EDX_WINDOW
  jp mem_Copy
.query
  cp $42
  jr nz, .info
  call SGBInputBegin
  push af
  ld hl, EDX_WINDOW
  call sgb_PacketTransfer
  pop af
  jp SGBInputEnd
.info
  ld bc, sys_info
  cp $43
  ret z
  ld bc, button_state;the buttons held, pad and keyboard (CSVVIEW: A or B with the D-pad)
  cp $44
  ret z
  ld bc, kb_modifiers;the keyboard's modifiers held (KB_MOD_*)
  cp $45
  ret z
  ld bc, kb_type
  cp $40
  ret z
  ld bc, KeyboardDriverInit
  ret
.init
  push af
  and $3F
  call KeyboardDriverInit
  pop af
  bit 6, a
  ret z
  and $3F
  ld [_kb_driver], a
  call _SettingsSave
  ld a, [_doc_large]
  and a
  ret nz
  jp _FileSaveSwap
KeyboardDriverInit::
  push af
  call KBDriverStop
  pop af
  ld [kb_type], a
  push af
  xor a
  ldh [rSC], a
  ld hl, kb_buffer_write
  ld [hli], a
  ld [hl], a
  ld hl, kb_event_write
  ld [hli], a
  ld [hl], a
  ld hl, kb_modifiers
  ld [hli], a
  ld [hl], a
  ld [kb_held_key], a
  ldh [kb_button_state], a
  ld hl, _mouse_buttons
  ld [hli], a
  ld [hl], a
  ld [igkb_packet], a
  ld [oam_buffer+8], a
  pop af
  and a
  ret z
  cp KB_TYPE_PS2
  jr z, .external
  cp KB_TYPE_SNES_MOUSE;the SGB's driver: PS/2 too
  ld a, SCF_START | SCF_SOURCE
  jr nz, .start
.external
  ld a, SCF_START;the keyboard's clock
.start
  push af
  xor a
  ldh [rSB], a
  pop af
  ldh [rSC], a
  ret

SECTION "Mouse driver state", WRAMX
_mouse_x:: DB
_mouse_y:: DB
_mouse_buttons:: DB
igkb_ready:: DB
igkb_packet:: DB
igkb_flags:: DB
igkb_dx:: DB
igkb_budget:: DB
; Mouse-only state is reset lazily after KeyboardDriverInit clears igkb_ready.
igkb_tick:: DW
igkb_timeout:: DB
igkb_double:: DB
igkb_last_row:: DB
igkb_nav:: DB
igkb_target:: DB
igkb_action:: DB
igkb_box:: DB
_render_box_first:: DB;shared menu hit-test limit (WRAMX)

; iGKBv2's link poll: the timer interrupt (src/interrupts.asm), about every 2 ms while IGKB2.DRV or SGBIGKB2.DRV
; runs (IGKB2Start, src/keyboard/driver_igkb2.asm starts it). The adapter's firmware sends 235 bytes a second and
; its AVR bridge holds only a few for the GB: read once a pass of the main loop, any pass longer than a frame or
; two (TEST's redraws, the editor's) lost bytes. Takes the byte the last transfer brought, clocks the next and
; puts the byte in kb_scan_code_buffer, which the driver decodes from kb_buffer_read. 00 is the link's idle byte
; between events, data in a payload: it's kept within 3 bytes after any byte of E8 and up (every code with a
; payload is; a payload byte there only keeps a few more 00s, which the decoder skips). A full ring sets
; igkb_lost. Only ROM0/bank 1/WRAM0/HRAM here: sections with other banks mapped mask the timer. Under another
; driver it stops the timer (a module's saved IE can bring the interrupt back after a driver change).
SECTION "iGKBv2 link poll", ROMX, BANK[1]
IGKB2Poll::;AF pushed, A = kb_type (src/interrupts.asm)
  sub KB_TYPE_IGKB2
  cp KB_TYPE_SNES_IGKB2 - KB_TYPE_IGKB2 + 1
  jp nc, IGKB2PollOff
  ldh a, [rSC];a transfer still going: this interrupt came soon after a late one (the timer keeps its pace
  add a, a;through code with interrupts off), and SC written now would clock a new byte over it
  jp c, IGKB2PollOff.busy
  push bc
  push hl
  ldh a, [rSB]
  ld b, a
  xor a
  ldh [rSB], a
  ld a, SCF_START | SCF_SOURCE
  ldh [rSC], a
  ld a, b
  cp $E8
  jr c, .low
  ld a, 3 + 1
  ldh [igkb_keep], a
.low
  ldh a, [igkb_keep]
  and a
  jr z, .idle
  dec a
  ldh [igkb_keep], a
  jr .store
.idle
  or b
  jr z, .done
.store
  ld hl, kb_buffer_write
  ld a, [hli];(kb_buffer_read, then kb_interrupt_count follow it)
  ld c, a
  inc a
  and KB_SCAN_CODE_COUNT-1
  cp [hl]
  jr z, .full
  inc hl
  inc [hl];kb_interrupt_count (TEST's count)
  dec hl
  dec hl
  ld [hl], a
  ld a, b
  ld b, 0
  ld hl, kb_scan_code_buffer
  add hl, bc
  ld [hl], a
.done
  pop hl
  pop bc
  pop af
  reti
.full
  ld a, h;(nonzero)
  ldh [igkb_lost], a
  jr .done

SECTION "iGKBv2 link poll off", ROM0;(fills a gap between the vectors)
IGKB2PollOff:;the timer stopped until IGKB2Reset starts it again
  xor a
  ldh [rTAC], a
.busy
  pop af
  reti

SECTION "iGKBv2 link poll state", HRAM
igkb_keep:: DB;payload bytes still kept, 00s too
igkb_lost:: DB;nonzero: the ring was full, bytes were lost
