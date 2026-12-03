#ifndef CONSTANTS
#define CONSTANTS

// ram banks 
#define MAIN_SRAM_BANK 240//PSRAM blocks 240-255 hold settings and the clipboard

// sprite props
#define FLIP_X_PAL  (OAMF_XFLIP | OAMF_PAL1 )
#define FLIP_Y_PAL  (OAMF_YFLIP | OAMF_PAL1 )
#define FLIP_XY_PAL (FLIP_X_PAL | FLIP_Y_PAL)
#define FLIP_XY     (OAMF_XFLIP | OAMF_YFLIP)

// sprite draw flags
#define SPRITE_FLAGS_SKIP      0b00000001
#define SPRITE_FLAGS_CLEAR_END 0b00000010

// ui draw flags
#define DRAW_FLAGS_BKG      0b00000000
#define DRAW_FLAGS_WIN      0b00000001
#define DRAW_FLAGS_PAD_TOP  0b00000010
#define DRAW_FLAGS_NO_SPACE 0b00000100

//text buffer
//PSRAM through the 512 byte window at 0xBE00, 0xBD03 = 1 (128KB-256KB), blocks are banks
#define TB_BANKS     127//blocks 0-126, positions are 16 bit
#define TB_BANK_SIZE 0x0200u
#define TB_BASE      0xBE00u
#define TB_PSRAM_HIGH 1//0xBD03
#define UNDO_BANK    128//undo log in blocks 128-239
#define UNDO_BANKS   112
//the data file in protected PSRAM from 0x3D00, above ROMs and snapshot staging
#define DATA_BLOCK         0x3D00u//0xBD03:0xBD02
#define DATA_FONTS         1//the styled fonts (FontStyles order), 2KB each
#define DATA_BORDER_TILES  41//the SGB border's 8KB of tiles
#define DATA_BORDER_MAP    57//its map and palettes, 4KB
#define DATA_FIXED         65//the base fixed font, four blocks
#define DATA_HELP          69//two 32-line help screens, 32 bytes per line
#define DATA_MONO          73//base monospaced glyphs, four blocks
#define DATA_SHIFTS        77//seven blocks, paired right/left shift tables
#define DATA_WIDTHS        84//VWF bold widths, 256 bytes
#define DATA_BLOCKS        85
#define DATA_VERSION       5//block 0 starts with "EDITOR.DAT" and this
#define NAME_HISTORY_BLOCK DATA_BLOCK+DATA_BLOCKS//16 scratch blocks, separate from document undo
#define SYNTAX_BLOCK       NAME_HISTORY_BLOCK+16//the open file's syntax definition (/GBCSYS/SYNTAX, fs_LoadSyntax)
#define SYNTAX_BLOCKS      3//up to MODULE_BSS_BACKUP
#define FIND_SEARCH        0//FIND.MOD's modes (its context's first word): EDIT > FIND, EDIT > REPLACE, F3 (the last search again), Ctrl+D
#define FIND_REPLACE       1
#define FIND_AGAIN         2
#define FIND_NEXT          3//Ctrl+D: the next instance of the selection (none: the word at the cursor selected)
#define FIND_TOP           1//ModGoto's flags: the match's row at the top, and selected without drawing it
#define FIND_QUIET         2
#define COLUMN_KEYS        1//column selection (src/editor/column.c): its columns in col_a and col_c
#define COLUMN_MOUSE       0b00010000//KB_MOD_ALT: a drag with Alt+Shift (src/keyboard/driver_mouse.asm): the anchor's and cursor's own columns
#define FIND_BLOCK         0x3A04u//FIND.MOD's last search (offset 0) and replacement (offset 64), NUL-terminated Latin-1
#define THEME_LIST_BLOCK   0x3A80u//the themes in /GBCSYS/THEMES for THEME.MOD: their count, then names from offset 16, 16 bytes each
#define THEME_LIST_MAX     31
#define THEME_JSON_BLOCK   0x3A81u//a theme file's text, THEME.MOD's to parse or to save (src/ui/theme.c)
#define THEME_JSON_BLOCKS  8
//the language: the UI's strings and help (scripts/strings.py), from EDITOR.DAT's tail or /GBCSYS/LANG/xx.DAT,
//in PSRAM between the snapshot staging and MODULE_STAGE5
#define LANG_BLOCK         0x3CA4u
#define LANG_BLOCKS        28
#define LANG_HELP          1//the two help screens, in DATA_HELP's layout
#define LANG_MENU          5//the in-game menu's tiles and error line (scripts/ingame_menu.py), 2 blocks
#define LANG_TABLE         7//the strings: an offset per string (from here), then the strings
#define LANG_VERSION       1
#define LANG_MAX           47//characters a string may have (str_text holds one)
#define WIN_SIZE           0xC000u//the part of a large file in the text buffer (src/fatfs/fatfs.c)
#define WIN_CHUNKS         WIN_SIZE/512+1//sector boundaries in it
#define MAX_PIECES         96//a large file's piece table (src/fatfs/fatfs.c)
#define ADD_BLOCK          0x0400u//text added to a large file, PSRAM 512KB up to the save states at 0x3E40
// Long-lived fullscreen image/overlay backup must survive modules and snapshots.
//the browser's sorted list (modules/browser.c, SETTINGS > SORT): kept while the browser runs, nothing else uses it
#define SORT_BLOCK         0x3A08u//the entries' records, 32 bytes each, then their order (SORT_ORDER)
#define SORT_ORDER         0x3A78u//the records' indexes sorted, 2 bytes each, 7 blocks
#define SORT_META          0x3A7Fu//the entries sorted and how many are folders (2 bytes each)
#define SORT_MAX           1792//entries sorted at most, 112 blocks of records (a bigger folder is listed as it is)
#define SORT_NONE          0//sort_mode's keys (SETTINGS > SORT, its strings' order)
#define SORT_NAME          1
#define SORT_CREATED       2
#define SORT_ACCESSED      3
#define SORT_MODIFIED      4
#define SORT_KEY           7
#define SORT_DESCENDING    0x80
#define SGB_FILE_BLOCK     0x3B00u
#define SGB_FILE_BLOCKS    0x90
#define OVERLAY_BACKUP     0x3B90u
#define SGB_BOX_BLOCK      0x3BA0u//one protected sector: 19 menu lines, independent of wide rows
#define SGB_ROWS_BLOCK     0x3BB0u//fullscreen rows: 64 characters then 64 styles, four rows a block (src/ui/geometry.asm's RowStage)
#define SGB_ROWS_BLOCKS    14//56 rows
#define SGB_HASH_BLOCK     0x3BBEu//the fullscreen client's hash of each wide row's content, kept while the row is unwritten (src/ui/geometry.asm's RowHashCached)
#define ADD_MAX            0x6E0000//stop before the persistent fullscreen image
#define TB_SIZE      (TB_BANK_SIZE*TB_BANKS)
#define TB_CLIP_OFFSET 0x0180u//the clipboard's text in PSRAM blocks 240-255 (src/sram.asm), after the settings and the theme
//the theme in use (src/ui/theme.asm): in the settings block, before the clipboard, so the swap file keeps it
#define THEME_OFFSET    0x0100u//from the settings block's start (TB_BASE + THEME_OFFSET in its window)
#define THEME_PALETTES  0//8 GBC palettes of 4 RGB555 colours: 0 paper, 1 accent ink (and palette 0's the selection), 2 dim ink, 3 ink
#define THEME_LOOKS     64//a look (LOOK_*) for each style (STYLE_*), and THEME_BARS
#define THEME_BARS      15//the header and footer's look: palette, ink and bold
#define THEME_NAME      80//the theme's file name in /GBCSYS/THEMES without .json, up to THEME_NAME_MAX chars and a 0
#define THEME_NAME_MAX  12
#define THEME_SIGNATURE 96//"THM1" once it's set (else ThemeApply writes the built-in light theme)
#define THEME_EDITED    100//1: changed since it was loaded or saved (THEME.MOD)
#define THEME_ENTRY     101//THEME.MOD's selected entry, for when it runs again (after a save)
#define THEME_JSON_SIZE 102//the text THEME.MOD left at THEME_JSON_BLOCK for the host to save (2 bytes)
#define THEME_SIZE      104
//THEME.MOD's result (src/ui/theme.c)
#define THEME_DONE      0//closed, nothing changed
#define THEME_CHANGED   1//closed after changing the theme in use
#define THEME_SAVE      2//save THEME_JSON_SIZE bytes at THEME_JSON_BLOCK as THEME_NAME, then run it again
#define THEME_SAVE_AS   3//the same, a name asked for first
#define THEME_TILES     0x80//ModTiles' row | THEME_TILES: TB_COLS GBC palette numbers follow the tiles
#define TB_CLIP_SIZE (0x2000u-TB_CLIP_OFFSET)
#define UNDO_SIZE    (TB_BANK_SIZE*UNDO_BANKS)
#define FOOTER_MARKER 0x7F//private clock alignment marker, separate from button icons
#define TB_COLS   20//tiles per row
#define TB_ROWS   18
#define SGB_ATTR_PAIRS TB_ROWS/2//SGB at 160x144: a pair of rows an attribute packet (src/sgb/attributes.asm)
#define TB_WIDTH  TB_COLS*8//pixels per row
#define TB_STRIDE 40//characters per row in tile_buffer
#define RENDER_SPANS 5//render_spans: other selections' spans on rows that have one (src/editor/carets.asm)
#define CARETS_MAX 8//kept selections (src/editor/carets.asm// with the cursor's, 9 places): a sprite each
#define CARET_SPRITE 4//after the cursor, keyboard highlight, pointer and scroll bar (src/ui/scrollbar.asm)
#define MAX_SCREEN_ROWS 56//logical row capacity: 512x448's (SGB fullscreen)// the GB renderer remains 18 rows
#define WIDE_ROWS 28//SGB fullscreen's rows at 256x224
#define RESOLUTION_512 2//SETTINGS > RESOLUTION's 512x448 (src/sgb/client.h)
#define GB_MAX_ROWS 28//the GB renderer's tables (render_row_blocks, ring_blocks), filled only in its layout
#define MAX_ROW_STRIDE 64
#define BOX_STRIDE 20//characters per line of the menu box's text, 0 ends a line
#define MOD_HEADER 0xFE//ModText's rows for the file name and status bars (a list row can be TB_ROWS at 256x224)
#define MOD_STATUS 0xFF
#define MOD_SPAN 0x80//ModSelect's row | MOD_SPAN: the row's other selection (render_spans), the first kept
#define HEADER_LINE TB_ROWS//tile_buffer rows of the file name and status bars
#define STATUS_LINE (TB_ROWS + 1)

