; XT extended header link accessory flags ($00EF).
DEF LINK_ACC_2PLAYER  EQU $01
DEF LINK_ACC_4PLAYER  EQU $02
DEF LINK_ACC_PRINTER  EQU $04
DEF LINK_ACC_MOBILE   EQU $08
DEF LINK_ACC_WORKBOY  EQU $10
DEF LINK_ACC_PS2_KEY  EQU $20
DEF LINK_ACC_IGKB_USB EQU $40
DEF LINK_SUPPORT EQU LINK_ACC_PS2_KEY | LINK_ACC_IGKB_USB

; ram banks 
DEF MAIN_SRAM_BANK EQU 240;PSRAM blocks 240-255 hold settings and the clipboard

;text buffer
;PSRAM through the 512 byte window at $BE00, $BD03 = 1 (128KB-256KB), blocks are banks
DEF TB_BANKS     EQU 127;blocks 0-126, positions are 16 bit
DEF TB_BANK_SIZE EQU $0200
DEF TB_BASE      EQU $BE00
DEF TB_PSRAM_HIGH EQU 1;$BD03
DEF UNDO_BANK    EQU 128;undo log in blocks 128-239
DEF UNDO_BANKS   EQU 112
;the data file in protected PSRAM from $3D00, above ROMs and snapshot staging
DEF DATA_BLOCK         EQU $3D00;$BD03:$BD02
DEF DATA_FONTS         EQU 1;the styled fonts (FontStyles order), 2KB each
DEF DATA_BORDER_TILES  EQU 41;the SGB border's 8KB of tiles
DEF DATA_BORDER_MAP    EQU 57;its map and palettes, 4KB
DEF DATA_FIXED         EQU 65;the base fixed font, four blocks
DEF DATA_HELP          EQU 69;two 32-line help screens, 32 bytes per line
DEF DATA_MONO          EQU 73;base monospaced glyphs, four blocks
DEF DATA_SHIFTS        EQU 77;seven blocks, paired right/left shift tables
DEF DATA_WIDTHS        EQU 84;VWF bold widths, 256 bytes
DEF DATA_BLOCKS        EQU 85
DEF DATA_VERSION       EQU 5;block 0 starts with "EDITOR.DAT" and this
DEF NAME_HISTORY_BLOCK EQU DATA_BLOCK+DATA_BLOCKS;16 scratch blocks, separate from document undo
DEF SYNTAX_BLOCK       EQU NAME_HISTORY_BLOCK+16;the open file's syntax definition (/GBCSYS/SYNTAX, fs_LoadSyntax)
DEF SYNTAX_BLOCKS      EQU 3;up to MODULE_BSS_BACKUP
DEF FIND_SEARCH        EQU 0;FIND.MOD's modes (its context's first word): EDIT > FIND, EDIT > REPLACE, F3 (the last search again), Ctrl+D,
;EDIT > REPLACE ALL
DEF FIND_REPLACE       EQU 1
DEF FIND_AGAIN         EQU 2
DEF FIND_NEXT          EQU 3;Ctrl+D: the next instance of the selection (none: the word at the cursor selected)
DEF FIND_REPLACE_ALL   EQU 4
DEF FIND_TOP           EQU 1;ModGoto's flags: the match's row at the top, and selected without drawing it
DEF FIND_QUIET         EQU 2
DEF COLUMN_KEYS        EQU 1;column selection (src/editor/column.c): its columns in col_a and col_c
DEF COLUMN_MOUSE       EQU %00010000;KB_MOD_ALT: a drag with Alt+Shift (src/keyboard/driver_mouse.asm): the anchor's and cursor's own columns
;Terminal session: one state block, then sixteen cached 64-byte scrollback rows.
;Complete output is spooled to /GBCSYS/TERM.TMP; bounded command history persists on SD.
;Owned only while Browse is active; independent of sort, document and module scratch.
DEF TERMINAL_BLOCK     EQU $3A05;3 blocks, up to SORT_BLOCK
DEF TERMINAL_LINE_BLOCK EQU $3A89;the typed line, the last command, the rest of a ; && || line
DEF FIND_BLOCK         EQU $3A04;FIND.MOD's last search (offset 0) and replacement (offset 64), NUL-terminated Latin-1; a terminal script's state from offset 256 (SCRIPT_OFFSET)
DEF THEME_LIST_BLOCK   EQU $3A80;the themes in /GBCSYS/THEMES for THEME.MOD: their count, then names from offset 16, 16 bytes each
DEF THEME_LIST_MAX     EQU 31
DEF THEME_JSON_BLOCK   EQU $3A81;a theme file's text, THEME.MOD's to parse or to save (src/ui/theme.c)
DEF THEME_JSON_BLOCKS  EQU 8
DEF GIT_WINDOW_BLOCK   EQU $3A90;GIT.MOD: inflate's last 32 KiB of output (64 blocks, to $3AD0), only while it runs
;the language: the UI's strings and help (scripts/strings.py), from EDITOR.DAT's tail or /GBCSYS/LANG/xx.DAT,
;in PSRAM between the snapshot staging and MODULE_STAGE5
DEF LANG_BLOCK         EQU $3CA4
DEF LANG_BLOCKS        EQU 28
DEF LANG_HELP          EQU 1;the two help screens, in DATA_HELP's layout
DEF LANG_MENU          EQU 5;the in-game menu's tiles and error line (scripts/ingame_menu.py), 2 blocks
DEF LANG_TABLE         EQU 7;the strings: an offset per string (from here), then the strings
DEF LANG_VERSION       EQU 1
DEF LANG_MAX           EQU 47;characters a string may have (str_text holds one)
DEF WIN_SIZE           EQU $C000;the part of a large file in the text buffer (src/fatfs/fatfs.c)
DEF WIN_CHUNKS         EQU WIN_SIZE/512+1;sector boundaries in it
DEF MAX_PIECES         EQU 96;a large file's piece table (src/fatfs/fatfs.c)
DEF ADD_BLOCK          EQU $0400;text added to a large file, PSRAM 512KB up to the save states at $3E40
;the browser's sorted list (modules/browser.c, SETTINGS > SORT): kept while the browser runs, nothing else uses it
DEF SORT_BLOCK         EQU $3A08;the entries' records, 32 bytes each, then their order (SORT_ORDER)
DEF SORT_ORDER         EQU $3A78;the records' indexes sorted, 2 bytes each, 7 blocks
DEF SORT_META          EQU $3A7F;the entries sorted and how many are folders (2 bytes each)
DEF SORT_MAX           EQU 1792;entries sorted at most, 112 blocks of records (a bigger folder is listed as it is)
DEF SORT_NONE          EQU 0;sort_mode's keys (SETTINGS > SORT, its strings' order)
DEF SORT_NAME          EQU 1
DEF SORT_TYPE          EQU 2;the extension, then the name
DEF SORT_CREATED       EQU 3
DEF SORT_ACCESSED      EQU 4
DEF SORT_MODIFIED      EQU 5
DEF SORT_KEY           EQU 7
DEF SORT_DESCENDING    EQU $80
; Long-lived fullscreen image/overlay backup must survive modules and snapshots.
DEF SGB_FILE_BLOCK     EQU $3B00
DEF SGB_FILE_BLOCKS    EQU $90
DEF OVERLAY_BACKUP     EQU $3B90
DEF SGB_BOX_BLOCK      EQU $3BA0;one protected sector: 19 menu lines, independent of wide rows
DEF SGB_ROWS_BLOCK     EQU $3BB0;fullscreen rows: 64 characters then 64 styles, four rows a block (src/ui/geometry.asm's RowStage)
DEF SGB_ROWS_BLOCKS    EQU 14;56 rows
DEF SGB_HASH_BLOCK     EQU $3BBE;the fullscreen client's hash of each wide row's content, kept while the row is unwritten (src/ui/geometry.asm's RowHashCached)
DEF ADD_MAX            EQU $6E0000;stop before the persistent fullscreen image
DEF TB_SIZE      EQU (TB_BANK_SIZE*TB_BANKS)
DEF TB_CLIP_OFFSET EQU $0180;the clipboard's text in PSRAM blocks 240-255 (src/sram.asm), after the settings and the theme
;the theme in use (src/ui/theme.asm): in the settings block, before the clipboard, so the swap file keeps it
DEF THEME_OFFSET    EQU $0100;from the settings block's start (TB_BASE + THEME_OFFSET in its window)
DEF THEME_PALETTES  EQU 0;8 GBC palettes of 4 RGB555 colours: 0 paper, 1 accent ink (and palette 0's the selection), 2 dim ink, 3 ink
DEF THEME_LOOKS     EQU 64;a look (LOOK_*) for each style (STYLE_*), and THEME_BARS
DEF THEME_BARS      EQU 15;the header and footer's look: palette, ink and bold
DEF THEME_NAME      EQU 80;the theme's file name in /GBCSYS/THEMES without .json, up to THEME_NAME_MAX chars and a 0
DEF THEME_NAME_MAX  EQU 12
DEF THEME_SIGNATURE EQU 96;"THM1" once it's set (else ThemeApply writes the built-in light theme)
DEF THEME_EDITED    EQU 100;1: changed since it was loaded or saved (THEME.MOD)
DEF THEME_ENTRY     EQU 101;THEME.MOD's selected entry, for when it runs again (after a save)
DEF THEME_JSON_SIZE EQU 102;the text THEME.MOD left at THEME_JSON_BLOCK for the host to save (2 bytes)
DEF THEME_SIZE      EQU 104
;THEME.MOD's result (src/ui/theme.c)
DEF THEME_DONE      EQU 0;closed, nothing changed
DEF THEME_CHANGED   EQU 1;closed after changing the theme in use
DEF THEME_SAVE      EQU 2;save THEME_JSON_SIZE bytes at THEME_JSON_BLOCK as THEME_NAME, then run it again
DEF THEME_SAVE_AS   EQU 3;the same, a name asked for first
DEF THEME_TILES     EQU $80;ModTiles' row | THEME_TILES: TB_COLS GBC palette numbers follow the tiles
DEF TB_CLIP_SIZE EQU ($2000-TB_CLIP_OFFSET)
DEF UNDO_SIZE    EQU (TB_BANK_SIZE*UNDO_BANKS)
DEF FOOTER_MARKER EQU $81;private clock alignment marker, blank (scripts/fonts.py's MARKERS)
DEF TB_COLS   EQU 20;tiles per row
DEF TB_ROWS   EQU 18
DEF SGB_ATTR_PAIRS EQU TB_ROWS/2;SGB at 160x144: a pair of rows an attribute packet (src/sgb/attributes.asm)
DEF TB_WIDTH  EQU TB_COLS*8;pixels per row
DEF TB_STRIDE EQU 40;characters per row in tile_buffer
DEF RENDER_SPANS EQU 5;render_spans: other selections' spans on rows that have one (src/editor/carets.asm)
DEF CARETS_MAX EQU 8;kept selections (src/editor/carets.asm; with the cursor's, 9 places): a sprite each
DEF OAM_BUFFER EQU $C100;oam_buffer's fixed address (src/gbdk.asm), for a module's sprite
DEF MODULE_SPRITE EQU 39;a module's own sprite in oam_buffer (TMAPVIEW's cursor): hidden (y 0) before it returns
DEF CARET_SPRITE EQU 4;after the cursor, keyboard highlight, pointer and scroll bar (src/ui/scrollbar.asm)
DEF MAX_SCREEN_ROWS EQU 56;logical row capacity: 512x448's (SGB fullscreen); the GB renderer remains 18 rows
DEF WIDE_ROWS EQU 28;SGB fullscreen's rows at 256x224
DEF RESOLUTION_512 EQU 2;SETTINGS > RESOLUTION's 512x448 (src/sgb/client.h)
DEF GB_MAX_ROWS EQU 28;the GB renderer's tables (render_row_blocks, ring_blocks), filled only in its layout
DEF MAX_ROW_STRIDE EQU 64
DEF BOX_STRIDE EQU 20;characters per line of the menu box's text, 0 ends a line
DEF MOD_HEADER EQU $FE;ModText's rows for the file name and status bars (a list row can be TB_ROWS at 256x224)
DEF MOD_STATUS EQU $FF
DEF MOD_SPAN EQU $80;ModSelect's row | MOD_SPAN: the row's other selection (render_spans), the first kept
DEF MOD_KEEP EQU $40;ModSelect's row | MOD_KEEP: that row's selection, the other rows' kept (CSVVIEW's ranges)
DEF MOD_FIELD EQU $FC;ModText's rows for the panel's text fields, between the text and the OSK: MOD_FIELD (the first) and MOD_FIELD + 1
DEF PANEL_FIELDS  EQU %00000011;ModPanel(state): the text fields' rows (1 or 2; 0 closes the panel, the screen as it was)
DEF PANEL_KEYS    EQU %00000100;the OSK has the pad (else the fields do: its highlight hidden, the D-pad moves in them)
DEF PANEL_VIEW    EQU %00001000;ModPanel(state): fields to read, not edit: opening them shows neither the bars nor the OSK
DEF PANEL_OPEN    EQU %10000000;(panel_state: the panel is up)
DEF PANEL_ROWS    EQU 1;ModPanel's result: the fields have rows (not in SGB fullscreen: the status bar instead)
DEF PANEL_OSK     EQU 2;and the OSK is shown
DEF PANEL_INPUT_KEYS EQU 4;and the last input was the keyboard (input_keys): a module's keyboard hints, not the pad's
DEF FIELD_DIM     EQU $8D;in a row's text (not a text row's): what follows is in dim ink (a field's hint)
DEF FIELD_RIGHT   EQU $8F;and the rest at the row's right edge, FIELD_RIGHT_WIDTH pixels (a field's close button)
DEF FIELD_RIGHT_WIDTH EQU 10
DEF ICON_FIND     EQU 5;the fields' icons (img/ui_font.png, charmap.asm's ␅, , ⮾)
DEF ICON_REPLACE  EQU 26
DEF ICON_CLOSE    EQU 24
DEF HEADER_LINE EQU TB_ROWS;tile_buffer rows of the file name and status bars
DEF STATUS_LINE EQU (TB_ROWS + 1)

;loadable modules (src/modules, notes/MODULES.md); module_build.py and
;check_module_abi.py read these too
DEF MODULE_PAGE    EQU 13;the OS page a module borrows
DEF MODULE_STAGE   EQU $3D80;PSRAM: the validated module page, 15 blocks
DEF MODULE_BACKUP  EQU $3D90;PSRAM: the borrowed OS page, 15 blocks
;wide modules (MODULE_FORMAT_WIDE) borrow a second and maybe a third page and keep their BSS in the
;editor's WRAMX buffers
DEF MODULE_PAGE2   EQU 12
DEF MODULE_PAGE3   EQU 5
DEF MODULE_PAGE4   EQU 4
DEF MODULE_PAGE5   EQU 15;the keyboard handlers: nothing a wide module calls reaches them (check_module_abi.py)
DEF MODULE_STAGE2  EQU $3DA0;each page's blocks are in ModuleStages (runtime.asm): $20 apart up to the fourth
DEF MODULE_BACKUP2 EQU $3DB0
DEF MODULE_STAGE3  EQU $3DC0
DEF MODULE_BACKUP3 EQU $3DD0
DEF MODULE_STAGE4  EQU $3DE0
DEF MODULE_BACKUP4 EQU $3DF0
DEF MODULE_STAGE5  EQU $3CC0;the fifth below DATA_BLOCK, past the snapshot staging ($3C00, $A4 blocks)
DEF MODULE_BACKUP5 EQU $3CD0
DEF MODULE_BSS     EQU $D000;tile_buffer: the editor's buffers, saved to PSRAM meanwhile (src/wram.asm)
DEF MODULE_BSS_SIZE EQU 3072;6 blocks
DEF MODULE_BSS_BACKUP EQU $3D68;below the staging blocks: $3E00 and up broke the cart on hardware (2026-11-12)
DEF MODULE_BSS_HELD EQU $3D70;a wide module's BSS while ModProgress draws with the editor's buffers back
DEF MODULE_FAIL_BLOCK EQU $3D6E;a restore that never read back, recorded before restarting (ShowModuleRestart)
DEF MODULE_SOURCE_CHUNK EQU 128;bytes ModSource copies at most
;ASM.MOD (modules/assembler/asm.c): inside the large-file add buffer, so only text-buffer documents assemble
DEF ASM_IMAGE_BLOCK  EQU $0400;the ROM image, up to ASM_IMAGE_BLOCKS
DEF ASM_IMAGE_BLOCKS EQU 2048;1 MiB, 64 banks
DEF ASM_SYMBOL_BLOCK EQU $0C00;the symbol table, 1024 blocks (65536 8-byte units); the first holds the 256 hash heads
DEF ASM_HEAP_BLOCK   EQU $1000;the EQUS heap, 128 blocks (64 KiB)
DEF ASM_CHARMAP_BLOCK EQU $1080;names, 8 maps' heads, then a 60 KiB pool (129 blocks)
DEF ASM_SECTION_BLOCK EQU $1110;the section table, 32 blocks (512 32-byte records)
DEF ASM_DATA_BLOCK   EQU $1130;each ROM section's bytes as pass 2 assembles them, before LINK.MOD places them (1 MiB)
DEF ASM_DATA_END     EQU $1930
DEF ASM_OBJ_BLOCK    EQU $1930;each unit's patches, section names, labels and exports for LINK.MOD (modules/assembler/asm_obj.h), 1 MiB
DEF ASM_FILE_BLOCK   EQU $2130;included and INCBIN files, packed whole from here
DEF ASM_FILE_END     EQU $387E;then build.cache's new index, and the build log
DEF ASM_CACHE_BLOCK  EQU $387E;build.cache: where pass 1 found each file, 128 blocks (modules/assembler/asm_cache.c)
DEF ASM_CACHE_BLOCKS EQU 128
DEF ASM_LOG_BLOCK    EQU $38FE;build.log's text, 2 blocks (up to ADD_MAX / 512); in pass 1, the cache's directory and FAT sectors
DEF ASM_LINK_BLOCK   EQU $3900;what ASM.MOD hands LINK.MOD (AsmLink in modules/assembler/asm_obj.h)
DEF ASM_SNAP_BLOCK   EQU $3901;the symbol table and charmaps after the prelude, put back for each unit (255 blocks)
DEF ASM_SNAP_END     EQU $3A00
DEF ASM_PREP_BLOCK   EQU $3A00;LINK.MOD's check of build.obj before ASM.MOD runs: which units are unchanged (3 blocks, AsmPrep)
DEF ASM_SECTOR_BLOCK EQU $3A03;a directory sector LINK.MOD reads (ModSector)
DEF ASM_OLD_BLOCK    EQU $307E;the last build.obj, loaded at the files' end (up to ASM_FILE_END) while it's used
DEF ASM_BUILD_BLOCK  EQU $2130;the new build.obj, put together over the files after the link (FileWriteImage $2000)
DEF MODULE_ABI     EQU 26;newest ABI the host provides, modules built for older ones still load
DEF MODULE_TABLE   EQU $7F00;ABI jump table in resident bank 1, 3 bytes per entry
DEF MODULE_SLOTS   EQU 51;entries reserved for it
DEF MODULE_FORMAT  EQU 1;one page, BSS after the code
DEF MODULE_FORMAT_WIDE EQU 2;pages MODULE_PAGE and MODULE_PAGE2, BSS at MODULE_BSS
DEF MODULE_HEADER  EQU 32;bytes before the payload
DEF MODULE_H_FORMAT   EQU 4;header offsets, after the "FPKM" magic
DEF MODULE_H_ABI      EQU 5;ABI the module needs
DEF MODULE_H_ID       EQU 6
DEF MODULE_H_PAGE     EQU 7
DEF MODULE_H_ADDRESS  EQU 8;16 bit fields are little endian
DEF MODULE_H_ENTRY    EQU 10;offset into the payload
DEF MODULE_H_LENGTH   EQU 12;payload bytes
DEF MODULE_H_BSS      EQU 14;offset, at or after the payload
DEF MODULE_H_BSS_SIZE EQU 16
DEF MODULE_H_CRC      EQU 18;Fletcher-16 (8-bit sums) of the payload, every page's, from $FFFF (ModuleSum)
DEF MODULE_H_PAGE2    EQU 20;wide modules: the second page and its payload bytes, which follow the first's
DEF MODULE_H_LENGTH2  EQU 21
DEF MODULE_H_PAGE3    EQU 23;a third page and its bytes, which follow the second's; both 0 without one
DEF MODULE_H_LENGTH3  EQU 24
DEF MODULE_H_PAGE4    EQU 26;and a fourth: each extra page is a 3-byte record (page, length) from MODULE_H_PAGE2
DEF MODULE_H_LENGTH4  EQU 27
DEF MODULE_H_PAGE5    EQU 29;and a fifth, which ends the header
DEF MODULE_H_LENGTH5  EQU 30
DEF MODULE_H_RESERVED EQU 32;zero up to MODULE_HEADER
DEF MODULE_PAGES_MAX EQU 5
DEF MODULE_ERR_ABI    EQU 20;RunModule results past FatFs's FRESULT codes
DEF MODULE_ERR_VERIFY EQU 21;a page copy didn't read back
DEF MODULE_ERR_COPY   EQU 22;a copy failed while the module ran (ModProgress), which stopped it
DEF MODULE_STAT_SECONDS EQU 0;ModStat: seconds since the module started (60 frames each)
DEF MODULE_STAT_FRAMES EQU 1;the frames since the module started, their low 16 bits: to time a short step
DEF MODULE_STAT_LARGE EQU 2;the address of a byte that is nonzero while a large file is open (its add buffer is PSRAM from ADD_BLOCK, which a module must not touch then), to read only
DEF MODULE_STAT_RETRIES EQU 3;PSRAM block copies that read back wrong and were copied again
DEF MODULE_STAT_FS EQU 4;the address of FatFs's volume (FATFS), to read only
DEF MODULE_STAT_FILE EQU 5;and of the file ModFile and ModLoad last opened (FIL: its directory entry's sector and place)
DEF MODULE_STAT_BOX EQU 6;the address of the box ModMenu opened: its top screen row, rows, x and width in pixels (to read only)
DEF MODULE_STAT_ROWS EQU 7;the text rows between the bars (TB_ROWS - 2 at 160x144, 26 at 256x224, 54 at 512x448)
DEF MODULE_STAT_STOP EQU 8;1 if held B, or Escape or Ctrl+C next in the keyboard's queue (popped; other keys stay), asks to stop: waits a frame; always 0 in a wide module (only the LCD interrupt runs)

;fonts
DEF FONT_MONO EQU 0
DEF FONT_VWF  EQU 1
DEF FONT_FIXED EQU 2;4 pixel fixed width, for text
DEF FONT_H1    EQU 3;markdown headings 1-4: the fixed font 1 pixel taller, stretched with 2 pixel strokes (8, 7, 6, 5 pixel cells)
DEF FONT_H4    EQU 6

;text styles (TBLex): a byte per character in tile_attrs, its width in pixels in the low 4 bits
;and its style in the high 4, style_looks (the theme's, src/ui/theme.asm) has what each style looks like
DEF STYLE_WIDTH       EQU %00001111
DEF STYLE_TEXT        EQU 0
DEF STYLE_BOLD        EQU 1
DEF STYLE_ITALIC      EQU 2
DEF STYLE_BOLD_ITALIC EQU 3
DEF STYLE_MARK        EQU 4;markdown markers (#, *, _, `)
DEF STYLE_CODE        EQU 5;`code`
DEF STYLE_HEAD        EQU 6;headings 1-4 (their fonts are bold)
DEF STYLE_HEAD_BOLD   EQU 7;headings 5 and 6
DEF STYLE_COMMENT     EQU 8;code (TBLexCode)
DEF STYLE_KEYWORD     EQU 9;C keywords, asm instructions
DEF STYLE_TYPE        EQU 10;C types, asm registers and conditions
DEF STYLE_STRING      EQU 11;strings and chars
DEF STYLE_NUMBER      EQU 12;numbers and constants
DEF STYLE_PREPROC     EQU 13;C preprocessor, asm directives
DEF STYLE_LABEL       EQU 14;asm labels
DEF LOOK_BOLD   EQU %00000001;ORed 1 pixel right (stretched in the fixed font), wider
DEF LOOK_ITALIC EQU %00000010;top half shifted 1 pixel right
DEF LOOK_DIM    EQU %00000100;dim ink: dark grey on DMG, color 2 on SGB and GBC
DEF LOOK_ACCENT EQU %00001000;GBC: accent ink, color 1 of the palette in bits 4-6 (never with LOOK_DIM)
DEF LOOK_PALETTE EQU %01110000;GBC: the palette of the tiles it's in
DEF LOOK_CODE   EQU %10000000;the 4 pixel code font in a proportional row (bold and italic don't apply then)
DEF LANG_PLAIN   EQU 0;how text is styled, from the file name's extension
DEF LANG_MD      EQU 1
DEF LANG_C       EQU 2;.c, .h
DEF LANG_ASM     EQU 3;.asm, .inc, .s (RGBDS)
DEF LANG_PROJECT EQU 4;project.gbp: FILE > BUILD's project (modules/assembler/asm_proj.c)
DEF LANG_CODE    EQU 5;any other extension with a syntax definition
;syntax definitions (scripts/syntax.py): code (C and up) is styled by the one loaded (syn_flags)
DEF SYN_VERSION  EQU 1
DEF SYN_HEADER   EQU 16;bytes before the bucket offsets, the last 12 are copied to syn_flags
DEF SYN_KEY_MAX  EQU 12;longest key: the extension, or the whole name without one (Makefile)
DEF KEYWORD_MAX  EQU 16;longest keyword
DEF SYN_FOLD     EQU 0;syn_flags: keywords are case insensitive
DEF SYN_DOT      EQU 1;. can be in a word
DEF SYN_LABEL    EQU 2;a word at column 0 (or .word after spaces) is a label
DEF SYN_RADIX    EQU 3;$ and % start numbers
DEF SYN_LOADED   EQU 7;a definition is loaded
DEF PATH_SIZE    EQU 128;the open file's folder (file_dir)
DEF FS_NAME_SIZE EQU 65;src/fatfs/file_api.h

;on screen keyboard
DEF OSK_COLS    EQU 10
DEF OSK_ROWS    EQU 5
DEF OSK_INSET   EQU 4
DEF OSK_LOWER   EQU 0
DEF OSK_SHIFT   EQU 1
DEF OSK_SYMBOLS EQU 2
DEF OSK_CAPS    EQU 3;caps lock: the shift layout, kept after typing
DEF ASCII_TAB EQU 9
DEF ASCII_LF  EQU 10
DEF ASCII_CR  EQU 13

;key events, printable keys use their character code
DEF PAD_REPEAT_DELAY EQU 20;frames before a held d-pad button or arrow key repeats
DEF KB_HELD_ALIVE_FIRST EQU 45;frames a PS/2 arrow key counts as held without the keyboard's own repeats: its delay (500 ms by default)
DEF KB_HELD_ALIVE_REPEAT EQU 20;then between them (about 92 ms by default, one lost)
DEF PAD_REPEAT_RATE  EQU 4;frames between repeats

DEF KEY_NONE      EQU 0
DEF KEY_BACKSPACE EQU 8
DEF KEY_TAB       EQU 9
DEF KEY_ENTER     EQU 10
DEF KEY_ESCAPE    EQU 27
DEF KEY_DELETE    EQU 127
DEF KEY_LEFT      EQU $80
DEF KEY_RIGHT     EQU $81
DEF KEY_UP        EQU $82
DEF KEY_DOWN      EQU $83
DEF KEY_HOME      EQU $84
DEF KEY_END       EQU $85
DEF KEY_PAGE_UP   EQU $86
DEF KEY_PAGE_DOWN EQU $87
DEF KEY_INSERT    EQU $88
DEF KEY_MENU      EQU $89;file menu (Escape, on screen keyboard)
DEF KEY_UNDO      EQU $8A
DEF KEY_REDO      EQU $8B
DEF KEY_INFO      EQU $8C;Select in the file browser
DEF KEY_CLOSE     EQU $8E;a click on a text field's close button (src/keyboard/driver_mouse.asm): the module's CANCEL
DEF KEY_LAYOUT    EQU $8D;ModInput: Select showed or hid the OSK under a module's text fields, which moved: draw them again
DEF KEY_SCROLL    EQU $8F; the scroll bar dragged and let go: ScrollTo (src/ui/scrollbar.asm)
DEF KEY_MOUSE_ROW EQU $A0; browser rows 0..15, direct selection events ($A0..$AF)
DEF KEY_F1        EQU $90;function keys are KEY_F1 + n - 1
DEF KEY_F2        EQU $91
DEF KEY_F3        EQU $92
DEF KEY_F4        EQU $93
DEF KEY_F5        EQU $94
DEF KEY_F6        EQU $95
DEF KEY_F7        EQU $96
DEF KEY_F8        EQU $97
DEF KEY_F9        EQU $98
DEF KEY_F10       EQU $99
DEF KEY_F11       EQU $9A
DEF KEY_F12       EQU $9B

;kb_modifiers
DEF KB_MOD_SCROLL_LOCK EQU %00000001;same as PS2_LED_SCROLL_LOCK
DEF KB_MOD_NUM_LOCK    EQU %00000010;same as PS2_LED_NUM_LOCK
DEF KB_MOD_CAPS_LOCK   EQU %00000100;same as PS2_LED_CAPS_LOCK
DEF KB_MOD_SUPER       EQU %00001000;Super or Menu held (each press is a KEY_MENU)
DEF KB_MOD_SUPER_BIT   EQU 3
DEF KB_MOD_ALT         EQU %00010000
DEF KB_MOD_CTRL        EQU %00100000
DEF KB_MOD_SHIFT       EQU %01000000
DEF KB_MOD_FUNCTION    EQU %10000000
DEF KB_MOD_PAD         EQU KB_MOD_FUNCTION;ModInput's key came from the pad (no driver sets Function)

;sizes
DEF STACK_SIZE       EQU 1024;FatFs needs a deep stack
DEF NAME_BUFFER_SIZE EQU 16
DEF STR_BUFFER_SIZE  EQU 25
DEF BUFFER_SIZE      EQU 1024;32x32 tiles
