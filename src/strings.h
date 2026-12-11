/* Generated from data/strings/strings.csv by scripts/strings.py. */
#ifndef FATPAK_STRINGS_H
#define FATPAK_STRINGS_H
// PutStr(dest, id) and Str(id) (src/strings.asm), ModString in modules; S_PART(id, n) is the
// text after its nth {}, up to the next
#define S_PART(id, n) ((id) | ((n) << 12))
#define STR_COUNT 465
#define STR_HASH 0x3BE5u
#define LANGUAGES 2
#define LANG_CODES "ENES" // 2 characters each: /GBCSYS/LANG/<code>.DAT
#define S_MENU_FILE 0 // FILE
#define S_MENU_EDIT 1 // EDIT
#define S_MENU_SETTINGS 2 // SETTINGS
#define S_MENU_HELP 3 // HELP
#define S_MENU_CLOSE 4 // CLOSE
#define S_BMENU_FILE 5 // FILE
#define S_BMENU_EDIT 6 // EDIT
#define S_BMENU_SETTINGS 7 // SETTINGS
#define S_BMENU_HELP 8 // HELP
#define S_BMENU_RESTART 9 // RESTART
#define S_SUB_OPEN 10 // OPEN
#define S_SUB_SAVE 11 // SAVE
#define S_SUB_SAVE_AS 12 // SAVE AS
#define S_SUB_NEW 13 // NEW
#define S_SUB_BUILD 14 // BUILD
#define S_SUB_RUN 15 // RUN
#define S_SUB_UNDO 16 // UNDO
#define S_SUB_REDO 17 // REDO
#define S_SUB_CUT 18 // CUT
#define S_SUB_COPY 19 // COPY
#define S_SUB_PASTE 20 // PASTE
#define S_SUB_SELECT_ALL 21 // SELECT ALL
#define S_SUB_FIND 22 // FIND
#define S_SUB_REPLACE 23 // REPLACE
#define S_SUB_REPLACE_ALL 24 // REPLACE ALL
#define S_SUB_LINE_WRAP 25 // LINE WRAP
#define S_SUB_FULL_SCREEN 26 // FULL SCREEN
#define S_SUB_THEME 27 // THEME
#define S_SUB_LANGUAGE 28 // LANGUAGE
#define S_SUB_CLOCK 29 // CLOCK
#define S_SUB_DRIVERS 30 // DRIVERS
#define S_SUB_FONT 31 // FONT
#define S_SUB_HIDDEN 32 // HIDDEN FILES
#define S_SUB_SORT 33 // SORT
#define S_SUB_RESOLUTION 34 // RESOLUTION
#define S_SUB_KEYBOARD_TEST 35 // TEST
#define S_FILE_OPEN 36 // OPEN
#define S_FILE_OPEN_AS 37 // OPEN AS
#define S_FILE_INFO 38 // INFO
#define S_FILE_RENAME 39 // RENAME
#define S_FILE_DELETE 40 // DELETE
#define S_VIEW_TEXT 41 // TEXT
#define S_VIEW_HEX 42 // HEX
#define S_VIEW_TILES 43 // TILES
#define S_VIEW_SHEET 44 // SHEET
#define S_FONT_STANDARD 45 // STANDARD
#define S_FONT_TILES 46 // 8X8 TILES
#define S_RES_160 47 // 160x144
#define S_RES_256 48 // 256x224
#define S_RES_512 49 // 512x448
#define S_VFILE_REBUILD 50 // REBUILD
#define S_VFILE_OPEN_AS 51 // OPEN AS
#define S_VFILE_INFO 52 // INFO
#define S_VFILE_SAVE 53 // SAVE
#define S_VFILE_SAVE_AS 54 // SAVE AS
#define S_VFILE_REVERT 55 // REVERT
#define S_BEDIT_CUT 56 // CUT
#define S_BEDIT_COPY 57 // COPY
#define S_BEDIT_PASTE 58 // PASTE
#define S_BEDIT_FIND 59 // FIND
#define S_NO 60 // NO
#define S_YES 61 // YES
#define S_LANG_EN 62 // ENGLISH
#define S_LANG_ES 63 // ESPAÑOL
#define S_DISCARD_CHANGES 64 // DISCARD CHANGES?
#define S_DELETE_TITLE 65 // DELETE {}?
#define S_NO_SD_CARD 66 // NO SD CARD
#define S_NO_FAT_VOLUME 67 // NO FAT VOLUME
#define S_SD_ERROR_N 68 // SD ERROR {}
#define S_SD_ERROR 69 // SD ERROR
#define S_DISK_FULL 70 // DISK FULL
#define S_TOO_BIG 71 // TOO BIG
#define S_SAVED 72 // SAVED
#define S_SAVE_NOT_BACKED_UP 73 // SAVE NOT BACKED UP
#define S_NOT_ASM_FILE 74 // NOT AN ASM FILE
#define S_FILE_TOO_BIG 75 // FILE TOO BIG
#define S_TOO_BIG_TO_COPY 76 // TOO BIG TO COPY
#define S_TEXT_FULL 77 // TEXT FULL
#define S_TOO_MANY_EDITS 78 // TOO MANY EDITS: SAVE
#define S_MODULE_MISSING 79 // MODULE MISSING
#define S_MODULE_DAMAGED 80 // MODULE DAMAGED
#define S_MODULE_NEWER_OS 81 // MODULE NEEDS NEW OS
#define S_RESTORE_FAILED 82 // RESTORE FAILED {}:{}
#define S_MODULE_LOAD_FAILED 83 // MODULE LOAD FAILED {}:{}
#define S_NAME_EXISTS 84 // Name already exists
#define S_CANT_PASTE 85 // Can't paste here
#define S_INVALID_NAME 86 // Invalid name/path
#define S_SD_FAILED 87 // SD operation failed
#define S_FOLDER_NOT_EMPTY 88 // Folder isn't empty
#define S_READ_ONLY 89 // File is read only
#define S_FILE_IS_OPEN 90 // File is open
#define S_CLIPBOARD_EMPTY 91 // Clipboard empty
#define S_SELECT_FILE 92 // Select file/folder
#define S_PATH_TOO_LONG 93 // Path is too long
#define S_LANGUAGE_MISSING 94 // Language file missing
#define S_BROWSER_HINT 95 // <A>Open <SELECT>Shell <START>Menu
#define S_INFO_HINT 96 // <A>Open <B>Exit <START>Menu
#define S_LOADING 97 // Loading...
#define S_DELETING 98 // Deleting...
#define S_RESTARTING 99 // Restarting...
#define S_MOVING 100 // Moving...
#define S_COPYING 101 // Copying...
#define S_RENAMING 102 // Renaming...
#define S_READING_INFO 103 // Reading info...
#define S_ASSEMBLING 104 // Assembling...
#define S_COMPILING 105 // Compiling...
#define S_WRITING 106 // Writing...
#define S_SAVING 107 // Saving...
#define S_PREPARING_GAME 108 // Preparing game...
#define S_LOADING_KB 109 // Loading {}/{} KB
#define S_BUILD_PASS1 110 // Pass 1: {}k lines
#define S_BUILD_PASS2 111 // Pass 2: {}%
#define S_BUILD_UNIT 112 // Assembling: {}%
#define S_BUILD_AT_LINE 113 // line {}
#define S_BUILD_LINE 114 // Line {}
#define S_BUILD_DONE 115 // Built {} KB
#define S_C_ERROR 116 // C ERROR {}
#define S_ERR_SYNTAX 117 // SYNTAX ERROR
#define S_ERR_SYMBOL 118 // UNKNOWN SYMBOL
#define S_ERR_DUPLICATE 119 // ALREADY DEFINED
#define S_ERR_RANGE 120 // VALUE TOO BIG
#define S_ERR_JR 121 // JR TOO FAR
#define S_ERR_OPERAND 122 // BAD OPERAND
#define S_ERR_SECTION 123 // NO SECTION
#define S_ERR_FULL 124 // SECTION FULL
#define S_ERR_FORWARD 125 // NOT YET DEFINED
#define S_ERR_UNSUPPORTED 126 // NOT SUPPORTED
#define S_ERR_NAME 127 // NAME TOO LONG
#define S_ERR_DIVIDE 128 // DIVIDE BY ZERO
#define S_ERR_MNEMONIC 129 // BAD INSTRUCTION
#define S_ERR_PHASE 130 // PHASE ERROR
#define S_ERR_STRING 131 // BAD STRING
#define S_ERR_SCOPE 132 // NO GLOBAL LABEL
#define S_ERR_SYMBOLS 133 // TOO MANY SYMBOLS
#define S_ERR_EMPTY 134 // NO CODE
#define S_ERR_BANK 135 // BAD BANK
#define S_ERR_ASSERT 136 // ASSERT FAILED
#define S_ERR_FILE 137 // NO SUCH FILE
#define S_ERR_NESTING 138 // TOO DEEP
#define S_ERR_OVERLAP 139 // SECTIONS OVERLAP
#define S_UNTITLED 140 // Untitled
#define S_SELECTED 141 // {} selected
#define S_LINE_COL 142 // Line {}, Col {}
#define S_SAVE_AS 143 // Save as
#define S_IN_FOLDER 144 // in
#define S_CLOCK_YEAR 145 // Year
#define S_CLOCK_MONTH 146 // Month
#define S_CLOCK_DAY 147 // Day
#define S_CLOCK_HOUR 148 // Hour
#define S_CLOCK_MINUTE 149 // Minute
#define S_CLOCK_SECOND 150 // Second
#define S_CLOCK_HINT 151 // <LR> Edit <A>Set <B>Back
#define S_CLOCK_INVALID 152 // Invalid date or no clock
#define S_HELP_HINT 153 // <UD>Scroll <B>Exit
#define S_THEME_HINT 154 // <A>Edit <LR>Theme
#define S_ON 155 // On
#define S_OFF 156 // Off
#define S_INFO_TYPE 157 // Type:
#define S_INFO_SIZE 158 // Size:
#define S_INFO_CREATED 159 // Created:
#define S_INFO_ACCESSED 160 // Accessed:
#define S_INFO_MODIFIED 161 // Modified:
#define S_INFO_READ 162 // Read:
#define S_INFO_HEADER 163 // Header:
#define S_INFO_WORDS 164 // Words:
#define S_INFO_LINES 165 // Lines:
#define S_INFO_COUNTS 166 // Counts:
#define S_INFO_TITLE 167 // Title:
#define S_INFO_PLATFORM 168 // Platform:
#define S_INFO_SGB 169 // Super GB:
#define S_INFO_MAPPER 170 // Mapper:
#define S_INFO_ROM 171 // ROM:
#define S_INFO_RAM 172 // RAM:
#define S_INFO_REGION 173 // Region:
#define S_INFO_REVISION 174 // Revision:
#define S_INFO_CHECKSUM 175 // Header checksum:
#define S_TYPE_TEXT 176 // Plain Text
#define S_TYPE_MARKDOWN 177 // Markdown
#define S_TYPE_C 178 // C source
#define S_TYPE_ASM 179 // Assembly
#define S_TYPE_FOLDER 180 // Folder
#define S_TYPE_GAME 181 // Game Boy ROM
#define S_TYPE_BINARY 182 // Binary
#define S_SD_ERROR_LOWER 183 // SD error
#define S_TOO_SHORT 184 // Too short
#define S_BINARY_FILE 185 // Binary file
#define S_SKIPPED 186 // Skipped (>32KB)
#define S_GB_ONLY 187 // Game Boy
#define S_INFO_YES 188 // Yes
#define S_INFO_NO 189 // No
#define S_NONE 190 // --
#define S_RAM_MBC2 191 // 512 x 4 bits
#define S_GB_COLOR_ONLY 192 // Color only
#define S_GB_BOTH 193 // GB / Color
#define S_UNKNOWN 194 // Unknown
#define S_JAPAN 195 // Japan
#define S_OVERSEAS 196 // Overseas
#define S_CHECK_OK 197 // OK
#define S_CHECK_BAD 198 // Bad
#define S_MAPPER_TYPE 199 // type
#define S_KB_TITLE 200 // KEYBOARD TEST
#define S_KB_PS2 201 // Found at boot: PS/2
#define S_KB_NONE 202 // Found at boot: none, listening anyway
#define S_KB_CODES 203 // Raw bytes (newest last):
#define S_KB_BACK 204 // <A> Pause  <B> Back
#define S_KB_BYTES 205 // Bytes {}   with errors {}
#define S_KB_KEY 206 // Key {}   modifiers {}
#define S_KB_FINISH 207 // finish
#define S_KB_PARITY 208 // parity
#define S_KB_START 209 // start
#define S_KB_UNUSED3 210 //
#define S_KB_UNUSED4 211 //
#define S_KB_TIMEOUT 212 // timeout
#define S_TILE_N 213 // Tile
#define S_TOOL_WHITE 214 // White
#define S_TOOL_LIGHT 215 // Light grey
#define S_TOOL_DARK 216 // Dark grey
#define S_TOOL_BLACK 217 // Black
#define S_TOOL_PENCIL 218 // Pencil
#define S_TOOL_FILL 219 // Fill
#define S_TOOL_PICKER 220 // Pick a colour
#define S_TOOL_UNDO 221 // Undo
#define S_TOOL_REDO 222 // Redo
#define S_TOOL_FLIP_H 223 // Flip horizontally
#define S_TOOL_FLIP_V 224 // Flip vertically
#define S_TOOL_ROTATE 225 // Rotate clockwise
#define S_TOOL_SHIFT_L 226 // Shift left
#define S_TOOL_SHIFT_R 227 // Shift right
#define S_TOOL_SHIFT_U 228 // Shift up
#define S_TOOL_SHIFT_D 229 // Shift down
#define S_TOOL_COPY 230 // Copy tile
#define S_TOOL_PASTE 231 // Paste tile
#define S_TOOL_PREV 232 // Previous tiles
#define S_TOOL_NEXT 233 // Next tiles
#define S_TOOL_REPLACE 234 // Replace all
#define S_TILE_UNSAVED 235 // Unsaved edits
#define S_INGAME_RESUME 236 // Resume game
#define S_INGAME_SAVE 237 // Save state
#define S_INGAME_LOAD 238 // Load state
#define S_INGAME_RETURN 239 // Return to OS
#define S_INGAME_ERROR 240 // State / SD error
#define S_INGAME_FOOTER 241 // <A> Select  <B> Resume
#define S_MODULE_COPY_FAILED 242 // COPY FAILED {}:{}
#define S_BUILD_LOADING 243 // loading
#define S_BUILD_LINKING 244 // Placing sections
#define S_BUILD_FINISHING 245 // Finishing
#define S_DRIVER_NONE 246 // NONE
#define S_DRIVER_PS2 247 // PS/2 KEYBOARD
#define S_DRIVER_IGKB 248 // iGKBv1
#define S_DRIVER_IGKB2 249 // iGKBv2
#define S_KB_PAUSED 250 // PAUSED (A resumes)
#define S_MAP_READING 251 // Reading map...
#define S_CSV_READING 252 // Reading table...
#define S_CSV_EMPTY 253 // Empty
#define S_ANIM_NONE 254 // No animations
#define S_ANIM_BAD 255 // Can't read this one
#define S_ANIM_FRAME 256 // Frame
#define S_ANIM_FRAMES 257 //  frames
#define S_ANIM_PARTS 258 //  parts
#define S_TMAP_TILES 259 //  tiles
#define S_TMAP_PALETTES 260 //  palettes
#define S_TMAP_NO_SIZE 261 // No size in .asm
#define S_TMAP_TOO_BIG 262 // Over 32x32 tiles
#define S_TMAP_NO_TILES 263 // No .tiles file
#define S_MAP_LARGE 264 // Close the large
#define S_MAP_LARGE2 265 // file to view maps
#define S_MAP_CANT_BUILD 266 // Can't build the
#define S_MAP_ERROR_N 267 // map: error {}
#define S_MAP_WRAPPER 268 // (wrapper)
#define S_MAP_CHUNK 269 // chunk
#define S_MAP_LINE_N 270 // Map line {}:
#define S_MAP_LONG_LINE 271 // line too long
#define S_MAP_TOO_BIG 272 // map too big
#define S_MAP_UNREADABLE 273 // can't read it
#define S_MAP_READ_ONLY 274 // Old map format:
#define S_MAP_READ_ONLY2 275 // can't save it
#define S_MAP_CHANGED 276 // Changed on card:
#define S_MAP_CHANGED2 277 // Revert or Save As
#define S_MAP_SAVING 278 // Saving map...
#define S_CC_PASS 279 // Compiling {}/3
#define S_MODULE_CRASHED 280 // CRASH LOGGED {}:{}
#define S_HIDDEN_HIDE 281 // HIDE
#define S_HIDDEN_SHOW 282 // SHOW
#define S_SORT_NONE 283 // NONE
#define S_SORT_NAME 284 // NAME
#define S_SORT_TYPE 285 // TYPE
#define S_SORT_CREATED 286 // CREATED
#define S_SORT_ACCESSED 287 // ACCESSED
#define S_SORT_MODIFIED 288 // MODIFIED
#define S_THEME_HEADER 289 // Theme: {}
#define S_THEME_E_TEXT 290 // Text
#define S_THEME_E_BOLD 291 // Bold
#define S_THEME_E_ITALIC 292 // Italic
#define S_THEME_E_BOLD_ITALIC 293 // Bold italic
#define S_THEME_E_MARK 294 // # * _ ` markers
#define S_THEME_E_CODE 295 // `code`
#define S_THEME_E_HEAD 296 // # Headings
#define S_THEME_E_HEAD_BOLD 297 // ##### Headings 5 and 6
#define S_THEME_E_COMMENT 298 // // comments
#define S_THEME_E_KEYWORD 299 // keywords
#define S_THEME_E_TYPE 300 // types
#define S_THEME_E_STRING 301 // "strings"
#define S_THEME_E_NUMBER 302 // 123456789
#define S_THEME_E_PREPROC 303 // #directives
#define S_THEME_E_LABEL 304 // labels:
#define S_THEME_E_BARS 305 // Header and footer
#define S_THEME_E_THEME 306 // Theme
#define S_THEME_E_PALETTE 307 // Palette {}
#define S_THEME_P_PALETTE 308 // PALETTE {}
#define S_THEME_P_INK 309 // INK: COLOR {}
#define S_THEME_P_BOLD 310 // BOLD: {}
#define S_THEME_P_ITALIC 311 // ITALIC: {}
#define S_THEME_P_FONT 312 // FONT: {}
#define S_THEME_V_TEXT 313 // TEXT
#define S_THEME_V_CODE 314 // CODE
#define S_THEME_P_COLOR 315 // {}  R{}  G{}  B{}
#define S_THEME_BOX_HINT 316 // <LR>Change <B>Done
#define S_THEME_COLOR_HINT 317 // <LR>Change <A>Next <B>Done
#define S_THEME_KEEP 318 // KEEP EDITING
#define S_THEME_DISCARD 319 // DISCARD EDITS
#define S_THEME_HELP 320 // <UD>Pick <A>Edit
#define S_THEME_HELP_CHANGE 321 // <LR>Change a value
#define S_THEME_HELP_NEXT 322 // <A>Next colour
#define S_THEME_HELP_DONE 323 // <B>Close the box
#define S_THEME_UNREADABLE 324 // Can't read the theme
#define S_THEME_NAME_LONG 325 // Up to 12 characters
#define S_FIND_HINT 326 // Find...
#define S_REPLACE_HINT 327 // Replace...
#define S_REPLACE_ALL_HINT 328 // Replace All
#define S_FIND_FOOTER 329 // <SELECT>Keyboard <START>Submit
#define S_FIND_KEYS_FOOTER 330 // <ESC>Exit ↵Find ≡Menu
#define S_MATCHES 331 // {} of {} matches
#define S_NOT_FOUND 332 // No matches
#define S_REPLACED_N 333 // {} replaced
#define S_REPLACED_LEFT 334 // {} replaced, {} left
#define S_FMENU_FIND 335 // FIND
#define S_FMENU_REPLACE 336 // REPLACE
#define S_REPLACE_ALL 337 // REPLACE ALL
#define S_REPLACE_CANCEL 338 // CANCEL
#define S_SEARCH_DIRECTORY 339 // DIRECTORY
#define S_SEARCH_RECURSIVE 340 // RECURSIVE
#define S_SEARCH_ALL_FILES 341 // ALL FILES
#define S_SEARCH_CANCEL 342 // CANCEL
#define S_SEARCHING 343 // Searching... {}
#define S_SEARCH_FOUND 344 // {} found
#define S_SEARCH_PATH 345 // /GBCSYS/MODULES/SEARCH.MOD
#define S_FIND_PATH 346 // /GBCSYS/MODULES/FIND.MOD
#define S_BROWSER_PATH 347 // /GBCSYS/MODULES/BROWSER.MOD
#define S_NAME_PATH 348 // /GBCSYS/MODULES/NAME.MOD
#define S_TERMINAL_PATH 349 // /GBCSYS/MODULES/TERMINAL.MOD
#define S_TERMINAL_FOOTER 350 // <SELECT>Keyboard <START>Menu
#define S_TERMINAL_KEYS_FOOTER 351 // ↵Run ≡Menu
#define S_TERMINAL_HELP_COMMANDS 352 // help pwd cd ls [-al] stat echo
#define S_TERMINAL_HELP_MORE 353 // cat more head hexdump cp [-r] mv rm
#define S_TERMINAL_HELP_WRITES 354 // touch mkdir rmdir clear history
#define S_TERMINAL_HELP_SCRIPTS 355 // modules source; $? last result
#define S_TERMINAL_HELP_MOVE 356 // Left/Right: move cursor
#define S_TERMINAL_HELP_SELECT 357 // Shift+arrows: select
#define S_TERMINAL_HELP_PAD 358 // Hold A + D-pad: select
#define S_TERMINAL_HELP_ALL 359 // Ctrl+A: select all
#define S_TERMINAL_HELP_COPY 360 // Ctrl+X/C/V: cut/copy/paste
#define S_TERMINAL_HELP_HISTORY 361 // Up/Down: history
#define S_TERMINAL_HELP_OSK 362 // Tab/Edit: complete; Select: OSK
#define S_TERMINAL_HELP_MENU 363 // Start: menu; Close: browser
#define S_TERMINAL_READ_PATH 364 // /GBCSYS/MODULES/TERMREAD.MOD
#define S_TERMINAL_MORE 365 // -- more --
#define S_TERMINAL_PAGE_HINT 366 // <A>More <B>Cancel <START>Menu
#define S_TERMINAL_FILE_ERROR 367 // Cannot open path
#define S_TERMINAL_READ_ERROR 368 // File read failed
#define S_TERMINAL_DIRECTORY_ERROR 369 // Cannot read directory
#define S_TERMINAL_ENTRY_ERROR 370 // Cannot read entry
#define S_TERMINAL_EMPTY 371 // (empty)
#define S_TERMINAL_FILE 372 // File
#define S_TERMINAL_DIRECTORY 373 // Directory
#define S_TERMINAL_SIZE 374 // Bytes:
#define S_TERMINAL_MODIFIED 375 // Modified:
#define S_TERMINAL_PATH_REQUIRED 376 // A path is required
#define S_TERMINAL_EDIT_PATH 377 // /GBCSYS/MODULES/TERMEDIT.MOD
#define S_TERMINAL_COMPLETE 378 // COMPLETE
#define S_TERMINAL_NO_MATCH 379 // No matching completion
#define S_TERMINAL_COMPLETE_LONG 380 // Completion exceeds line limit
#define S_TERMINAL_COMPLETE_POSITION 381 // Complete at end without selection
#define S_TERMINAL_COMPLETE_SYNTAX 382 // Cannot complete this syntax
#define S_TERMINAL_NO_MODULES 383 // No registered modules found
#define S_TERMINAL_SHELL_PATH 384 // /GBCSYS/MODULES/TERMCMD.MOD
#define S_TERMINAL_WRITE_HOST 385 // Host lacks write support
#define S_TERMINAL_DIRECTORY_BUSY 386 // Directory is in use
#define S_TERMINAL_NOT_DIRECTORY 387 // Not a directory
#define S_TERMINAL_WRITE_ERROR 388 // Directory operation failed
#define S_TERMINAL_WRITE_PATH 389 // Use exact directory entry names
#define S_TERMINAL_COPY_DIRECTORY 390 // Use cp -r for a folder
#define S_TERMINAL_COPY_INSIDE 391 // Cannot copy into itself
#define S_TERMINAL_COPY_ERROR 392 // File copy failed
#define S_TERMINAL_REMOVE_DIRECTORY 393 // rm accepts files only
#define S_TERMINAL_FILE_BUSY 394 // File or directory is in use
#define S_TERMINAL_MOVE_INSIDE 395 // Cannot move into itself
#define S_TERMINAL_MOVE_ERROR 396 // File move failed
#define S_TERMINAL_REMOVE_ERROR 397 // File removal failed
#define S_TERMINAL_REMOVE_HELP 398 // rm [--] file: permanent delete
#define S_TERMINAL_TOUCH_DIRECTORY 399 // touch accepts files only
#define S_TERMINAL_TOUCH_ERROR 400 // File touch failed
#define S_TERMINAL_TOOL_PATH 401 // /GBCSYS/MODULES/TERMTOOL.MOD
#define S_TERMINAL_TOOL_DIRECTORY 402 // A file is required
#define S_TERMINAL_TOOL_APPLICATION 403 // Use a .gb or .gbc application
#define S_TERMINAL_HELP_TOOLS 404 // edit open run find grep build asm cc
#define S_TERMINAL_STORAGE_ERROR 405 // Terminal storage error
#define S_TERMINAL_HELP_REDIRECT 406 // > file, >> append, 2> errors; && ||
#define S_TERMINAL_REDIRECT_UNSUPPORTED 407 // This command can't redirect
#define S_TERMINAL_SEQUENCE_SYNTAX 408 // Missing command near ; && ||
#define S_TERMINAL_SCRIPT_NESTED 409 // A script can't run source
#define S_TERMINAL_SCRIPT_LONG 410 // Script line {} is too long
#define S_TERMINAL_STOPPED 411 // Stopped
#define S_TERMINAL_SYNTAX 412 // Syntax: command [word]
#define S_TERMINAL_UNKNOWN 413 // Unknown command. Try help.
#define S_TERMINAL_UNEXPECTED 414 // Unexpected argument
#define S_TERMINAL_BAD_PATH 415 // Invalid/long path
#define S_TERMINAL_USE_PROJECT 416 // Use project.gbp
#define S_TERMINAL_REDIRECT_IO 417 // Redirection I/O error
#define S_TERMINAL_REDIRECT_PATH 418 // Invalid/busy output path
#define S_TERMINAL_RECOVERY_KEPT 419 // Recovery files retained:
#define S_TERMINAL_REDIRECT_FAILED 420 // Redirection failed
#define S_TERMINAL_ASM_USAGE 421 // Usage: asm source.asm [-o file]
#define S_TERMINAL_CC_USAGE 422 // Usage: cc [-S] source.c [-o file]
#define S_TERMINAL_SOURCE_OPEN 423 // Cannot open source
#define S_TERMINAL_SOURCE_C 424 // Use a .c source
#define S_TERMINAL_SOURCE_ASM 425 // Use an .asm source
#define S_TERMINAL_SOURCE_BIG 426 // Source exceeds 65535 bytes
#define S_TERMINAL_OUTPUT_EXISTS 427 // Output exists/invalid
#define S_TERMINAL_SOURCE_READ 428 // Cannot read source
#define S_TERMINAL_OUTPUT_KEPT 429 // Incomplete output retained:
#define S_TERMINAL_CLOSE_LARGE 430 // Close large document first
#define S_TERMINAL_CLIP_LONG 431 // Clipboard exceeds line limit
#define S_TERMINAL_PASTE_LINE 432 // Paste requires one text line
#define S_TERMINAL_CLIP_UNAVAILABLE 433 // Clipboard unavailable
#define S_TERMINAL_GIT_PATH 434 // /GBCSYS/MODULES/GIT.MOD
#define S_GIT_USAGE 435 // git init|add|status|commit|config|...
#define S_GIT_UNKNOWN 436 // git: unknown command
#define S_GIT_INITIALIZED 437 // Initialized empty repository in
#define S_GIT_REINITIALIZED 438 // Reinitialized repository in
#define S_GIT_INIT_FAILED 439 // git init: can't write the folder
#define S_GIT_NOT_REPOSITORY 440 // Not a git repository
#define S_GIT_KEY 441 // Key must be section.name
#define S_GIT_CONFIG_READ 442 // Can't read .git/config
#define S_GIT_CONFIG_WRITE 443 // Can't write .git/config
#define S_GIT_BAD_OBJECT 444 // Not a valid object name
#define S_GIT_OBJECT_BAD 445 // Damaged object
#define S_GIT_OBJECT_WRITE 446 // Can't write the object
#define S_GIT_AMBIGUOUS 447 // Ambiguous object name
#define S_GIT_COMMIT_USAGE 448 // git commit -m "message" | -F file
#define S_GIT_INDEX_BAD 449 // Index damaged or unsupported
#define S_GIT_INDEX_WRITE 450 // Can't write .git/index
#define S_GIT_OUTSIDE 451 // Path is outside the repository
#define S_GIT_NO_MATCH 452 // Path matches no files
#define S_GIT_TOO_MANY 453 // Too many files or folders
#define S_GIT_HEAD_BAD 454 // HEAD or a branch is damaged
#define S_GIT_NO_BRANCH 455 // HEAD (no branch)
#define S_GIT_NO_COMMITS 456 // No commits yet on
#define S_GIT_IDENTITY 457 // Set user.name and user.email first
#define S_GIT_CLOCK 458 // Set the clock first
#define S_GIT_NOTHING 459 // Nothing to commit
#define S_GIT_EMPTY_MESSAGE 460 // Empty commit message
#define S_GIT_ROOT_COMMIT 461 //  (root-commit)
#define S_GIT_DETACHED 462 // detached HEAD
#define S_GIT_IGNORED 463 // Path is ignored (add -f adds it)
#define S_GIT_MESSAGE_LONG 464 // Commit message too long
#endif
