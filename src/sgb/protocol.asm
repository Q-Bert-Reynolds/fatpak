; Fullscreen wire protocol v1. Canonical constants for GB, SNES and host tests.
; Generated consumers: src/sgb/protocol.h, snes/protocol.inc, tests/sgb/protocol.hpp.
DEF SGBFS_VERSION EQU 1
DEF SGBFS_PROFILE EQU 0
DEF SGBFS_WIDTH EQU 256
DEF SGBFS_HEIGHT EQU 224
DEF SGBFS_ROWS EQU 28
DEF SGBFS_STRIDE EQU 64
DEF SGBFS_TEXT_WIDTH EQU 248
DEF SGBFS_PAGE_SIZE EQU 1920
DEF SGBFS_PAGE_HEADER EQU 3
DEF SGBFS_PAGE_TRAILER EQU 2
DEF SGBFS_PAGE_PAYLOAD EQU 1915
DEF SGBFS_PAGE_A_VRAM EQU $8000
DEF SGBFS_PAGE_B_VRAM EQU $8780
DEF SGBFS_STATUS_VRAM EQU $8F00
DEF SGBFS_STATUS_TILES EQU 16
DEF SGBFS_STATUS_SIZE EQU 16
DEF SGBFS_STATUS_MAGIC EQU $53
DEF SGBFS_COMMIT_BUSY EQU $80
DEF SGBFS_EVENT_SEQ_MAX EQU 127
DEF SGBFS_PAGE_SEQ_MAX EQU 255
DEF SGBFS_CRC_INIT EQU $FFFF
DEF SGBFS_CRC_POLY EQU $1021
DEF SGBFS_CMD_ROW EQU $01
DEF SGBFS_CMD_ROW_SAME EQU $02
DEF SGBFS_CMD_SCROLL EQU $03
DEF SGBFS_CMD_LAYOUT EQU $04
DEF SGBFS_CMD_CURSOR EQU $05
DEF SGBFS_CMD_BOX EQU $06
DEF SGBFS_CMD_BOX_LINE EQU $07
DEF SGBFS_CMD_BOX_HI EQU $08
DEF SGBFS_CMD_BAR EQU $09
DEF SGBFS_CMD_OSK EQU $0A
DEF SGBFS_CMD_PALETTE EQU $0B
DEF SGBFS_CMD_BUSY EQU $0C
DEF SGBFS_CMD_PROGRESS EQU $0D
DEF SGBFS_CMD_LAUNCH EQU $0E
DEF SGBFS_CMD_HELLO EQU $0F
DEF SGBFS_CMD_RESET EQU $10
; A module's background (MAPVIEW: a Beisbol map) on BG1 instead of the text, the bars and box still over it
DEF SGBFS_CMD_MAP EQU $11 ; mode: 0 the text again, 1 the map under the bars, 2 the map full screen; | SGBFS_MAP_HIRES
DEF SGBFS_CMD_MAP_TILES EQU $12 ; first tile, count 1-SGBFS_MAP_TILES_MAX, then count GB 2bpp tiles (16 bytes)
DEF SGBFS_CMD_MAP_COLORS EQU $13 ; first palette 0-7, count 1-8, then count*4 BGR555 colours
DEF SGBFS_CMD_MAP_CELLS EQU $14 ; x 0-127, y 0-63 (256x224 keeps x & 63, y & 31), vertical 0/1, count 1-SGBFS_MAP_CELLS_MAX, then (tile, palette 0-7)
DEF SGBFS_CMD_MAP_SCROLL EQU $15 ; x:u16 0-1023, y:u16 0-511: the map's top left pixel (256x224 keeps x & 511, y & 255)
; The kernel's extension (SGB.DAT's last part: the map engine) into $7E:DC00, the 4 px cache's WRAM, before a map
DEF SGBFS_CMD_CODE EQU $16 ; last 0/1 (the extension may run), offset:u16, then 1-SGBFS_CODE_MAX bytes, within SGBFS_CODE_SIZE
; The text's mode: 0 256x224's raster rows, 1 512x448's character tiles (the extension's: after CODE, no map open).
; In mode 1 rows go to SGBFS_TEXT_ROWS, a character a column (a row's widths are ignored), ROW's selection is in
; columns (end 255: the right edge), the cursor's and a box's x stay 256x224 pixels (4 a column). Each switch
; clears the rows (the GB sends them again) and closes a box. A map opens only in mode 0 (its overlay is 28 rows')
DEF SGBFS_CMD_TEXT EQU $17 ; mode 0/1
; Back to the SGB BIOS (its 160x144 picture and command loop, the GB still running): only when HELLO offered
; SGBFS_FEATURE_BIOS, alone in its page. The kernel ACKs the page, waits for the ACK's echo, then restores the
; BIOS's state (snes/bios.s) and returns to it, the ICD2 back to one player: the GB knows the BIOS is back when its
; joypad reads stop cycling players. Nothing of the kernel's survives; JUMP again to come back
DEF SGBFS_CMD_EXIT EQU $18
; The view's scroll bar while the pointer shows (src/ui/scrollbar.asm): the track's top line (0-223, 256x224
; lines in either text mode), its lines (0 hides it; top + lines <= 224) and the thumb's top line (within the
; track, its 5 lines too). The kernel draws it at the screen's right edge only while its mouse pointer shows
DEF SGBFS_CMD_SCROLLBAR EQU $19
DEF SGBFS_EVENT_KEY EQU $01
DEF SGBFS_EVENT_MOUSE_DOWN EQU $02
DEF SGBFS_EVENT_MOUSE_DRAG EQU $03
DEF SGBFS_EVENT_MOUSE_UP EQU $04
DEF SGBFS_EVENT_HELLO EQU $05
DEF SGBFS_EVENT_ACK EQU $06
DEF SGBFS_EVENT_LAUNCH_READY EQU $07
DEF SGBFS_EVENT_MOUSE_MOVE EQU $08
DEF SGBFS_EVENT_PAD EQU $09 ; A = held GB pad bits, B = newly pressed bits
; Optional low-priority diagnostic samples. A/B are a little-endian u16.
DEF SGBFS_EVENT_DIAG_GOOD EQU $20
DEF SGBFS_EVENT_DIAG_BAD EQU $21
DEF SGBFS_EVENT_DIAG_MISS EQU $22
DEF SGBFS_EVENT_DIAG_ROWS EQU $23
DEF SGBFS_EVENT_DIAG_DRAW EQU $24
DEF SGBFS_EVENT_DIAG_UI EQU $25
DEF SGBFS_EVENT_DIAG_PAGE EQU $26
DEF SGBFS_EVENT_DIAG_MAIL EQU $27
DEF SGBFS_EVENT_DIAG_FRAME EQU $28
DEF SGBFS_EVENT_DIAG_BIOS EQU $29 ; the SGB BIOS ROM's header checksum ($00:FFDE; EXIT knows SGB1 1.2's $F632, 1.1's $BF92, SGB2's $7DD5)
DEF SGBFS_MOD_SHIFT EQU 1
DEF SGBFS_MOD_CTRL EQU 2
DEF SGBFS_MOD_ALT EQU 4
DEF SGBFS_FEATURE_COLOR EQU 1
DEF SGBFS_FEATURE_MOUSE EQU 2
DEF SGBFS_FEATURE_PAD2 EQU 4
DEF SGBFS_FEATURE_BIOS EQU 8 ; the BIOS was saved at JUMP: EXIT can return to it
DEF SGBFS_ROW_STYLED EQU 1
; ROW may end with up to SGBFS_ROW_SPANS more selections (the editor's kept ones, src/editor/carets.asm): (first, end)
; in characters in either text mode (end 255: the right edge), after the runs; the kernel adds their widths
DEF SGBFS_ROW_SPANS EQU 2
; CURSOR may end with up to SGBFS_CARETS more carets (the kept selections'): (row, x) each, drawn as the cursor
DEF SGBFS_CARETS EQU 8
DEF SGBFS_CURSOR_HIDDEN EQU 0
DEF SGBFS_CURSOR_NORMAL EQU 1
DEF SGBFS_CURSOR_WHITE EQU 2
DEF SGBFS_STATUS_BUSY EQU 1
DEF SGBFS_LAUNCH_RESET_REQUIRED EQU 1
DEF SGBFS_CONTROL_QUEUE EQU 64
DEF SGBFS_INPUT_QUEUE EQU 64
DEF SGBFS_INPUT_RESERVED EQU 3
DEF SGBFS_DATA_HEADER EQU 32
DEF SGBFS_OVERLAY_PAGE_SIZE EQU $1D00
DEF SGBFS_OVERLAY_ABI EQU 1
DEF SGBFS_OVERLAY_FIXED_RENDER EQU 1
DEF SGBFS_HELLO_TIMEOUT_FRAMES EQU 180
DEF SGBFS_PAGE_TIMEOUT_FRAMES EQU 120
DEF SGBFS_MOUSE_ROW_MASK EQU 63 ; (TEXT 1's 56 rows)
DEF SGBFS_MOUSE_BUTTON_SHIFT EQU 6
DEF SGBFS_MOUSE_LEFT EQU 1
DEF SGBFS_MOUSE_RIGHT EQU 2
DEF SGBFS_MAILBOX_SIZE EQU 4
DEF SGBFS_COMMAND_HEADER EQU 3
DEF SGBFS_ROW_HEADER EQU 7
DEF SGBFS_RLE_PAIR EQU 2
DEF SGBFS_MAP_TILES_MAX EQU 64
DEF SGBFS_MAP_CELLS_MAX EQU 128
DEF SGBFS_MAP_WIDTH EQU 128 ; cells: 512x448's, 128x64 (65x57 in view); 256x224's 64x32 (33x29)
DEF SGBFS_MAP_HEIGHT EQU 64
DEF SGBFS_MAP_HIRES EQU $10 ; MAP's mode: 512x448 (mode 5 + interlace), a GB pixel a hi-res one
DEF SGBFS_MAP_PALETTES EQU 8
DEF SGBFS_CODE_MAX EQU 1024
DEF SGBFS_CODE_SIZE EQU $2400 ; $7E:DC00-FFFF
DEF SGBFS_TEXT_ROWS EQU 56 ; TEXT 1's rows and columns
DEF SGBFS_TEXT_COLS EQU 64
