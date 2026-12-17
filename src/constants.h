// Generated from src/constants.asm by scripts/constants_header.py: the constants C uses. Edit that.
#ifndef CONSTANTS
#define CONSTANTS

// ram banks 
#define MAIN_SRAM_BANK 240//PSRAM blocks 240-255 hold settings and the clipboard

//text buffer
//PSRAM through the 512 byte window at $BE00, $BD03 = 1 (128KB-256KB), blocks are banks
#define TB_BANKS     127//blocks 0-126, positions are 16 bit
#define TB_BANK_SIZE 0x0200u
#define TB_PSRAM_HIGH 1//$BD03
#define UNDO_BANK    128//undo log in blocks 128-239
#define UNDO_BANKS   112
//the data file in protected PSRAM from $3D00, above ROMs and snapshot staging
#define DATA_BLOCK         0x3D00u//$BD03:$BD02
#define DATA_HELP          69//two 32-line help screens, 32 bytes per line
#define DATA_WIDTHS        84//VWF bold widths, 256 bytes
#define DATA_BLOCKS        85
#define DATA_VERSION       5//block 0 starts with "EDITOR.DAT" and this
#define NAME_HISTORY_BLOCK DATA_BLOCK+DATA_BLOCKS//16 scratch blocks, separate from document undo
#define SYNTAX_BLOCK       NAME_HISTORY_BLOCK+16//the open file's syntax definition (/GBCSYS/SYNTAX, fs_LoadSyntax)
#define SYNTAX_BLOCKS      3//up to MODULE_BSS_BACKUP
#define FIND_SEARCH        0//FIND.MOD's modes (its context's first word): EDIT > FIND, EDIT > REPLACE, F3 (the last search again), Ctrl+D,
//EDIT > REPLACE ALL
#define FIND_REPLACE       1
#define FIND_AGAIN         2
#define FIND_NEXT          3//Ctrl+D: the next instance of the selection (none: the word at the cursor selected)
#define FIND_REPLACE_ALL   4
#define FIND_TOP           1//ModGoto's flags: the match's row at the top, and selected without drawing it
#define FIND_QUIET         2
#define COLUMN_KEYS        1//column selection (src/editor/column.c): its columns in col_a and col_c
#define COLUMN_MOUSE       0b00010000//KB_MOD_ALT: a drag with Alt+Shift (src/keyboard/driver_mouse.asm): the anchor's and cursor's own columns
//Terminal session: one state block, then sixteen cached 64-byte scrollback rows.
//Complete output is spooled to /GBCSYS/TERM.TMP// bounded command history persists on SD.
//Owned only while Browse is active// independent of sort, document and module scratch.
#define TERMINAL_BLOCK     0x3A05u//3 blocks, up to SORT_BLOCK
#define TERMINAL_LINE_BLOCK 0x3A89u//the typed line, the last command, the rest of a // && || line
#define FIND_BLOCK         0x3A04u//FIND.MOD's last search (offset 0) and replacement (offset 64), NUL-terminated Latin-1// a terminal script's state from offset 256 (SCRIPT_OFFSET)
#define THEME_LIST_BLOCK   0x3A80u//the themes in /GBCSYS/THEMES for THEME.MOD: their count, then names from offset 16, 16 bytes each
#define THEME_LIST_MAX     31
#define THEME_JSON_BLOCK   0x3A81u//a theme file's text, THEME.MOD's to parse or to save (src/ui/theme.c)
#define THEME_JSON_BLOCKS  8
#define GIT_WINDOW_BLOCK   0x3A90u//GIT.MOD: inflate's last 32 KiB of output (64 blocks, to $3AD0), only while it runs
//the language: the UI's strings and help (scripts/strings.py), from EDITOR.DAT's tail or /GBCSYS/LANG/xx.DAT,
//in PSRAM between the snapshot staging and MODULE_STAGE5
#define LANG_BLOCK         0x3CA4u
#define LANG_BLOCKS        28
#define LANG_HELP          1//the two help screens, in DATA_HELP's layout
#define LANG_VERSION       1
#define LANG_MAX           47//characters a string may have (str_text holds one)
#define WIN_SIZE           0xC000u//the part of a large file in the text buffer (src/fatfs/fatfs.c)
#define WIN_CHUNKS         WIN_SIZE/512+1//sector boundaries in it
#define MAX_PIECES         96//a large file's piece table (src/fatfs/fatfs.c)
#define ADD_BLOCK          0x0400u//text added to a large file, PSRAM 512KB up to the save states at $3E40
//the browser's sorted list (modules/browser.c, SETTINGS > SORT): kept while the browser runs, nothing else uses it
#define SORT_BLOCK         0x3A08u//the entries' records, 32 bytes each, then their order (SORT_ORDER)
#define SORT_ORDER         0x3A78u//the records' indexes sorted, 2 bytes each, 7 blocks
#define SORT_META          0x3A7Fu//the entries sorted and how many are folders (2 bytes each)
#define SORT_MAX           1792//entries sorted at most, 112 blocks of records (a bigger folder is listed as it is)
#define SORT_TYPE          2//the extension, then the name
#define SORT_ACCESSED      4
#define SORT_MODIFIED      5
#define SORT_KEY           7
#define SORT_DESCENDING    0x80
// Long-lived fullscreen image/overlay backup must survive modules and snapshots.
#define SGB_FILE_BLOCK     0x3B00u
#define SGB_FILE_BLOCKS    0x90
#define OVERLAY_BACKUP     0x3B90u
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
#define UNDO_SIZE    (TB_BANK_SIZE*UNDO_BANKS)
#define FOOTER_MARKER 0x81//private clock alignment marker, blank (scripts/fonts.py's MARKERS)
#define TB_COLS   20//tiles per row
#define TB_ROWS   18
#define TB_WIDTH  TB_COLS*8//pixels per row
#define TB_STRIDE 40//characters per row in tile_buffer
#define RENDER_SPANS 5//render_spans: other selections' spans on rows that have one (src/editor/carets.asm)
#define OAM_BUFFER 0xC100u//oam_buffer's fixed address (src/gbdk.asm), for a module's sprite
#define MODULE_SPRITE 39//a module's own sprite in oam_buffer (TMAPVIEW's cursor): hidden (y 0) before it returns
#define MAX_SCREEN_ROWS 56//logical row capacity: 512x448's (SGB fullscreen)// the GB renderer remains 18 rows
#define RESOLUTION_512 2//SETTINGS > RESOLUTION's 512x448 (src/sgb/client.h)
#define GB_MAX_ROWS 28//the GB renderer's tables (render_row_blocks, ring_blocks), filled only in its layout
#define MAX_ROW_STRIDE 64
#define BOX_STRIDE 20//characters per line of the menu box's text, 0 ends a line
#define MOD_HEADER 0xFE//ModText's rows for the file name and status bars (a list row can be TB_ROWS at 256x224)
#define MOD_STATUS 0xFF
#define MOD_SPAN 0x80//ModSelect's row | MOD_SPAN: the row's other selection (render_spans), the first kept
#define MOD_KEEP 0x40//ModSelect's row | MOD_KEEP: that row's selection, the other rows' kept (CSVVIEW's ranges)
#define MOD_FIELD 0xFC//ModText's rows for the panel's text fields, between the text and the OSK: MOD_FIELD (the first) and MOD_FIELD + 1
#define PANEL_FIELDS  0b00000011//ModPanel(state): the text fields' rows (1 or 2// 0 closes the panel, the screen as it was)
#define PANEL_KEYS    0b00000100//the OSK has the pad (else the fields do: its highlight hidden, the D-pad moves in them)
#define PANEL_VIEW    0b00001000//ModPanel(state): fields to read, not edit: opening them shows neither the bars nor the OSK
#define PANEL_OPEN    0b10000000//(panel_state: the panel is up)
#define PANEL_ROWS    1//ModPanel's result: the fields have rows (not in SGB fullscreen: the status bar instead)
#define PANEL_OSK     2//and the OSK is shown
#define PANEL_INPUT_KEYS 4//and the last input was the keyboard (input_keys): a module's keyboard hints, not the pad's
#define FIELD_DIM     0x8D//in a row's text (not a text row's): what follows is in dim ink (a field's hint)
#define FIELD_RIGHT   0x8F//and the rest at the row's right edge, FIELD_RIGHT_WIDTH pixels (a field's close button)
#define FIELD_RIGHT_WIDTH 10
#define ICON_FIND     5//the fields' icons (img/ui_font.png, charmap.asm's ␅, , ⮾)
#define ICON_REPLACE  26
#define ICON_CLOSE    24
#define HEADER_LINE TB_ROWS//tile_buffer rows of the file name and status bars
#define STATUS_LINE (TB_ROWS + 1)

