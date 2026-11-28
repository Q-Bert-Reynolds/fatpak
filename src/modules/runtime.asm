INCLUDE "src/fatpak.inc"

;   ModuleSwap                  copies a borrowed page to/from PSRAM and reads it back
;   ModuleSwapRAM               the same for a wide module's BSS region (the editor's WRAMX buffers)
;   ModuleEnter                 calls the installed module with module_context in de
;   ModuleAPIFar                the far call behind a wide module's cross-page thunks
;   ModuleABI                   the jump table modules call (build/modules/table.inc)

DEF MODULE_SECTORS EQU 15;14 full blocks and 256 bytes: PAGE_SIZE never reaches $BD00
ASSERT ADD_BLOCK + (ADD_MAX + 511) / 512 <= DATA_BLOCK
ASSERT $3C00 + $A4 <= DATA_BLOCK
ASSERT NAME_HISTORY_BLOCK + 16 <= MODULE_STAGE
ASSERT MODULE_STAGE + MODULE_SECTORS <= MODULE_BACKUP
ASSERT MODULE_STAGE2 == MODULE_STAGE + $20 && MODULE_BACKUP2 == MODULE_BACKUP + $20;fs_LoadModule's steps
ASSERT MODULE_STAGE3 == MODULE_STAGE + $40 && MODULE_BACKUP3 == MODULE_BACKUP + $40
ASSERT MODULE_STAGE4 == MODULE_STAGE + $60 && MODULE_BACKUP4 == MODULE_BACKUP + $60
ASSERT MODULE_BACKUP5 == MODULE_STAGE5 + $10 && LOW(MODULE_STAGE5) + $1F <= $FF;ModuleSwap: the backup $10 up, no carry
ASSERT $3C00 + $A4 <= MODULE_STAGE5 && MODULE_BACKUP5 + MODULE_SECTORS <= DATA_BLOCK
ASSERT NAME_HISTORY_BLOCK + 16 <= MODULE_BSS_BACKUP
ASSERT MODULE_FAIL_BLOCK < MODULE_STAGE && MODULE_BACKUP4 + MODULE_SECTORS <= $3E00;nothing of ours at $3E00 and up
ASSERT MODULE_BSS_BACKUP + MODULE_BSS_SIZE / 512 <= MODULE_FAIL_BLOCK
ASSERT MODULE_FAIL_BLOCK < MODULE_BSS_HELD && MODULE_BSS_HELD + MODULE_BSS_SIZE / 512 <= MODULE_STAGE
ASSERT HIGH(MODULE_BSS_HELD) == HIGH(MODULE_BSS_BACKUP)
ASSERT HIGH(MODULE_STAGE) == HIGH(MODULE_BACKUP4 + MODULE_SECTORS - 1)
ASSERT MODULE_BSS_SIZE % 512 == 0 && LOW(MODULE_BSS) == 0
ASSERT MODULE_TABLE + 3 * MODULE_SLOTS <= $8000

SECTION "Module transfer state", WRAM0
module_operation: DB
module_sector: DB
module_pointer: DW
module_mismatch: DB
module_tries: DB
module_stage: DW;ModuleSwap: the page's first staging block
_module_fail:: DW;the first block that never read back: operation, sector (ShowModuleError)
_module_context:: DW;passed to the module's ModuleMain, 0 if its host gives none

SECTION "Module run state", WRAMX;WRAM0 is full; placed outside the editor's buffers a wide module's BSS takes
_module_retries:: DW;block copies that read back wrong and were made again, since RunModule cleared it
module_sp: DW;ModuleEnter's stack, for ModuleAbort
module_depth: DB;and the far calls under it
_build_c:: DB;src/editor/build.c: BuildStart compiles (WRAM0 is full)
_module_id:: DB;RunModule's: which module runs (ModulePanic records it)
crash_sp: DW;SP when ModulePanic started

FIXED "Module loader"
; A = 0 backup (page to MODULE_BACKUP), 1 install (MODULE_STAGE to page),
; 2 restore (MODULE_BACKUP to page); + 4 for the second page (MODULE_PAGE2), + 8 for the
; third, 12 the fourth, 16 the fifth: ModulePages and ModuleStages have each one's page and
; blocks, the backup $10 above the stage. Each block is compared after it's copied.
; Returns A=0 when everything read back, nonzero on a mismatch.
; Only resident LCD handling runs during transfer; no HDMA is initiated here.
_ModuleSwap::
  ld [module_operation], a
  call ModuleSwapBegin
  and 28
  rrca
  rrca
  ld e, a
  ld d, 0
  ld hl, ModulePages
  add hl, de
  ld a, [hl]
  SET_BANK
  ld hl, ModuleStages
  add hl, de
  add hl, de
  ld a, [hl+]
  ld [module_stage], a
  ld a, [hl]
  ld [module_stage+1], a
  ei
  ld hl, $A000
  ST_HL_VAR module_pointer