//loadable modules (src/modules, notes/MODULES.md)// module_build.py and
//check_module_abi.py read these too
#define MODULE_PAGE    13//the OS page a module borrows
#define MODULE_STAGE   0x3D80u//PSRAM: the validated module page, 15 blocks
#define MODULE_BACKUP  0x3D90u//PSRAM: the borrowed OS page, 15 blocks
//wide modules (MODULE_FORMAT_WIDE) borrow a second and maybe a third page and keep their BSS in the
//editor's WRAMX buffers
#define MODULE_PAGE2   12
#define MODULE_PAGE3   5
#define MODULE_PAGE4   4
#define MODULE_PAGE5   15//the keyboard handlers: nothing a wide module calls reaches them (check_module_abi.py)
#define MODULE_STAGE2  0x3DA0u//each page's blocks are in ModuleStages (runtime.asm): 0x20 apart up to the fourth
#define MODULE_BACKUP2 0x3DB0u
#define MODULE_STAGE3  0x3DC0u
#define MODULE_BACKUP3 0x3DD0u
#define MODULE_STAGE4  0x3DE0u
#define MODULE_BACKUP4 0x3DF0u
#define MODULE_STAGE5  0x3CC0u//the fifth below DATA_BLOCK, past the snapshot staging (0x3C00, 0xA4 blocks)
#define MODULE_BACKUP5 0x3CD0u
#define MODULE_BSS     0xD000u//tile_buffer: the editor's buffers, saved to PSRAM meanwhile (src/wram.asm)
#define MODULE_BSS_SIZE 3072//6 blocks
#define MODULE_BSS_BACKUP 0x3D68u//below the staging blocks: 0x3E00 and up broke the cart on hardware (2026-11-12)
#define MODULE_BSS_HELD 0x3D70u//a wide module's BSS while ModProgress draws with the editor's buffers back
#define MODULE_FAIL_BLOCK 0x3D6Eu//a restore that never read back, recorded before restarting (ShowModuleRestart)
#define MODULE_SOURCE_CHUNK 128//bytes ModSource copies at most
//ASM.MOD (modules/assembler/asm.c): inside the large-file add buffer, so only text-buffer documents assemble
#define ASM_IMAGE_BLOCK  0x0400u//the ROM image, up to ASM_IMAGE_BLOCKS
#define ASM_IMAGE_BLOCKS 2048//1 MiB, 64 banks
#define ASM_SYMBOL_BLOCK 0x0C00u//the symbol table, 1024 blocks (65536 8-byte units)// the first holds the 256 hash heads
#define ASM_HEAP_BLOCK   0x1000u//the EQUS heap, 128 blocks (64 KiB)
#define ASM_CHARMAP_BLOCK 0x1080u//names, 8 maps' heads, then a 60 KiB pool (129 blocks)
#define ASM_SECTION_BLOCK 0x1110u//the section table, 32 blocks (512 32-byte records)
#define ASM_DATA_BLOCK   0x1130u//each ROM section's bytes as pass 2 assembles them, before LINK.MOD places them (1 MiB)
#define ASM_DATA_END     0x1930u
#define ASM_OBJ_BLOCK    0x1930u//each unit's patches, section names, labels and exports for LINK.MOD (modules/assembler/asm_obj.h), 1 MiB
#define ASM_FILE_BLOCK   0x2130u//included and INCBIN files, packed whole from here
#define ASM_FILE_END     0x387Eu//then build.cache's new index, and the build log
#define ASM_CACHE_BLOCK  0x387Eu//build.cache: where pass 1 found each file, 128 blocks (modules/assembler/asm_cache.c)
#define ASM_CACHE_BLOCKS 128
#define ASM_LOG_BLOCK    0x38FEu//build.log's text, 2 blocks (up to ADD_MAX / 512)// in pass 1, the cache's directory and FAT sectors
#define ASM_LINK_BLOCK   0x3900u//what ASM.MOD hands LINK.MOD (AsmLink in modules/assembler/asm_obj.h)
#define ASM_SNAP_BLOCK   0x3901u//the symbol table and charmaps after the prelude, put back for each unit (255 blocks)
#define ASM_SNAP_END     0x3A00u
#define ASM_PREP_BLOCK   0x3A00u//LINK.MOD's check of build.obj before ASM.MOD runs: which units are unchanged (3 blocks, AsmPrep)
#define ASM_SECTOR_BLOCK 0x3A03u//a directory sector LINK.MOD reads (ModSector)
#define ASM_OLD_BLOCK    0x307Eu//the last build.obj, loaded at the files' end (up to ASM_FILE_END) while it's used
#define ASM_BUILD_BLOCK  0x2130u//the new build.obj, put together over the files after the link (FileWriteImage 0x2000)
#define MODULE_ABI     17//newest ABI the host provides, modules built for older ones still load
#define MODULE_TABLE   0x7F00u//ABI jump table in resident bank 1, 3 bytes per entry
#define MODULE_SLOTS   43//entries reserved for it
#define MODULE_FORMAT  1//one page, BSS after the code
#define MODULE_FORMAT_WIDE 2//pages MODULE_PAGE and MODULE_PAGE2, BSS at MODULE_BSS
#define MODULE_HEADER  32//bytes before the payload
#define MODULE_H_FORMAT   4//header offsets, after the "FPKM" magic
#define MODULE_H_ABI      5//ABI the module needs
#define MODULE_H_ID       6
#define MODULE_H_PAGE     7
#define MODULE_H_ADDRESS  8//16 bit fields are little endian
#define MODULE_H_ENTRY    10//offset into the payload
#define MODULE_H_LENGTH   12//payload bytes
#define MODULE_H_BSS      14//offset, at or after the payload
#define MODULE_H_BSS_SIZE 16
#define MODULE_H_CRC      18//Fletcher-16 (8-bit sums) of the payload, every page's, from 0xFFFF (ModuleSum)
#define MODULE_H_PAGE2    20//wide modules: the second page and its payload bytes, which follow the first's
#define MODULE_H_LENGTH2  21
#define MODULE_H_PAGE3    23//a third page and its bytes, which follow the second's// both 0 without one
#define MODULE_H_LENGTH3  24
#define MODULE_H_PAGE4    26//and a fourth: each extra page is a 3-byte record (page, length) from MODULE_H_PAGE2
#define MODULE_H_LENGTH4  27
#define MODULE_H_PAGE5    29//and a fifth, which ends the header
#define MODULE_H_LENGTH5  30
#define MODULE_H_RESERVED 32//zero up to MODULE_HEADER
#define MODULE_PAGES_MAX 5
#define MODULE_ERR_ABI    20//RunModule results past FatFs's FRESULT codes
#define MODULE_ERR_VERIFY 21//a page copy didn't read back
#define MODULE_ERR_COPY   22//a copy failed while the module ran (ModProgress), which stopped it
#define MODULE_STAT_SECONDS 0//ModStat: seconds since the module started (60 frames each)
#define MODULE_STAT_FRAMES 1//the frames since the module started, their low 16 bits: to time a short step
#define MODULE_STAT_RETRIES 3//PSRAM block copies that read back wrong and were copied again
#define MODULE_STAT_FS 4//the address of FatFs's volume (FATFS), to read only
#define MODULE_STAT_FILE 5//and of the file ModFile and ModLoad last opened (FIL: its directory entry's sector and place)
#define MODULE_STAT_BOX 6//the address of the box ModMenu opened: its top screen row, rows, x and width in pixels (to read only)
#define MODULE_STAT_ROWS 7//the text rows between the bars (TB_ROWS - 2 at 160x144, 26 at 256x224, 54 at 512x448)

