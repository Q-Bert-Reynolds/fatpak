/* Generated from data/strings/strings.csv by scripts/strings.py. */
#ifndef FATPAK_STRINGS_H
#define FATPAK_STRINGS_H
// PutStr(dest, id) and Str(id) (src/strings.asm), ModString in modules; S_PART(id, n) is the
// text after its nth {}, up to the next
#define S_PART(id, n) ((id) | ((n) << 12))
#define STR_COUNT 431
#define STR_HASH 0x4E99u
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
#define S_BEDIT_CUT 53 // CUT
#define S_BEDIT_COPY 54 // COPY
#define S_BEDIT_PASTE 55 // PASTE
#define S_BEDIT_FIND 56 // FIND
#define S_NO 57 // NO
#define S_YES 58 // YES
#define S_LANG_EN 59 // ENGLISH
#define S_LANG_ES 60 // ESPAÑOL
#define S_DISCARD_CHANGES 61 // DISCARD CHANGES?
#define S_DELETE_TITLE 62 // DELETE {}?
#define S_NO_SD_CARD 63 // NO SD CARD
#define S_NO_FAT_VOLUME 64 // NO FAT VOLUME
#define S_SD_ERROR_N 65 // SD ERROR {}
#define S_SD_ERROR 66 // SD ERROR
#define S_DISK_FULL 67 // DISK FULL
#define S_TOO_BIG 68 // TOO BIG
#define S_SAVED 69 // SAVED
#define S_SAVE_NOT_BACKED_UP 70 // SAVE NOT BACKED UP
#define S_NOT_ASM_FILE 71 // NOT AN ASM FILE
#define S_FILE_TOO_BIG 72 // FILE TOO BIG
#define S_TOO_BIG_TO_COPY 73 // TOO BIG TO COPY
#define S_TEXT_FULL 74 // TEXT FULL
#define S_TOO_MANY_EDITS 75 // TOO MANY EDITS: SAVE
#define S_MODULE_MISSING 76 // MODULE MISSING
#define S_MODULE_DAMAGED 77 // MODULE DAMAGED
#define S_MODULE_NEWER_OS 78 // MODULE NEEDS NEW OS
#define S_RESTORE_FAILED 79 // RESTORE FAILED {}:{}
#define S_MODULE_LOAD_FAILED 80 // MODULE LOAD FAILED {}:{}
#define S_NAME_EXISTS 81 // Name already exists
#define S_CANT_PASTE 82 // Can't paste here
#define S_INVALID_NAME 83 // Invalid name/path
#define S_SD_FAILED 84 // SD operation failed
#define S_FOLDER_NOT_EMPTY 85 // Folder isn't empty
#define S_READ_ONLY 86 // File is read only
#define S_FILE_IS_OPEN 87 // File is open
#define S_CLIPBOARD_EMPTY 88 // Clipboard empty
#define S_SELECT_FILE 89 // Select file/folder
#define S_PATH_TOO_LONG 90 // Path is too long
#define S_LANGUAGE_MISSING 91 // Language file missing
#define S_BROWSER_HINT 92 // <A>Open <SELECT>Shell <START>Menu
#define S_INFO_HINT 93 // <A>Open <B>Exit <START>Menu
#define S_LOADING 94 // Loading...
#define S_DELETING 95 // Deleting...
#define S_RESTARTING 96 // Restarting...
#define S_MOVING 97 // Moving...
#define S_COPYING 98 // Copying...
#define S_RENAMING 99 // Renaming...
#define S_READING_INFO 100 // Reading info...
#define S_ASSEMBLING 101 // Assembling...
#define S_COMPILING 102 // Compiling...
#define S_WRITING 103 // Writing...
#define S_SAVING 104 // Saving...
#define S_PREPARING_GAME 105 // Preparing game...
#define S_LOADING_KB 106 // Loading {}/{} KB
#define S_BUILD_PASS1 107 // Pass 1: {}k lines
#define S_BUILD_PASS2 108 // Pass 2: {}%
#define S_BUILD_UNIT 109 // Assembling: {}%
#define S_BUILD_AT_LINE 110 // line {}
#define S_BUILD_LINE 111 // Line {}
#define S_BUILD_DONE 112 // Built {} KB
#define S_C_ERROR 113 // C ERROR {}
#define S_ERR_SYNTAX 114 // SYNTAX ERROR
#define S_ERR_SYMBOL 115 // UNKNOWN SYMBOL
#define S_ERR_DUPLICATE 116 // ALREADY DEFINED
#define S_ERR_RANGE 117 // VALUE TOO BIG
#define S_ERR_JR 118 // JR TOO FAR
#define S_ERR_OPERAND 119 // BAD OPERAND
#define S_ERR_SECTION 120 // NO SECTION
#define S_ERR_FULL 121 // SECTION FULL
#define S_ERR_FORWARD 122 // NOT YET DEFINED
#define S_ERR_UNSUPPORTED 123 // NOT SUPPORTED
#define S_ERR_NAME 124 // NAME TOO LONG
#define S_ERR_DIVIDE 125 // DIVIDE BY ZERO
#define S_ERR_MNEMONIC 126 // BAD INSTRUCTION
#define S_ERR_PHASE 127 // PHASE ERROR
#define S_ERR_STRING 128 // BAD STRING
#define S_ERR_SCOPE 129 // NO GLOBAL LABEL
#define S_ERR_SYMBOLS 130 // TOO MANY SYMBOLS
#define S_ERR_EMPTY 131 // NO CODE
#define S_ERR_BANK 132 // BAD BANK
#define S_ERR_ASSERT 133 // ASSERT FAILED
#define S_ERR_FILE 134 // NO SUCH FILE
#define S_ERR_NESTING 135 // TOO DEEP
#define S_ERR_OVERLAP 136 // SECTIONS OVERLAP
#define S_UNTITLED 137 // Untitled
#define S_SELECTED 138 // {} selected
#define S_LINE_COL 139 // Line {}, Col {}
#define S_SAVE_AS 140 // Save as
#define S_IN_FOLDER 141 // in
#define S_CLOCK_YEAR 142 // Year
#define S_CLOCK_MONTH 143 // Month
#define S_CLOCK_DAY 144 // Day
#define S_CLOCK_HOUR 145 // Hour
#define S_CLOCK_MINUTE 146 // Minute
#define S_CLOCK_SECOND 147 // Second
#define S_CLOCK_HINT 148 // <LR> Edit <A>Set <B>Back
#define S_CLOCK_INVALID 149 // Invalid date or no clock
#define S_HELP_HINT 150 // <UD>Scroll <B>Exit
#define S_THEME_HINT 151 // <A>Edit <LR>Theme
#define S_ON 152 // On
#define S_OFF 153 // Off
#define S_INFO_TYPE 154 // Type:
#define S_INFO_SIZE 155 // Size:
#define S_INFO_CREATED 156 // Created:
#define S_INFO_ACCESSED 157 // Accessed:
#define S_INFO_MODIFIED 158 // Modified:
#define S_INFO_READ 159 // Read:
#define S_INFO_HEADER 160 // Header:
#define S_INFO_WORDS 161 // Words:
#define S_INFO_LINES 162 // Lines:
#define S_INFO_COUNTS 163 // Counts:
#define S_INFO_TITLE 164 // Title:
#define S_INFO_PLATFORM 165 // Platform:
#define S_INFO_SGB 166 // Super GB:
#define S_INFO_MAPPER 167 // Mapper:
#define S_INFO_ROM 168 // ROM:
#define S_INFO_RAM 169 // RAM:
#define S_INFO_REGION 170 // Region:
#define S_INFO_REVISION 171 // Revision:
#define S_INFO_CHECKSUM 172 // Header checksum:
#define S_TYPE_TEXT 173 // Plain Text
#define S_TYPE_MARKDOWN 174 // Markdown
#define S_TYPE_C 175 // C source
#define S_TYPE_ASM 176 // Assembly
#define S_TYPE_FOLDER 177 // Folder
#define S_TYPE_GAME 178 // Game Boy ROM
#define S_TYPE_BINARY 179 // Binary
#define S_SD_ERROR_LOWER 180 // SD error
#define S_TOO_SHORT 181 // Too short
#define S_BINARY_FILE 182 // Binary file
#define S_SKIPPED 183 // Skipped (>32KB)
#define S_GB_ONLY 184 // Game Boy
#define S_INFO_YES 185 // Yes
#define S_INFO_NO 186 // No
#define S_NONE 187 // --
#define S_RAM_MBC2 188 // 512 x 4 bits
#define S_GB_COLOR_ONLY 189 // Color only
#define S_GB_BOTH 190 // GB / Color
#define S_UNKNOWN 191 // Unknown
#define S_JAPAN 192 // Japan
#define S_OVERSEAS 193 // Overseas
#define S_CHECK_OK 194 // OK
#define S_CHECK_BAD 195 // Bad
#define S_MAPPER_TYPE 196 // type
#define S_KB_TITLE 197 // KEYBOARD TEST
#define S_KB_PS2 198 // Found at boot: PS/2
#define S_KB_NONE 199 // Found at boot: none, listening anyway
#define S_KB_CODES 200 // Raw bytes (newest last):
#define S_KB_BACK 201 // <A> Pause  <B> Back
#define S_KB_BYTES 202 // Bytes {}   with errors {}
#define S_KB_KEY 203 // Key {}   modifiers {}
#define S_KB_FINISH 204 // finish
#define S_KB_PARITY 205 // parity
#define S_KB_START 206 // start
#define S_KB_UNUSED3 207 //
#define S_KB_UNUSED4 208 //
#define S_KB_TIMEOUT 209 // timeout
#define S_TILE_N 210 // Tile
#define S_INGAME_RESUME 211 // Resume game
#define S_INGAME_SAVE 212 // Save state
#define S_INGAME_LOAD 213 // Load state
#define S_INGAME_RETURN 214 // Return to OS
#define S_INGAME_ERROR 215 // State / SD error
#define S_INGAME_FOOTER 216 // <A> Select  <B> Resume
#define S_MODULE_COPY_FAILED 217 // COPY FAILED {}:{}
#define S_BUILD_LOADING 218 // loading
#define S_BUILD_LINKING 219 // Placing sections
#define S_BUILD_FINISHING 220 // Finishing
#define S_DRIVER_NONE 221 // NONE
#define S_DRIVER_PS2 222 // PS/2 KEYBOARD
#define S_DRIVER_IGKB 223 // iGKBv1
#define S_DRIVER_IGKB2 224 // iGKBv2
#define S_KB_PAUSED 225 // PAUSED (A resumes)
#define S_MAP_READING 226 // Reading map...
#define S_CSV_READING 227 // Reading table...
#define S_CSV_EMPTY 228 // Empty
#define S_ANIM_NONE 229 // No animations
#define S_ANIM_BAD 230 // Can't read this one
#define S_ANIM_FRAME 231 // Frame
#define S_ANIM_FRAMES 232 //  frames
#define S_ANIM_PARTS 233 //  parts
#define S_TMAP_TILES 234 //  tiles
#define S_TMAP_PALETTES 235 //  palettes
#define S_TMAP_NO_SIZE 236 // No size in .asm
#define S_TMAP_TOO_BIG 237 // Over 32x32 tiles
#define S_TMAP_NO_TILES 238 // No .tiles file
#define S_MAP_LARGE 239 // Close the large
#define S_MAP_LARGE2 240 // file to view maps
#define S_MAP_CANT_BUILD 241 // Can't build the
#define S_MAP_ERROR_N 242 // map: error {}
#define S_MAP_WRAPPER 243 // (wrapper)
#define S_MAP_CHUNK 244 // chunk
#define S_CC_PASS 245 // Compiling {}/3
#define S_MODULE_CRASHED 246 // CRASH LOGGED {}:{}
#define S_HIDDEN_HIDE 247 // HIDE
#define S_HIDDEN_SHOW 248 // SHOW
#define S_SORT_NONE 249 // NONE
#define S_SORT_NAME 250 // NAME
#define S_SORT_TYPE 251 // TYPE
#define S_SORT_CREATED 252 // CREATED
#define S_SORT_ACCESSED 253 // ACCESSED
#define S_SORT_MODIFIED 254 // MODIFIED
#define S_THEME_HEADER 255 // Theme: {}
#define S_THEME_E_TEXT 256 // Text
#define S_THEME_E_BOLD 257 // Bold
#define S_THEME_E_ITALIC 258 // Italic
#define S_THEME_E_BOLD_ITALIC 259 // Bold italic
#define S_THEME_E_MARK 260 // # * _ ` markers
#define S_THEME_E_CODE 261 // `code`
#define S_THEME_E_HEAD 262 // # Headings
#define S_THEME_E_HEAD_BOLD 263 // ##### Headings 5 and 6
#define S_THEME_E_COMMENT 264 // // comments
#define S_THEME_E_KEYWORD 265 // keywords
#define S_THEME_E_TYPE 266 // types
#define S_THEME_E_STRING 267 // "strings"
#define S_THEME_E_NUMBER 268 // 123456789
#define S_THEME_E_PREPROC 269 // #directives
#define S_THEME_E_LABEL 270 // labels:
#define S_THEME_E_BARS 271 // Header and footer
#define S_THEME_E_THEME 272 // Theme
#define S_THEME_E_PALETTE 273 // Palette {}
#define S_THEME_P_PALETTE 274 // PALETTE {}
#define S_THEME_P_INK 275 // INK: COLOR {}
#define S_THEME_P_BOLD 276 // BOLD: {}
#define S_THEME_P_ITALIC 277 // ITALIC: {}
#define S_THEME_P_FONT 278 // FONT: {}
#define S_THEME_V_TEXT 279 // TEXT
#define S_THEME_V_CODE 280 // CODE
#define S_THEME_P_COLOR 281 // {}  R{}  G{}  B{}
#define S_THEME_BOX_HINT 282 // <LR>Change <B>Done
#define S_THEME_COLOR_HINT 283 // <LR>Change <A>Next <B>Done
#define S_THEME_KEEP 284 // KEEP EDITING
#define S_THEME_DISCARD 285 // DISCARD EDITS
#define S_THEME_HELP 286 // <UD>Pick <A>Edit
#define S_THEME_HELP_CHANGE 287 // <LR>Change a value
#define S_THEME_HELP_NEXT 288 // <A>Next colour
#define S_THEME_HELP_DONE 289 // <B>Close the box
#define S_THEME_UNREADABLE 290 // Can't read the theme
#define S_THEME_NAME_LONG 291 // Up to 12 characters
#define S_FIND_HINT 292 // Find...
#define S_REPLACE_HINT 293 // Replace...
#define S_REPLACE_ALL_HINT 294 // Replace All
#define S_FIND_FOOTER 295 // <SELECT>Keyboard <START>Submit
#define S_FIND_KEYS_FOOTER 296 // <ESC>Exit ↵Find ≡Menu
#define S_MATCHES 297 // {} of {} matches
#define S_NOT_FOUND 298 // No matches
#define S_REPLACED_N 299 // {} replaced
#define S_REPLACED_LEFT 300 // {} replaced, {} left
#define S_FMENU_FIND 301 // FIND
#define S_FMENU_REPLACE 302 // REPLACE
#define S_REPLACE_ALL 303 // REPLACE ALL
#define S_REPLACE_CANCEL 304 // CANCEL
#define S_SEARCH_DIRECTORY 305 // DIRECTORY
#define S_SEARCH_RECURSIVE 306 // RECURSIVE
#define S_SEARCH_ALL_FILES 307 // ALL FILES
#define S_SEARCH_CANCEL 308 // CANCEL
#define S_SEARCHING 309 // Searching... {}
#define S_SEARCH_FOUND 310 // {} found
#define S_SEARCH_PATH 311 // /GBCSYS/MODULES/SEARCH.MOD
#define S_FIND_PATH 312 // /GBCSYS/MODULES/FIND.MOD
#define S_BROWSER_PATH 313 // /GBCSYS/MODULES/BROWSER.MOD
#define S_NAME_PATH 314 // /GBCSYS/MODULES/NAME.MOD
#define S_TERMINAL_PATH 315 // /GBCSYS/MODULES/TERMINAL.MOD
#define S_TERMINAL_FOOTER 316 // <SELECT>Keyboard <START>Menu
#define S_TERMINAL_KEYS_FOOTER 317 // ↵Run ≡Menu
#define S_TERMINAL_HELP_COMMANDS 318 // help pwd cd ls [-al] stat echo
#define S_TERMINAL_HELP_MORE 319 // cat more head hexdump cp [-r] mv rm
#define S_TERMINAL_HELP_WRITES 320 // touch mkdir rmdir clear history
#define S_TERMINAL_HELP_SCRIPTS 321 // modules source; $? last result
#define S_TERMINAL_HELP_MOVE 322 // Left/Right: move cursor
#define S_TERMINAL_HELP_SELECT 323 // Shift+arrows: select
#define S_TERMINAL_HELP_PAD 324 // Hold A + D-pad: select
#define S_TERMINAL_HELP_ALL 325 // Ctrl+A: select all
#define S_TERMINAL_HELP_COPY 326 // Ctrl+X/C/V: cut/copy/paste
#define S_TERMINAL_HELP_HISTORY 327 // Up/Down: history
#define S_TERMINAL_HELP_OSK 328 // Tab/Edit: complete; Select: OSK
#define S_TERMINAL_HELP_MENU 329 // Start: menu; Close: browser
#define S_TERMINAL_READ_PATH 330 // /GBCSYS/MODULES/TERMREAD.MOD
#define S_TERMINAL_MORE 331 // -- more --
#define S_TERMINAL_PAGE_HINT 332 // <A>More <B>Cancel <START>Menu
#define S_TERMINAL_FILE_ERROR 333 // Cannot open path
#define S_TERMINAL_READ_ERROR 334 // File read failed
#define S_TERMINAL_DIRECTORY_ERROR 335 // Cannot read directory
#define S_TERMINAL_ENTRY_ERROR 336 // Cannot read entry
#define S_TERMINAL_EMPTY 337 // (empty)
#define S_TERMINAL_FILE 338 // File
#define S_TERMINAL_DIRECTORY 339 // Directory
#define S_TERMINAL_SIZE 340 // Bytes:
#define S_TERMINAL_MODIFIED 341 // Modified:
#define S_TERMINAL_PATH_REQUIRED 342 // A path is required
#define S_TERMINAL_EDIT_PATH 343 // /GBCSYS/MODULES/TERMEDIT.MOD
#define S_TERMINAL_COMPLETE 344 // COMPLETE
#define S_TERMINAL_NO_MATCH 345 // No matching completion
#define S_TERMINAL_COMPLETE_LONG 346 // Completion exceeds line limit
#define S_TERMINAL_COMPLETE_POSITION 347 // Complete at end without selection
#define S_TERMINAL_COMPLETE_SYNTAX 348 // Cannot complete this syntax
#define S_TERMINAL_NO_MODULES 349 // No registered modules found
#define S_TERMINAL_SHELL_PATH 350 // /GBCSYS/MODULES/TERMCMD.MOD
#define S_TERMINAL_WRITE_HOST 351 // Host lacks write support
#define S_TERMINAL_DIRECTORY_BUSY 352 // Directory is in use
#define S_TERMINAL_NOT_DIRECTORY 353 // Not a directory
#define S_TERMINAL_WRITE_ERROR 354 // Directory operation failed
#define S_TERMINAL_WRITE_PATH 355 // Use exact directory entry names
#define S_TERMINAL_COPY_DIRECTORY 356 // Use cp -r for a folder
#define S_TERMINAL_COPY_INSIDE 357 // Cannot copy into itself
#define S_TERMINAL_COPY_ERROR 358 // File copy failed
#define S_TERMINAL_REMOVE_DIRECTORY 359 // rm accepts files only
#define S_TERMINAL_FILE_BUSY 360 // File or directory is in use
#define S_TERMINAL_MOVE_INSIDE 361 // Cannot move into itself
#define S_TERMINAL_MOVE_ERROR 362 // File move failed
#define S_TERMINAL_REMOVE_ERROR 363 // File removal failed
#define S_TERMINAL_REMOVE_HELP 364 // rm [--] file: permanent delete
#define S_TERMINAL_TOUCH_DIRECTORY 365 // touch accepts files only
#define S_TERMINAL_TOUCH_ERROR 366 // File touch failed
#define S_TERMINAL_TOOL_PATH 367 // /GBCSYS/MODULES/TERMTOOL.MOD
#define S_TERMINAL_TOOL_DIRECTORY 368 // A file is required
#define S_TERMINAL_TOOL_APPLICATION 369 // Use a .gb or .gbc application
#define S_TERMINAL_HELP_TOOLS 370 // edit open run find grep build asm cc
#define S_TERMINAL_STORAGE_ERROR 371 // Terminal storage error
#define S_TERMINAL_HELP_REDIRECT 372 // > file, >> append, 2> errors; && ||
#define S_TERMINAL_REDIRECT_UNSUPPORTED 373 // This command can't redirect
#define S_TERMINAL_SEQUENCE_SYNTAX 374 // Missing command near ; && ||
#define S_TERMINAL_SCRIPT_NESTED 375 // A script can't run source
#define S_TERMINAL_SCRIPT_LONG 376 // Script line {} is too long
#define S_TERMINAL_STOPPED 377 // Stopped
#define S_TERMINAL_SYNTAX 378 // Syntax: command [word]
#define S_TERMINAL_UNKNOWN 379 // Unknown command. Try help.
#define S_TERMINAL_UNEXPECTED 380 // Unexpected argument
#define S_TERMINAL_BAD_PATH 381 // Invalid/long path
#define S_TERMINAL_USE_PROJECT 382 // Use project.gbp
#define S_TERMINAL_REDIRECT_IO 383 // Redirection I/O error
#define S_TERMINAL_REDIRECT_PATH 384 // Invalid/busy output path
#define S_TERMINAL_RECOVERY_KEPT 385 // Recovery files retained:
#define S_TERMINAL_REDIRECT_FAILED 386 // Redirection failed
#define S_TERMINAL_ASM_USAGE 387 // Usage: asm source.asm [-o file]
#define S_TERMINAL_CC_USAGE 388 // Usage: cc [-S] source.c [-o file]
#define S_TERMINAL_SOURCE_OPEN 389 // Cannot open source
#define S_TERMINAL_SOURCE_C 390 // Use a .c source
#define S_TERMINAL_SOURCE_ASM 391 // Use an .asm source
#define S_TERMINAL_SOURCE_BIG 392 // Source exceeds 65535 bytes
#define S_TERMINAL_OUTPUT_EXISTS 393 // Output exists/invalid
#define S_TERMINAL_SOURCE_READ 394 // Cannot read source
#define S_TERMINAL_OUTPUT_KEPT 395 // Incomplete output retained:
#define S_TERMINAL_CLOSE_LARGE 396 // Close large document first
#define S_TERMINAL_CLIP_LONG 397 // Clipboard exceeds line limit
#define S_TERMINAL_PASTE_LINE 398 // Paste requires one text line
#define S_TERMINAL_CLIP_UNAVAILABLE 399 // Clipboard unavailable
#define S_TERMINAL_GIT_PATH 400 // /GBCSYS/MODULES/GIT.MOD
#define S_GIT_USAGE 401 // git init|add|status|commit|config|...
#define S_GIT_UNKNOWN 402 // git: unknown command
#define S_GIT_INITIALIZED 403 // Initialized empty repository in
#define S_GIT_REINITIALIZED 404 // Reinitialized repository in
#define S_GIT_INIT_FAILED 405 // git init: can't write the folder
#define S_GIT_NOT_REPOSITORY 406 // Not a git repository
#define S_GIT_KEY 407 // Key must be section.name
#define S_GIT_CONFIG_READ 408 // Can't read .git/config
#define S_GIT_CONFIG_WRITE 409 // Can't write .git/config
#define S_GIT_BAD_OBJECT 410 // Not a valid object name
#define S_GIT_OBJECT_BAD 411 // Damaged object
#define S_GIT_OBJECT_WRITE 412 // Can't write the object
#define S_GIT_AMBIGUOUS 413 // Ambiguous object name
#define S_GIT_COMMIT_USAGE 414 // git commit -m "message" | -F file
#define S_GIT_INDEX_BAD 415 // Index damaged or unsupported
#define S_GIT_INDEX_WRITE 416 // Can't write .git/index
#define S_GIT_OUTSIDE 417 // Path is outside the repository
#define S_GIT_NO_MATCH 418 // Path matches no files
#define S_GIT_TOO_MANY 419 // Too many files or folders
#define S_GIT_HEAD_BAD 420 // HEAD or a branch is damaged
#define S_GIT_NO_BRANCH 421 // HEAD (no branch)
#define S_GIT_NO_COMMITS 422 // No commits yet on
#define S_GIT_IDENTITY 423 // Set user.name and user.email first
#define S_GIT_CLOCK 424 // Set the clock first
#define S_GIT_NOTHING 425 // Nothing to commit
#define S_GIT_EMPTY_MESSAGE 426 // Empty commit message
#define S_GIT_ROOT_COMMIT 427 //  (root-commit)
#define S_GIT_DETACHED 428 // detached HEAD
#define S_GIT_IGNORED 429 // Path is ignored (add -f adds it)
#define S_GIT_MESSAGE_LONG 430 // Commit message too long
#endif