.loop
  ld a, [module_operation]
  and 3
  cp 1
  ld b, 0
  jr z, .block
  ld b, $10;the backup
.block
  ld a, [module_stage]
  add b
  ld b, a
  ld a, [module_sector]
  add b
  ld b, a
  ld a, [module_stage+1]
  ld [EDX_BLOCK+1], a;high byte first, then low, like the stock OS: the low byte write is what switches the window
  ld a, b
  ld [EDX_BLOCK], a
  ld bc, 512
  ld a, [module_sector]
  cp MODULE_SECTORS - 1
  jr nz, .count
  ld bc, PAGE_SIZE - (MODULE_SECTORS - 1) * 512
.count
  call ModuleSwapBlock
  cp MODULE_SECTORS
  jr c, .loop
  jp ModuleSwapEnd

; A = 0 saves the BSS region (MODULE_BSS) to MODULE_BSS_BACKUP and zeroes it for the
; module, 2 restores it; + 4 for MODULE_BSS_HELD instead (ModProgress holds the module's
; BSS there while the editor's buffers draw). Returns A=0 when the copy read back.
_ModuleSwapRAM::
  or 32;so a failure reads 32 (save) or 34 (restore), 36 or 38 held, apart from the pages
  ld [module_operation], a
  call ModuleSwapBegin
  ei
  ld hl, MODULE_BSS
  ST_HL_VAR module_pointer
.loop
  ld a, [module_operation]
  and 4
  ld a, LOW(MODULE_BSS_BACKUP)
  jr z, .base
  ld a, LOW(MODULE_BSS_HELD)
.base
  ld b, a
  ld a, [module_sector]
  add b
  ld b, a
  ld a, HIGH(MODULE_BSS_BACKUP)
  ld [EDX_BLOCK+1], a;high byte first, then low, like the stock OS: the low byte write is what switches the window
  ld a, b
  ld [EDX_BLOCK], a
  ld bc, 512
  call ModuleSwapBlock
  cp MODULE_BSS_SIZE / 512
  jr c, .loop
  ld a, [module_operation]
  and 3
  jp nz, ModuleSwapEnd
  ld a, [module_mismatch]
  or a
  jp nz, ModuleSwapEnd;the editor's buffers stay as they are
  ld hl, MODULE_BSS
  ld bc, MODULE_BSS_SIZE
  xor a
  call mem_Set
  jp ModuleSwapEnd

;disables everything but the LCD and serial interrupts (a PS/2 keyboard's: its handler only buffers the
;scan code, resident, and a byte missed loses its framing), saves the bank, $BD06 and the window block
;on the stack (under its return address) and starts the sector count, returns [module_operation] in a
ModuleSwapBegin:
  pop hl
  call RenderWaitDMA
  di
  ldh a, [rIE]
  push af
  and IEF_STAT | IEF_SERIAL
  ldh [rIE], a
  ldh a, [rIF]
  push af
  ldh a, [loaded_bank]
  push af
  ld a, [EDX_CONFIG]
  push af
  and ~2
  ld [EDX_CONFIG], a
  ld a, [EDX_BLOCK]
  push af
  ld a, [EDX_BLOCK+1]
  push af
  xor a
  ld [module_sector], a
  ld [module_mismatch], a
  ld a, [module_operation]
  jp hl

;copies bc bytes between [module_pointer] and the window (the window is the destination for
;operation 0), compares them, advances module_pointer and the sector, returns it in a
ModuleSwapBlock:
  ld a, 8;tries: a block that reads back wrong is copied again (hardware has needed a second)
  ld [module_tries], a
.again
  LD_HL_VAR module_pointer;source: the page when backing up
  ld de, EDX_WINDOW
  ld a, [module_operation]
  and 3
  jr z, .copy
  ld d, h;otherwise the window is the source
  ld e, l
  ld hl, EDX_WINDOW
.copy
  push bc
  push de
  push hl
  call mem_Copy
  pop hl
  pop de
  pop bc
  push bc
  call ModuleCompare
  pop bc
  jr z, .next
  ld hl, _module_retries
  inc [hl]
  jr nz, .counted
  inc hl
  inc [hl]
.counted
  ld hl, module_tries
  dec [hl]
  jr nz, .again
  ld a, [module_mismatch]
  and a
  jr nz, .next;keep the first failure
  inc a
  ld [module_mismatch], a
  ld a, [module_operation]
  ld [_module_fail], a
  ld a, [module_sector]
  ld [_module_fail+1], a
.next
  LD_HL_VAR module_pointer
  add hl, bc
  ST_HL_VAR module_pointer
  ld hl, module_sector
  inc [hl]
  ld a, [hl]
  ret

ModuleSwapEnd:
  di
  pop af
  ld [EDX_BLOCK+1], a
  pop af
  ld [EDX_BLOCK], a
  pop af
  ld [EDX_CONFIG], a
  pop af
  SET_BANK
  pop af
  ld b, a
  ldh a, [rIF]
  and IEF_SERIAL;(a byte that's just arrived)
  or b
  ldh [rIF], a
  pop af
  ldh [rIE], a
  ei
  ld a, [module_mismatch]
  ret

;hl, de = 256-byte aligned data (the page and the window), b = 256-byte chunks > 0,
;returns z if they're the same. Only the low bytes step inside a chunk.
ASSERT LOW(EDX_WINDOW) == 0 && (PAGE_SIZE - (MODULE_SECTORS - 1) * 512) % 256 == 0
ModuleCompare:
  ld c, 256 / 8
.eight
REPT 8
  ld a, [de]
  inc e
  cp [hl]
  ret nz
  inc l
ENDR
  dec c
  jr nz, .eight
  inc d
  inc h
  dec b
  jr nz, ModuleCompare
  ret

;A module's check (module_build.py's module_sum): Fletcher-16 with 8-bit sums, s1 += byte then
;s2 += s1, from s1 = s2 = $FF. It guards the card read and the staging copy (each install is
;compared block by block too): a third of ModuleCRC's cycles, which were 7% of a small BUILD.
;de = data, bc = count > 0, stack: s2 << 8 | s1; returns bc the same and removes its stack argument
SECTION "Module sum", ROM0
_ModuleSum::
  ld hl, sp+2
  ld a, [hl+]
  ld h, [hl]
  ld l, a
.byte
  ld a, [de]
  inc de
  add l
  ld l, a
  add h
  ld h, a
  dec bc
  ld a, b
  or c
  jr nz, .byte
  ld b, h
  ld c, l
  pop hl
  add sp, 2
  jp hl


;calls [_module_entry] with de = [_module_context], returns its A
FIXED "Module loader"
_ModuleEnter::
  ldh a, [loaded_bank]
  push af
  ld a, MODULE_PAGE
  SET_BANK
  LD_HL_VAR _module_context
  ld d, h
  ld e, l
  LD_HL_VAR _module_entry
  ld a, [far_depth]
  ld [module_depth], a
  ld [module_sp], sp
  call .enter
.back
  ld h, a
  pop af
  SET_BANK
  ld a, h
  ret
.enter
  jp hl

; ModWait (ABI 17): ModKey without its EditorDraw (MenuKey alone): a module draws once, then waits on it. In
; SGB fullscreen every EditorDraw compares the whole screen (the client's snapshot), a frame's worth of work
_ModuleAPIWait::
  jp _MenuKey__far

; a = the module's result: back out of it to ModuleEnter's caller, from anywhere inside it
; (a host function it called, however deep), as if it had returned. Also ModAbort (ABI 14):
; CC's passes end on an error this way, their state saved in PSRAM
_ModuleAPIAbort::
_ModuleAbort::
  ld b, a
  LD_HL_VAR module_sp
  ld sp, hl
  ld a, [module_depth]
  ld [far_depth], a
  ld a, b
  jr _ModuleEnter.back

ModulePages: DB MODULE_PAGE, MODULE_PAGE2, MODULE_PAGE3, MODULE_PAGE4, MODULE_PAGE5
ModuleStages: DW MODULE_STAGE, MODULE_STAGE2, MODULE_STAGE3, MODULE_STAGE4, MODULE_STAGE5

;a wide module's thunks: call _ModFar, DB page, DW target (module_build.py), like bank_split's.
;Page + $80: the target takes no stack arguments (module_build.py's fast_targets), so the caller's
;page waits on the CPU stack under a plain call, a third of FarCallInline's cycles (ASM.MOD makes
;~30,000 of these in a small BUILD)
_ModuleAPIFar::
  ld [far_a], a
  pop hl
  bit 7, [hl]
  jr nz, .fast
  push hl
  ld a, [far_a]
  jp FarCallInline
.fast
  ldh a, [loaded_bank]
  push af;the caller's page
  ld a, [hli]
  and $7F
  push af
  ld a, [hli]
  ld h, [hl]
  ld l, a
  pop af
  SET_BANK
  ld a, [far_a]
  call .jpHL
  ld [far_a], a;bc and de come back as they are
  pop af
  SET_BANK
  ld a, [far_a]
  ret
.jpHL
  jp hl


INCLUDE "build/modules/table.inc"

FIXED "Module panic record";resident bank 1: ROM0 has no gap this big
PanicRecord:
  ;for the next boot (ShowModuleRestart, CrashLog): "MF", the code, the module, its page, SP and
  ;the stack's top 16 bytes (a crash's RST $38 return address first)
  ld a, HIGH(MODULE_FAIL_BLOCK)
  ld [EDX_BLOCK+1], a
  ld a, LOW(MODULE_FAIL_BLOCK)
  ld [EDX_BLOCK], a
  ld hl, EDX_WINDOW
  ld a, $4D;M
  ld [hli], a
  ld a, $46;F
  ld [hli], a
  ld a, [_module_fail]
  ld [hli], a
  ld a, [_module_fail+1]
  ld [hli], a
  ld a, [_module_id]
  ld [hli], a
  ldh a, [loaded_bank]
  ld [hli], a
  ld a, [crash_sp]
  ld e, a
  ld [hli], a
  ld a, [crash_sp+1]
  ld d, a
  ld [hli], a
  ld b, 16
.stack
  ld a, [de]
  inc de
  ld [hli], a
  dec b
  jr nz, .stack
  ret

; A fatal restore cannot safely use the editor or any borrowed page. Draw with
; the resident font and direct VRAM writes instead, preserving the failure code.
SECTION "Module panic", ROM0
ModuleCrash::
  ld a, [_module_busy]
  and a
  jp z, Main
  ld a, $FE;RST $38 while running a module
  ld [_module_fail], a
  xor a
  ld [_module_fail+1], a
_ModulePanic::
  di
  ld [crash_sp], sp
  call PanicRecord
  call RenderWaitDMA
  call gbdk_DisplayOff
  xor a
  ldh [rVBK], a
  ldh [rSCX], a
  ldh [rSCY], a
  ld hl, FontVWFGlyphs
  ld de, $8000
  ld bc, 256*8
.font
  ld a, [hli]
  ld [de], a
  inc de
  ld [de], a
  inc de
  dec bc
  ld a, b
  or c
  jr nz, .font
  ld hl, $9800
  ld bc, 1024
  ld a, ' '
  call mem_Set
  ld a, 1;CGB map attributes: bank 0 and palette 0 for every cell
  ldh [rVBK], a
  ld hl, $9800
  ld bc, 1024
  xor a
  call mem_Set
  ldh [rVBK], a
  ld a, $80;CGB palette 0: white background, black ink
  ldh [rBCPS], a
  ld c, LOW(rBCPD)
  ld a, $FF
  ldh [c], a
  ld a, $7F
  ldh [c], a
  xor a
REPT 6
  ldh [c], a
ENDR
  ld hl, $9905
  ld de, .text
  ld b, 7
.textLoop
  ld a, [de]
  inc de
  ld [hli], a
  dec b
  jr nz, .textLoop
.code
  ld a, [_module_fail]
  call .hex
  ld a, ':'
  ld [hli], a
  ld a, [_module_fail+1]
  call .hex
  ld a, $E4
  ldh [rBGP], a
  ld a, $91;LCD, unsigned tiles, BG; no window or sprites
  ldh [rLCDC], a
.stopped
  jr .stopped
.hex
  push af
  swap a
  call .digit
  pop af
.digit
  and $0F
  add a, '0'
  cp a, '9'+1
  jr c, .store
  add a, 'A'-'9'-1
.store
  ld [hli], a
  ret
.text
  DB "MODULE "

SECTION "Keyboard driver API", ROM0
_ModuleAPIDriver::
  TRAMPOLINE KBDriverInstall
  ret