//fonts
#define FONT_MONO 0
#define FONT_VWF  1
#define FONT_FIXED 2//4 pixel fixed width, for text
#define FONT_H1    3//markdown headings 1-4: the fixed font 1 pixel taller, stretched with 2 pixel strokes (8, 7, 6, 5 pixel cells)
#define FONT_H4    6

//text styles (TBLex): a byte per character in tile_attrs, its width in pixels in the low 4 bits
//and its style in the high 4, style_looks (the theme's, src/ui/theme.asm) has what each style looks like
#define STYLE_WIDTH       0b00001111
#define STYLE_TEXT        0
#define STYLE_BOLD        1
#define STYLE_ITALIC      2
#define STYLE_BOLD_ITALIC 3
#define STYLE_MARK        4//markdown markers (#, *, _, `)
#define STYLE_CODE        5//`code`
#define STYLE_HEAD        6//headings 1-4 (their fonts are bold)
#define STYLE_HEAD_BOLD   7//headings 5 and 6
#define STYLE_COMMENT     8//code (TBLexCode)
#define STYLE_KEYWORD     9//C keywords, asm instructions
#define STYLE_TYPE        10//C types, asm registers and conditions
#define STYLE_STRING      11//strings and chars
#define STYLE_NUMBER      12//numbers and constants
#define STYLE_PREPROC     13//C preprocessor, asm directives
#define STYLE_LABEL       14//asm labels
#define LOOK_BOLD   0b00000001//ORed 1 pixel right (stretched in the fixed font), wider
#define LOOK_ITALIC 0b00000010//top half shifted 1 pixel right
#define LOOK_DIM    0b00000100//dim ink: dark grey on DMG, color 2 on SGB and GBC
#define LOOK_ACCENT 0b00001000//GBC: accent ink, color 1 of the palette in bits 4-6 (never with LOOK_DIM)
#define LOOK_PALETTE 0b01110000//GBC: the palette of the tiles it's in
#define LOOK_CODE   0b10000000//the 4 pixel code font in a proportional row (bold and italic don't apply then)
#define LANG_PLAIN   0//how text is styled, from the file name's extension
#define LANG_MD      1
#define LANG_C       2//.c, .h
#define LANG_ASM     3//.asm, .inc, .s (RGBDS)
#define LANG_PROJECT 4//project.gbp: FILE > BUILD's project (modules/assembler/asm_proj.c)
#define LANG_CODE    5//any other extension with a syntax definition
//syntax definitions (scripts/syntax.py): code (C and up) is styled by the one loaded (syn_flags)
#define SYN_VERSION  1
#define SYN_HEADER   16//bytes before the bucket offsets, the last 12 are copied to syn_flags
#define SYN_KEY_MAX  12//longest key: the extension, or the whole name without one (Makefile)
#define KEYWORD_MAX  16//longest keyword
#define SYN_FOLD     0//syn_flags: keywords are case insensitive
#define SYN_DOT      1//. can be in a word
#define SYN_LABEL    2//a word at column 0 (or .word after spaces) is a label
#define SYN_RADIX    3//$ and % start numbers
#define SYN_LOADED   7//a definition is loaded
#define PATH_SIZE    128//the open file's folder (file_dir)
#define FS_NAME_SIZE 65//src/fatfs/file_api.h