//loadable modules (src/modules, notes/MODULES.md)// module_build.py and
//check_module_abi.py read these too
#define MODULE_PAGE    13//the OS page a module borrows
#define MODULE_STAGE   0x3D80u//PSRAM: the validated module page, 15 blocks
//wide modules (MODULE_FORMAT_WIDE) borrow a second and maybe a third page and keep their BSS in the
//editor's WRAMX buffers
#define MODULE_PAGE2   12
#define MODULE_PAGE3   5
#define MODULE_PAGE4   4
#define MODULE_PAGE5   15//the keyboard handlers: nothing a wide module calls reaches them (check_module_abi.py)
#define MODULE_STAGE5  0x3CC0u//the fifth below DATA_BLOCK, past the snapshot staging ($3C00, $A4 blocks)
#define MODULE_BSS_SIZE 3072//6 blocks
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
#define ASM_BUILD_BLOCK  0x2130u//the new build.obj, put together over the files after the link (FileWriteImage $2000)
#define MODULE_ABI     26//newest ABI the host provides, modules built for older ones still load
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
#define MODULE_H_CRC      18//Fletcher-16 (8-bit sums) of the payload, every page's, from $FFFF (ModuleSum)
#define MODULE_H_PAGE2    20//wide modules: the second page and its payload bytes, which follow the first's
#define MODULE_H_RESERVED 32//zero up to MODULE_HEADER
#define MODULE_PAGES_MAX 5
#define MODULE_ERR_ABI    20//RunModule results past FatFs's FRESULT codes
#define MODULE_ERR_VERIFY 21//a page copy didn't read back
#define MODULE_ERR_COPY   22//a copy failed while the module ran (ModProgress), which stopped it
#define MODULE_STAT_SECONDS 0//ModStat: seconds since the module started (60 frames each)
#define MODULE_STAT_FRAMES 1//the frames since the module started, their low 16 bits: to time a short step
#define MODULE_STAT_LARGE 2//the address of a byte that is nonzero while a large file is open (its add buffer is PSRAM from ADD_BLOCK, which a module must not touch then), to read only
#define MODULE_STAT_RETRIES 3//PSRAM block copies that read back wrong and were copied again
#define MODULE_STAT_FS 4//the address of FatFs's volume (FATFS), to read only
#define MODULE_STAT_FILE 5//and of the file ModFile and ModLoad last opened (FIL: its directory entry's sector and place)
#define MODULE_STAT_BOX 6//the address of the box ModMenu opened: its top screen row, rows, x and width in pixels (to read only)
#define MODULE_STAT_ROWS 7//the text rows between the bars (TB_ROWS - 2 at 160x144, 26 at 256x224, 54 at 512x448)
#define MODULE_STAT_STOP 8//1 if held B, or Escape or Ctrl+C next in the keyboard's queue (popped// other keys stay), asks to stop: waits a frame// always 0 in a wide module (only the LCD interrupt runs)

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
#define SYN_LOADED   7//a definition is loaded
#define PATH_SIZE    128//the open file's folder (file_dir)
#define FS_NAME_SIZE 65//src/fatfs/file_api.h

