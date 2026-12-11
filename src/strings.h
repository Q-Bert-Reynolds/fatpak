/* Generated from data/strings/strings.csv by scripts/strings.py. */
#ifndef FATPAK_STRINGS_H
#define FATPAK_STRINGS_H
// PutStr(dest, id) and Str(id) (src/strings.asm), ModString in modules; S_PART(id, n) is the
// text after its nth {}, up to the next
#define S_PART(id, n) ((id) | ((n) << 12))
#define STR_COUNT 454
#define STR_HASH 0x061Eu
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
#define S_BEDIT_CUT 54 // CUT
#define S_BEDIT_COPY 55 // COPY
#define S_BEDIT_PASTE 56 // PASTE
#define S_BEDIT_FIND 57 // FIND
#define S_NO 58 // NO
#define S_YES 59 // YES
#define S_LANG_EN 60 // ENGLISH
#define S_LANG_ES 61 // ESPAÑOL
#define S_DISCARD_CHANGES 62 // DISCARD CHANGES?
#define S_DELETE_TITLE 63 // DELETE {}?
#define S_NO_SD_CARD 64 // NO SD CARD
#define S_NO_FAT_VOLUME 65 // NO FAT VOLUME
#define S_SD_ERROR_N 66 // SD ERROR {}
#define S_SD_ERROR 67 // SD ERROR
#define S_DISK_FULL 68 // DISK FULL
#define S_TOO_BIG 69 // TOO BIG
#define S_SAVED 70 // SAVED
#define S_SAVE_NOT_BACKED_UP 71 // SAVE NOT BACKED UP
#define S_NOT_ASM_FILE 72 // NOT AN ASM FILE
#define S_FILE_TOO_BIG 73 // FILE TOO BIG
#define S_TOO_BIG_TO_COPY 74 // TOO BIG TO COPY
#define S_TEXT_FULL 75 // TEXT FULL
#define S_TOO_MANY_EDITS 76 // TOO MANY EDITS: SAVE
#define S_MODULE_MISSING 77 // MODULE MISSING
#define S_MODULE_DAMAGED 78 // MODULE DAMAGED
#define S_MODULE_NEWER_OS 79 // MODULE NEEDS NEW OS
#define S_RESTORE_FAILED 80 // RESTORE FAILED {}:{}
#define S_MODULE_LOAD_FAILED 81 // MODULE LOAD FAILED {}:{}
#define S_NAME_EXISTS 82 // Name already exists
#define S_CANT_PASTE 83 // Can't paste here
#define S_INVALID_NAME 84 // Invalid name/path
#define S_SD_FAILED 85 // SD operation failed
#define S_FOLDER_NOT_EMPTY 86 // Folder isn't empty
#define S_READ_ONLY 87 // File is read only
#define S_FILE_IS_OPEN 88 // File is open
#define S_CLIPBOARD_EMPTY 89 // Clipboard empty
#define S_SELECT_FILE 90 // Select file/folder
#define S_PATH_TOO_LONG 91 // Path is too long
#define S_LANGUAGE_MISSING 92 // Language file missing
#define S_BROWSER_HINT 93 // <A>Open <SELECT>Shell <START>Menu
#define S_INFO_HINT 94 // <A>Open <B>Exit <START>Menu
#define S_LOADING 95 // Loading...
#define S_DELETING 96 // Deleting...
#define S_RESTARTING 97 // Restarting...
#define S_MOVING 98 // Moving...
#define S_COPYING 99 // Copying...
#define S_RENAMING 100 // Renaming...
#define S_READING_INFO 101 // Reading info...
#define S_ASSEMBLING 102 // Assembling...
#define S_COMPILING 103 // Compiling...
#define S_WRITING 104 // Writing...
#define S_SAVING 105 // Saving...
#define S_PREPARING_GAME 106 // Preparing game...
#define S_LOADING_KB 107 // Loading {}/{} KB
#define S_BUILD_PASS1 108 // Pass 1: {}k lines
#define S_BUILD_PASS2 109 // Pass 2: {}%
#define S_BUILD_UNIT 110 // Assembling: {}%
#define S_BUILD_AT_LINE 111 // line {}
#define S_BUILD_LINE 112 // Line {}
#define S_BUILD_DONE 113 // Built {} KB
#define S_C_ERROR 114 // C ERROR {}
#define S_ERR_SYNTAX 115 // SYNTAX ERROR
#define S_ERR_SYMBOL 116 // UNKNOWN SYMBOL
#define S_ERR_DUPLICATE 117 // ALREADY DEFINED
#define S_ERR_RANGE 118 // VALUE TOO BIG
#define S_ERR_JR 119 // JR TOO FAR
#define S_ERR_OPERAND 120 // BAD OPERAND
#define S_ERR_SECTION 121 // NO SECTION
#define S_ERR_FULL 122 // SECTION FULL
#define S_ERR_FORWARD 123 // NOT YET DEFINED
#define S_ERR_UNSUPPORTED 124 // NOT SUPPORTED
#define S_ERR_NAME 125 // NAME TOO LONG
#define S_ERR_DIVIDE 126 // DIVIDE BY ZERO
#define S_ERR_MNEMONIC 127 // BAD INSTRUCTION
#define S_ERR_PHASE 128 // PHASE ERROR
#define S_ERR_STRING 129 // BAD STRING
#define S_ERR_SCOPE 130 // NO GLOBAL LABEL
#define S_ERR_SYMBOLS 131 // TOO MANY SYMBOLS
#define S_ERR_EMPTY 132 // NO CODE
#define S_ERR_BANK 133 // BAD BANK
#define S_ERR_ASSERT 134 // ASSERT FAILED
#define S_ERR_FILE 135 // NO SUCH FILE
#define S_ERR_NESTING 136 // TOO DEEP
#define S_ERR_OVERLAP 137 // SECTIONS OVERLAP
#define S_UNTITLED 138 // Untitled
#define S_SELECTED 139 // {} selected
#define S_LINE_COL 140 // Line {}, Col {}
#define S_SAVE_AS 141 // Save as
#define S_IN_FOLDER 142 // in
#define S_CLOCK_YEAR 143 // Year
#define S_CLOCK_MONTH 144 // Month
#define S_CLOCK_DAY 145 // Day
#define S_CLOCK_HOUR 146 // Hour
#define S_CLOCK_MINUTE 147 // Minute
#define S_CLOCK_SECOND 148 // Second
#define S_CLOCK_HINT 149 // <LR> Edit <A>Set <B>Back
#define S_CLOCK_INVALID 150 // Invalid date or no clock
#define S_HELP_HINT 151 // <UD>Scroll <B>Exit
#define S_THEME_HINT 152 // <A>Edit <LR>Theme
#define S_ON 153 // On
#define S_OFF 154 // Off
#define S_INFO_TYPE 155 // Type:
#define S_INFO_SIZE 156 // Size:
#define S_INFO_CREATED 157 // Created:
#define S_INFO_ACCESSED 158 // Accessed:
#define S_INFO_MODIFIED 159 // Modified:
#define S_INFO_READ 160 // Read:
#define S_INFO_HEADER 161 // Header:
#define S_INFO_WORDS 162 // Words:
#define S_INFO_LINES 163 // Lines:
#define S_INFO_COUNTS 164 // Counts:
#define S_INFO_TITLE 165 // Title:
#define S_INFO_PLATFORM 166 // Platform:
#define S_INFO_SGB 167 // Super GB:
#define S_INFO_MAPPER 168 // Mapper:
#define S_INFO_ROM 169 // ROM:
#define S_INFO_RAM 170 // RAM:
#define S_INFO_REGION 171 // Region:
#define S_INFO_REVISION 172 // Revision:
#define S_INFO_CHECKSUM 173 // Header checksum:
#define S_TYPE_TEXT 174 // Plain Text
#define S_TYPE_MARKDOWN 175 // Markdown
#define S_TYPE_C 176 // C source
#define S_TYPE_ASM 177 // Assembly
#define S_TYPE_FOLDER 178 // Folder
#define S_TYPE_GAME 179 // Game Boy ROM
#define S_TYPE_BINARY 180 // Binary
#define S_SD_ERROR_LOWER 181 // SD error
#define S_TOO_SHORT 182 // Too short
#define S_BINARY_FILE 183 // Binary file
#define S_SKIPPED 184 // Skipped (>32KB)
#define S_GB_ONLY 185 // Game Boy
#define S_INFO_YES 186 // Yes
#define S_INFO_NO 187 // No
#define S_NONE 188 // --
#define S_RAM_MBC2 189 // 512 x 4 bits
#define S_GB_COLOR_ONLY 190 // Color only
#define S_GB_BOTH 191 // GB / Color
#define S_UNKNOWN 192 // Unknown
#define S_JAPAN 193 // Japan
#define S_OVERSEAS 194 // Overseas
#define S_CHECK_OK 195 // OK
#define S_CHECK_BAD 196 // Bad
#define S_MAPPER_TYPE 197 // type
#define S_KB_TITLE 198 // KEYBOARD TEST
#define S_KB_PS2 199 // Found at boot: PS/2
#define S_KB_NONE 200 // Found at boot: none, listening anyway
#define S_KB_CODES 201 // Raw bytes (newest last):
#define S_KB_BACK 202 // <A> Pause  <B> Back
#define S_KB_BYTES 203 // Bytes {}   with errors {}
#define S_KB_KEY 204 // Key {}   modifiers {}
#define S_KB_FINISH 205 // finish
#define S_KB_PARITY 206 // parity
#define S_KB_START 207 // start
#define S_KB_UNUSED3 208 //
#define S_KB_UNUSED4 209 //
#define S_KB_TIMEOUT 210 // timeout
#define S_TILE_N 211 // Tile
#define S_TOOL_WHITE 212 // White
#define S_TOOL_LIGHT 213 // Light grey
#define S_TOOL_DARK 214 // Dark grey
#define S_TOOL_BLACK 215 // Black
#define S_TOOL_PENCIL 216 // Pencil
#define S_TOOL_FILL 217 // Fill
#define S_TOOL_PICKER 218 // Pick a colour
#define S_TOOL_UNDO 219 // Undo
#define S_TOOL_REDO 220 // Redo
#define S_TOOL_FLIP_H 221 // Flip horizontally
#define S_TOOL_FLIP_V 222 // Flip vertically
#define S_TOOL_ROTATE 223 // Rotate clockwise
#define S_TOOL_SHIFT_L 224 // Shift left
#define S_TOOL_SHIFT_R 225 // Shift right
#define S_TOOL_SHIFT_U 226 // Shift up
#define S_TOOL_SHIFT_D 227 // Shift down
#define S_TOOL_COPY 228 // Copy tile
#define S_TOOL_PASTE 229 // Paste tile
#define S_TOOL_PREV 230 // Previous tiles
#define S_TOOL_NEXT 231 // Next tiles
#define S_TOOL_REPLACE 232 // Replace all
#define S_TILE_UNSAVED 233 // Unsaved edits
#define S_INGAME_RESUME 234 // Resume game
#define S_INGAME_SAVE 235 // Save state
#define S_INGAME_LOAD 236 // Load state
#define S_INGAME_RETURN 237 // Return to OS
#define S_INGAME_ERROR 238 // State / SD error
#define S_INGAME_FOOTER 239 // <A> Select  <B> Resume
#define S_MODULE_COPY_FAILED 240 // COPY FAILED {}:{}
#define S_BUILD_LOADING 241 // loading
#define S_BUILD_LINKING 242 // Placing sections
#define S_BUILD_FINISHING 243 // Finishing
#define S_DRIVER_NONE 244 // NONE
#define S_DRIVER_PS2 245 // PS/2 KEYBOARD
#define S_DRIVER_IGKB 246 // iGKBv1
#define S_DRIVER_IGKB2 247 // iGKBv2
#define S_KB_PAUSED 248 // PAUSED (A resumes)
#define S_MAP_READING 249 // Reading map...
#define S_CSV_READING 250 // Reading table...
#define S_CSV_EMPTY 251 // Empty
#define S_ANIM_NONE 252 // No animations
#define S_ANIM_BAD 253 // Can't read this one
#define S_ANIM_FRAME 254 // Frame
#define S_ANIM_FRAMES 255 //  frames
#define S_ANIM_PARTS 256 //  parts
#define S_TMAP_TILES 257 //  tiles
#define S_TMAP_PALETTES 258 //  palettes
#define S_TMAP_NO_SIZE 259 // No size in .asm
#define S_TMAP_TOO_BIG 260 // Over 32x32 tiles
#define S_TMAP_NO_TILES 261 // No .tiles file
#define S_MAP_LARGE 262 // Close the large
#define S_MAP_LARGE2 263 // file to view maps
#define S_MAP_CANT_BUILD 264 // Can't build the
#define S_MAP_ERROR_N 265 // map: error {}
#define S_MAP_WRAPPER 266 // (wrapper)
#define S_MAP_CHUNK 267 // chunk
#define S_CC_PASS 268 // Compiling {}/3
#define S_MODULE_CRASHED 269 // CRASH LOGGED {}:{}
#define S_HIDDEN_HIDE 270 // HIDE
#define S_HIDDEN_SHOW 271 // SHOW
#define S_SORT_NONE 272 // NONE
#define S_SORT_NAME 273 // NAME
#define S_SORT_TYPE 274 // TYPE
#define S_SORT_CREATED 275 // CREATED
#define S_SORT_ACCESSED 276 // ACCESSED
#define S_SORT_MODIFIED 277 // MODIFIED
#define S_THEME_HEADER 278 // Theme: {}
#define S_THEME_E_TEXT 279 // Text
#define S_THEME_E_BOLD 280 // Bold
#define S_THEME_E_ITALIC 281 // Italic
#define S_THEME_E_BOLD_ITALIC 282 // Bold italic
#define S_THEME_E_MARK 283 // # * _ ` markers
#define S_THEME_E_CODE 284 // `code`
#define S_THEME_E_HEAD 285 // # Headings
#define S_THEME_E_HEAD_BOLD 286 // ##### Headings 5 and 6
#define S_THEME_E_COMMENT 287 // // comments
#define S_THEME_E_KEYWORD 288 // keywords
#define S_THEME_E_TYPE 289 // types
#define S_THEME_E_STRING 290 // "strings"
#define S_THEME_E_NUMBER 291 // 123456789
#define S_THEME_E_PREPROC 292 // #directives
#define S_THEME_E_LABEL 293 // labels:
#define S_THEME_E_BARS 294 // Header and footer
#define S_THEME_E_THEME 295 // Theme
#define S_THEME_E_PALETTE 296 // Palette {}
#define S_THEME_P_PALETTE 297 // PALETTE {}
#define S_THEME_P_INK 298 // INK: COLOR {}
#define S_THEME_P_BOLD 299 // BOLD: {}
#define S_THEME_P_ITALIC 300 // ITALIC: {}
#define S_THEME_P_FONT 301 // FONT: {}
#define S_THEME_V_TEXT 302 // TEXT
#define S_THEME_V_CODE 303 // CODE
#define S_THEME_P_COLOR 304 // {}  R{}  G{}  B{}
#define S_THEME_BOX_HINT 305 // <LR>Change <B>Done
#define S_THEME_COLOR_HINT 306 // <LR>Change <A>Next <B>Done
#define S_THEME_KEEP 307 // KEEP EDITING
#define S_THEME_DISCARD 308 // DISCARD EDITS
#define S_THEME_HELP 309 // <UD>Pick <A>Edit
#define S_THEME_HELP_CHANGE 310 // <LR>Change a value
#define S_THEME_HELP_NEXT 311 // <A>Next colour
#define S_THEME_HELP_DONE 312 // <B>Close the box
#define S_THEME_UNREADABLE 313 // Can't read the theme
#define S_THEME_NAME_LONG 314 // Up to 12 characters
#define S_FIND_HINT 315 // Find...
#define S_REPLACE_HINT 316 // Replace...
#define S_REPLACE_ALL_HINT 317 // Replace All
#define S_FIND_FOOTER 318 // <SELECT>Keyboard <START>Submit
#define S_FIND_KEYS_FOOTER 319 // <ESC>Exit ↵Find ≡Menu
#define S_MATCHES 320 // {} of {} matches
#define S_NOT_FOUND 321 // No matches
#define S_REPLACED_N 322 // {} replaced
#define S_REPLACED_LEFT 323 // {} replaced, {} left
#define S_FMENU_FIND 324 // FIND
#define S_FMENU_REPLACE 325 // REPLACE
#define S_REPLACE_ALL 326 // REPLACE ALL
#define S_REPLACE_CANCEL 327 // CANCEL
#define S_SEARCH_DIRECTORY 328 // DIRECTORY
#define S_SEARCH_RECURSIVE 329 // RECURSIVE
#define S_SEARCH_ALL_FILES 330 // ALL FILES
#define S_SEARCH_CANCEL 331 // CANCEL
#define S_SEARCHING 332 // Searching... {}
#define S_SEARCH_FOUND 333 // {} found
#define S_SEARCH_PATH 334 // /GBCSYS/MODULES/SEARCH.MOD
#define S_FIND_PATH 335 // /GBCSYS/MODULES/FIND.MOD
#define S_BROWSER_PATH 336 // /GBCSYS/MODULES/BROWSER.MOD
#define S_NAME_PATH 337 // /GBCSYS/MODULES/NAME.MOD
#define S_TERMINAL_PATH 338 // /GBCSYS/MODULES/TERMINAL.MOD
#define S_TERMINAL_FOOTER 339 // <SELECT>Keyboard <START>Menu
#define S_TERMINAL_KEYS_FOOTER 340 // ↵Run ≡Menu
#define S_TERMINAL_HELP_COMMANDS 341 // help pwd cd ls [-al] stat echo
#define S_TERMINAL_HELP_MORE 342 // cat more head hexdump cp [-r] mv rm
#define S_TERMINAL_HELP_WRITES 343 // touch mkdir rmdir clear history
#define S_TERMINAL_HELP_SCRIPTS 344 // modules source; $? last result
#define S_TERMINAL_HELP_MOVE 345 // Left/Right: move cursor
#define S_TERMINAL_HELP_SELECT 346 // Shift+arrows: select
#define S_TERMINAL_HELP_PAD 347 // Hold A + D-pad: select
#define S_TERMINAL_HELP_ALL 348 // Ctrl+A: select all
#define S_TERMINAL_HELP_COPY 349 // Ctrl+X/C/V: cut/copy/paste
#define S_TERMINAL_HELP_HISTORY 350 // Up/Down: history
#define S_TERMINAL_HELP_OSK 351 // Tab/Edit: complete; Select: OSK
#define S_TERMINAL_HELP_MENU 352 // Start: menu; Close: browser
#define S_TERMINAL_READ_PATH 353 // /GBCSYS/MODULES/TERMREAD.MOD
#define S_TERMINAL_MORE 354 // -- more --
#define S_TERMINAL_PAGE_HINT 355 // <A>More <B>Cancel <START>Menu
#define S_TERMINAL_FILE_ERROR 356 // Cannot open path
#define S_TERMINAL_READ_ERROR 357 // File read failed
#define S_TERMINAL_DIRECTORY_ERROR 358 // Cannot read directory
#define S_TERMINAL_ENTRY_ERROR 359 // Cannot read entry
#define S_TERMINAL_EMPTY 360 // (empty)
#define S_TERMINAL_FILE 361 // File
#define S_TERMINAL_DIRECTORY 362 // Directory
#define S_TERMINAL_SIZE 363 // Bytes:
#define S_TERMINAL_MODIFIED 364 // Modified:
#define S_TERMINAL_PATH_REQUIRED 365 // A path is required
#define S_TERMINAL_EDIT_PATH 366 // /GBCSYS/MODULES/TERMEDIT.MOD
#define S_TERMINAL_COMPLETE 367 // COMPLETE
#define S_TERMINAL_NO_MATCH 368 // No matching completion
#define S_TERMINAL_COMPLETE_LONG 369 // Completion exceeds line limit
#define S_TERMINAL_COMPLETE_POSITION 370 // Complete at end without selection
#define S_TERMINAL_COMPLETE_SYNTAX 371 // Cannot complete this syntax
#define S_TERMINAL_NO_MODULES 372 // No registered modules found
#define S_TERMINAL_SHELL_PATH 373 // /GBCSYS/MODULES/TERMCMD.MOD
#define S_TERMINAL_WRITE_HOST 374 // Host lacks write support
#define S_TERMINAL_DIRECTORY_BUSY 375 // Directory is in use
#define S_TERMINAL_NOT_DIRECTORY 376 // Not a directory
#define S_TERMINAL_WRITE_ERROR 377 // Directory operation failed
#define S_TERMINAL_WRITE_PATH 378 // Use exact directory entry names
#define S_TERMINAL_COPY_DIRECTORY 379 // Use cp -r for a folder
#define S_TERMINAL_COPY_INSIDE 380 // Cannot copy into itself
#define S_TERMINAL_COPY_ERROR 381 // File copy failed
#define S_TERMINAL_REMOVE_DIRECTORY 382 // rm accepts files only
#define S_TERMINAL_FILE_BUSY 383 // File or directory is in use
#define S_TERMINAL_MOVE_INSIDE 384 // Cannot move into itself
#define S_TERMINAL_MOVE_ERROR 385 // File move failed
#define S_TERMINAL_REMOVE_ERROR 386 // File removal failed
#define S_TERMINAL_REMOVE_HELP 387 // rm [--] file: permanent delete
#define S_TERMINAL_TOUCH_DIRECTORY 388 // touch accepts files only
#define S_TERMINAL_TOUCH_ERROR 389 // File touch failed
#define S_TERMINAL_TOOL_PATH 390 // /GBCSYS/MODULES/TERMTOOL.MOD
#define S_TERMINAL_TOOL_DIRECTORY 391 // A file is required
#define S_TERMINAL_TOOL_APPLICATION 392 // Use a .gb or .gbc application
#define S_TERMINAL_HELP_TOOLS 393 // edit open run find grep build asm cc
#define S_TERMINAL_STORAGE_ERROR 394 // Terminal storage error
#define S_TERMINAL_HELP_REDIRECT 395 // > file, >> append, 2> errors; && ||
#define S_TERMINAL_REDIRECT_UNSUPPORTED 396 // This command can't redirect
#define S_TERMINAL_SEQUENCE_SYNTAX 397 // Missing command near ; && ||
#define S_TERMINAL_SCRIPT_NESTED 398 // A script can't run source
#define S_TERMINAL_SCRIPT_LONG 399 // Script line {} is too long
#define S_TERMINAL_STOPPED 400 // Stopped
#define S_TERMINAL_SYNTAX 401 // Syntax: command [word]
#define S_TERMINAL_UNKNOWN 402 // Unknown command. Try help.
#define S_TERMINAL_UNEXPECTED 403 // Unexpected argument
#define S_TERMINAL_BAD_PATH 404 // Invalid/long path
#define S_TERMINAL_USE_PROJECT 405 // Use project.gbp
#define S_TERMINAL_REDIRECT_IO 406 // Redirection I/O error
#define S_TERMINAL_REDIRECT_PATH 407 // Invalid/busy output path
#define S_TERMINAL_RECOVERY_KEPT 408 // Recovery files retained:
#define S_TERMINAL_REDIRECT_FAILED 409 // Redirection failed
#define S_TERMINAL_ASM_USAGE 410 // Usage: asm source.asm [-o file]
#define S_TERMINAL_CC_USAGE 411 // Usage: cc [-S] source.c [-o file]
#define S_TERMINAL_SOURCE_OPEN 412 // Cannot open source
#define S_TERMINAL_SOURCE_C 413 // Use a .c source
#define S_TERMINAL_SOURCE_ASM 414 // Use an .asm source
#define S_TERMINAL_SOURCE_BIG 415 // Source exceeds 65535 bytes
#define S_TERMINAL_OUTPUT_EXISTS 416 // Output exists/invalid
#define S_TERMINAL_SOURCE_READ 417 // Cannot read source
#define S_TERMINAL_OUTPUT_KEPT 418 // Incomplete output retained:
#define S_TERMINAL_CLOSE_LARGE 419 // Close large document first
#define S_TERMINAL_CLIP_LONG 420 // Clipboard exceeds line limit
#define S_TERMINAL_PASTE_LINE 421 // Paste requires one text line
#define S_TERMINAL_CLIP_UNAVAILABLE 422 // Clipboard unavailable
#define S_TERMINAL_GIT_PATH 423 // /GBCSYS/MODULES/GIT.MOD
#define S_GIT_USAGE 424 // git init|add|status|commit|config|...
#define S_GIT_UNKNOWN 425 // git: unknown command
#define S_GIT_INITIALIZED 426 // Initialized empty repository in
#define S_GIT_REINITIALIZED 427 // Reinitialized repository in
#define S_GIT_INIT_FAILED 428 // git init: can't write the folder
#define S_GIT_NOT_REPOSITORY 429 // Not a git repository
#define S_GIT_KEY 430 // Key must be section.name
#define S_GIT_CONFIG_READ 431 // Can't read .git/config
#define S_GIT_CONFIG_WRITE 432 // Can't write .git/config
#define S_GIT_BAD_OBJECT 433 // Not a valid object name
#define S_GIT_OBJECT_BAD 434 // Damaged object
#define S_GIT_OBJECT_WRITE 435 // Can't write the object
#define S_GIT_AMBIGUOUS 436 // Ambiguous object name
#define S_GIT_COMMIT_USAGE 437 // git commit -m "message" | -F file
#define S_GIT_INDEX_BAD 438 // Index damaged or unsupported
#define S_GIT_INDEX_WRITE 439 // Can't write .git/index
#define S_GIT_OUTSIDE 440 // Path is outside the repository
#define S_GIT_NO_MATCH 441 // Path matches no files
#define S_GIT_TOO_MANY 442 // Too many files or folders
#define S_GIT_HEAD_BAD 443 // HEAD or a branch is damaged
#define S_GIT_NO_BRANCH 444 // HEAD (no branch)
#define S_GIT_NO_COMMITS 445 // No commits yet on
#define S_GIT_IDENTITY 446 // Set user.name and user.email first
#define S_GIT_CLOCK 447 // Set the clock first
#define S_GIT_NOTHING 448 // Nothing to commit
#define S_GIT_EMPTY_MESSAGE 449 // Empty commit message
#define S_GIT_ROOT_COMMIT 450 //  (root-commit)
#define S_GIT_DETACHED 451 // detached HEAD
#define S_GIT_IGNORED 452 // Path is ignored (add -f adds it)
#define S_GIT_MESSAGE_LONG 453 // Commit message too long
#endif