//on screen keyboard
#define OSK_COLS    10
#define OSK_ROWS    5
#define OSK_INSET   4
#define OSK_LOWER   0
#define OSK_SHIFT   1
#define OSK_SYMBOLS 2
#define OSK_CAPS    3//caps lock: the shift layout, kept after typing
#define ASCII_TAB 9
#define ASCII_LF  10
#define ASCII_CR  13

//key events, printable keys use their character code
#define PAD_REPEAT_DELAY 20//frames before a held d-pad button or arrow key repeats
#define KB_HELD_ALIVE_FIRST 45//frames a PS/2 arrow key counts as held without the keyboard's own repeats: its delay (500 ms by default)
#define KB_HELD_ALIVE_REPEAT 20//then between them (about 92 ms by default, one lost)
#define PAD_REPEAT_RATE  4//frames between repeats

#define KEY_NONE      0
#define KEY_BACKSPACE 8
#define KEY_TAB       9
#define KEY_ENTER     10
#define KEY_ESCAPE    27
#define KEY_DELETE    127
#define KEY_LEFT      0x80
#define KEY_RIGHT     0x81
#define KEY_UP        0x82
#define KEY_DOWN      0x83
#define KEY_HOME      0x84
#define KEY_END       0x85
#define KEY_PAGE_UP   0x86
#define KEY_PAGE_DOWN 0x87
#define KEY_INSERT    0x88
#define KEY_MENU      0x89//file menu (Escape, on screen keyboard)
#define KEY_UNDO      0x8A
#define KEY_REDO      0x8B
#define KEY_INFO      0x8C//Select in the file browser
#define KEY_OSK       0x8D//terminal input: toggle the on-screen keyboard
#define KEY_OSK_PRESS 0x8E
#define KEY_SCROLL    0x8F// the scroll bar dragged and let go: ScrollTo (src/ui/scrollbar.asm)
#define KEY_OSK_UP    0x9C
#define KEY_OSK_DOWN  0x9D
#define KEY_OSK_LEFT  0x9E
#define KEY_OSK_RIGHT 0x9F
#define KEY_MOUSE_ROW 0xA0// browser rows 0..15, direct selection events (0xA0..0xAF)
#define KEY_F1        0x90//function keys are KEY_F1 + n - 1
#define KEY_F2        0x91
#define KEY_F3        0x92
#define KEY_F4        0x93
#define KEY_F5        0x94
#define KEY_F6        0x95
#define KEY_F7        0x96
#define KEY_F8        0x97
#define KEY_F9        0x98
#define KEY_F10       0x99
#define KEY_F11       0x9A
#define KEY_F12       0x9B