//on screen keyboard
#define OSK_COLS    10
#define OSK_ROWS    5
#define OSK_LOWER   0
#define OSK_SHIFT   1
#define OSK_SYMBOLS 2
#define OSK_CAPS    3//caps lock: the shift layout, kept after typing
#define ASCII_TAB 9
#define ASCII_LF  10
#define ASCII_CR  13

//key events, printable keys use their character code
#define PAD_REPEAT_DELAY 20//frames before a held d-pad button or arrow key repeats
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
#define KEY_CLOSE     0x8E//a click on a text field's close button (src/keyboard/driver_mouse.asm): the module's CANCEL
#define KEY_LAYOUT    0x8D//ModInput: Select showed or hid the OSK under a module's text fields, which moved: draw them again
#define KEY_SCROLL    0x8F// the scroll bar dragged and let go: ScrollTo (src/ui/scrollbar.asm)
#define KEY_MOUSE_ROW 0xA0// browser rows 0..15, direct selection events ($A0..$AF)
#define KEY_F1        0x90//function keys are KEY_F1 + n - 1
#define KEY_F3        0x92
#define KEY_F5        0x94
#define KEY_F7        0x96
#define KEY_F11       0x9A

//kb_modifiers
#define KB_MOD_SUPER       0b00001000//Super or Menu held (each press is a KEY_MENU)
#define KB_MOD_ALT         0b00010000
#define KB_MOD_CTRL        0b00100000
#define KB_MOD_SHIFT       0b01000000
#define KB_MOD_FUNCTION    0b10000000
#define KB_MOD_PAD         KB_MOD_FUNCTION//ModInput's key came from the pad (no driver sets Function)

//sizes
#define BUFFER_SIZE      1024//32x32 tiles

#endif //CONSTANTS
