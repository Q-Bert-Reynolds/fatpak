INCLUDE "src/fatpak.inc"

SECTION "Crash Handler RST", ROM0[$0038]
  jp ModuleCrash

SECTION "Extended Header", ROM0[$00E0]
  DS 15, 0;reserved extended header fields
  DB LINK_SUPPORT           ;$00EF - PS/2 and insideGadgets USB keyboard
ASSERT @ == $00F0

SECTION "Entry Point", ROM0[$0100]
Entry:
  nop
  jp Main

SECTION "Header", ROM0[$0104]
  ;rgbfix overwrites these values
  NINTENDO_LOGO             ;$104-$133  Nintendo logo
  DB "GBXOS",0,0,0,0,0,0    ;$134-$13E  Title (11 bytes)
  DB "KRKZ"                 ;$13F-$142  Manufacturer code
  DB CART_COMPATIBLE_DMG_GBC;$143       CGB compatibility
  DB "XT"                   ;$144-$145  Licensee, XT indicates extended header at $00E0
  DB CART_INDICATOR_SGB     ;$146       SGB support
  DB CART_ROM               ;$147       Cartridge type (EverDrive OS image)
  DB CART_ROM_128KB         ;$148       ROM size
  DB CART_SRAM_NONE         ;$149       Cartridge RAM size
  DB CART_DEST_JAPANESE     ;$14A       Destination
  DB $33                    ;$14B       Use the licensee code at $144-$145
  DB 0                      ;$14C       ROM version
  DB 0                      ;$14D       Header checksum (rgbfix)
  DW 0                      ;$14E-$14F  Global checksum (rgbfix)
ASSERT @ == $0150

SECTION "OS Info", ROM0[$01F0]
; Stock GBCOS compatibility flags, not a version number. FatPak tracks save
; backups in EDITOR.GAM; the cartridge/stock OS may also inspect these bytes.
os_game_launched:: DB 0;cleared at startup, set before launching a game
os_initialization_pending:: DB 1;stock OS's first-initialization marker (unused here)
os_return_to_menu_requested:: DB 0;stock OS's return request (unused here)
os_snapshot_use_32k_ram:: DB 0;stock snapshot RAM-size flag, derived from the RAM mask
; Original resident bytes at the six addresses written as mapper registers.
ingame_os_bytes:: DS 6, 0
os_info_reserved::
main_warm: DB 0;startup mode must survive the WRAM/HRAM clears
  DS 5, 0
ASSERT os_game_launched == $01F0
ASSERT os_initialization_pending == $01F1
ASSERT os_return_to_menu_requested == $01F2
ASSERT os_snapshot_use_32k_ram == $01F3
ASSERT @ == $0200

SECTION "Main", ROM0
Main::
  di
  xor a
  jr MainStart

;The live cartridge was configured at cold boot. Preserve its feature/RTC
;controls on a splash-free return instead of programming them again mid-game.
WarmMain::
  di
  ld a, 1
MainStart:
  ld sp, $FFFE;where the boot ROM leaves it, the loader's may be in WRAM (cleared below)
  ld [main_warm], a;survives the WRAM/HRAM clears below
  ld b, a;0 = cold startup, 1 = warm return; mapping setup below preserves B
  ld a, 1
  ldh [rSVBK], a
  xor a;sgb_Init enables interrupts before Main sets them up
  ldh [rIE], a
  ld a, EDX_KEY_UNLOCK;unlock before patching the resident interrupt vector
  ld [EDX_KEY], a
  xor a
  ld [os_game_launched], a
  ld [EDX_MAPPER], a;select the OS mapper before clearing the cart-switch state
  ld a, 4
  ld [EDX_SWITCH], a;needed when launching another game after a warm return
  ld a, $04;the window shows PSRAM
  ld [EDX_CONFIG], a
  bit 0, b
  call z, CartConfigureFeatures;configure FPGA/RTC features only at cold startup
  ; Restore the editor's vector after the mapper and cart switch are in OS mode.
  ld hl, $0041;$0040 jumps to our VBlank, not the in-game menu (src/game/ingame.asm)
  ld [hl], LOW(VBLInterrupt)
  inc l
  ld [hl], HIGH(VBLInterrupt)
  ld a, TB_PSRAM_HIGH
  ld [EDX_BLOCK+1], a

.clearHRAM;nothing is on the stack yet; hardware detection starts from known flags
  xor a
  ld hl, _HRAM
  ld c, $FFFF-_HRAM
.clearHRAMLoop
  ld [hli], a
  dec c
  jr nz, .clearHRAMLoop

.detectGameBoyColor
  ; The loader (or a warm return) has already changed the boot registers.
  ; VBK must retain both values: DMG reads $FF regardless of writes.
  ld a, 1
  ldh [rVBK], a
  ldh a, [rVBK]
  bit 0, a
  jr z, .notGBC
  xor a
  ldh [rVBK], a
  ldh a, [rVBK]
  bit 0, a
  jr nz, .notGBC
  ld a, SYS_INFO_GBC
  jr .setSystemInfo
.notGBC
  ld a, SYS_INFO_DMG;DMG-compatible mode; the SGB probe may add SYS_INFO_SGB
.setSystemInfo
  ldh [sys_info], a

.setupSuperGameBoy
  TRAMPOLINE sgb_Init;MLT_REQ detects SGB; skips the probe in CGB mode

.setupDisplay
  di
  DISPLAY_OFF
  call DisableLCDInterrupt
  xor a
  ldh [rSCX], a
  ldh [rSCY], a
  ldh [rWX], a
  ldh [rWY], a
  call gbdk_SetupDMATransfer

.setupGameBoyColor
  ldh a, [sys_info]
  and a, SYS_INFO_GBC
  jr z, .initializeRAM
  call gbdk_CPUFast; GBC always in fast mode (ThemeApply sets the palettes)

.initializeRAM
  xor a
  ld hl, _RAM
  ld bc, (_RAMBANK-_RAM)*2
  call mem_Set;clear WRAM
  call _GeometryGB
  ld a, [main_warm]
  ld [_render_cpu_copy], a;warm return uses the launcher's CPU-copy fallback
  ld a, KB_MODE_BUTTONS
  TRAMPOLINE SetKeyboardMode
  ld sp, stack_bottom

.setupAudio
  ld hl, rAUDENA
  ld [hl], AUDENA_OFF
  ld a, $FF
  ldh [rAUDTERM], a
  ldh [rAUDVOL], a
  
.setupDrawing
  xor a
  call ClearScreen
  CLEAR_SCREEN 0
  SET_DEFAULT_PALETTE

  ld a, LCDCF_OFF | LCDCF_WIN9C00 | LCDCF_BLK21 | LCDCF_OBJ8 | LCDCF_OBJON | LCDCF_BGON
  ldh [rLCDC], a

.setupInterrupts
  ld a, IEF_VBLANK | IEF_SERIAL
  ldh [rIE], a
  ei
  ld a, KB_TYPE_PS2
  ld [_kb_driver], a
  TRAMPOLINE DetectKeyboard

.start
  TRAMPOLINE _AppMain;never returns
ASSERT oam_buffer == OAM_BUFFER, "src/gbdk.asm's oam_buffer must be at OAM_BUFFER (modules place MODULE_SPRITE there)"