//kb_modifiers
#define KB_MOD_SCROLL_LOCK 0b00000001//same as PS2_LED_SCROLL_LOCK
#define KB_MOD_NUM_LOCK    0b00000010//same as PS2_LED_NUM_LOCK
#define KB_MOD_CAPS_LOCK   0b00000100//same as PS2_LED_CAPS_LOCK
#define KB_MOD_SUPER       0b00001000
#define KB_MOD_ALT         0b00010000
#define KB_MOD_CTRL        0b00100000
#define KB_MOD_SHIFT       0b01000000
#define KB_MOD_FUNCTION    0b10000000

//sizes
#define STACK_SIZE       1024//FatFs needs a deep stack
#define NAME_LENGTH      8
#define NAME_BUFFER_SIZE 16
#define STR_BUFFER_SIZE  25
#define BUFFER_SIZE      1024//32x32 tiles

//notes
#define C2      44
#define Db2     156
#define D2      262
#define Eb2     363
#define E2      457
#define F2      547
#define Gb2     631
#define G2      710
#define Ab2     786
#define A2      854
#define Bb2     923
#define B2      986
#define C3      1046
#define Db3     1102
#define D3      1155
#define Eb3     1205
#define E3      1253
#define F3      1297
#define Gb3     1339
#define G3      1379
#define Ab3     1417
#define A3      1452
#define Bb3     1486
#define B3      1517
#define C4      1546
#define Db4     1575
#define D4      1602
#define Eb4     1627
#define E4      1650
#define F4      1673
#define Gb4     1694
#define G4      1714
#define Ab4     1732
#define A4      1750
#define Bb4     1767
#define B4      1783
#define C5      1798
#define Db5     1812
#define D5      1825
#define Eb5     1837
#define E5      1849
#define F5      1860
#define Gb5     1871
#define G5      1881
#define Ab5     1890
#define A5      1899
#define Bb5     1907
#define B5      1915
#define C6      1923
#define Db6     1930
#define D6      1936
#define Eb6     1943
#define E6      1949
#define F6      1954
#define Gb6     1959
#define G6      1964
#define Ab6     1969
#define A6      1974
#define Bb6     1978
#define B6      1982
#define C7      1985
#define Db7     1988
#define D7      1992
#define Eb7     1995
#define E7      1998
#define F7      2001
#define Gb7     2004
#define G7      2006
#define Ab7     2009
#define A7      2011
#define Bb7     2013
#define B7      2015

//Noise Shift Clock
#define NOISE_DIV_2   0x00
#define NOISE_DIV_4   0x10
#define NOISE_DIV_8   0x20
#define NOISE_DIV_16  0x30
#define NOISE_DIV_32  0x40
#define NOISE_DIV_64  0x50
#define NOISE_DIV_128 0x60
#define NOISE_DIV_256 0x70
#define NOISE_DIV_512 0x80
#define NOISE_DIV_1K  0x90
#define NOISE_DIV_2K  0xA0
#define NOISE_DIV_4K  0xB0
#define NOISE_DIV_8K  0xC0
#define NOISE_DIV_16K 0xD0

//Periodic Noise (15 counter steps)
#define NOISE_STUTTER    0x0 //A square plus a pulse at random pulse widths
#define NOISE_RUMBLE     0x1 //The same waveform but faster
#define NOISE_ENGINE     0x2 //The same waveform but even faster
#define NOISE_LOW_TONE   0x3 //Sounds like D5
#define NOISE_UNDERTONE  0x4 //Sounds like E5 + 50cents
#define NOISE_MIDDLETONE 0x5 //Sounds like B5 + 50cents
#define NOISE_OVERTONE   0x6 //Sounds like D6 + 50cents
#define NOISE_HIGH_TONE  0x7 //Sounds like D7

//Pseudorandom Noise (7 counter steps)
#define NOISE_EARTHQUAKE 0x8 //A square with a thin pulse at random pulse widths
#define NOISE_SPACESHIP  0x9 //The same waveform but faster
#define NOISE_OCEAN      0xA //The same waveform but even faster
#define NOISE_SCRATCH    0xB //You get the idea
#define NOISE_GLITCH     0xC //A fairly clean white-noise sample, unrelated to other instruments
#define NOISE_VOLCANO    0xD //A pulse with rapidly changing pulse width
#define NOISE_SCREAM     0xE //The same waveform but faster
#define NOISE_STATIC     0xF //The same waveform but even faster

#endif //CONSTANTS
