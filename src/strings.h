/* Generated from data/strings/strings.csv by scripts/strings.py. */
#ifndef FATPAK_STRINGS_H
#define FATPAK_STRINGS_H
// PutStr(dest, id) and Str(id) (src/strings.asm), ModString in modules; S_PART(id, n) is the
// text after its nth {}, up to the next
#define S_PART(id, n) ((id) | ((n) << 12))
#define STR_COUNT 573
#define STR_HASH 0x965Bu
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
#define S_MEDIT_UNDO 56 // UNDO
#define S_MEDIT_REDO 57 // REDO
#define S_MEDIT_DELETE 58 // DELETE
#define S_BEDIT_CUT 59 // CUT
#define S_BEDIT_COPY 60 // COPY
#define S_BEDIT_PASTE 61 // PASTE
#define S_BEDIT_FIND 62 // FIND
#define S_NO 63 // NO
#define S_YES 64 // YES
#define S_LANG_EN 65 // ENGLISH
#define S_LANG_ES 66 // ESPAÑOL
#define S_DISCARD_CHANGES 67 // DISCARD CHANGES?
#define S_DELETE_TITLE 68 // DELETE {}?
#define S_NO_SD_CARD 69 // NO SD CARD
#define S_NO_FAT_VOLUME 70 // NO FAT VOLUME
#define S_SD_ERROR_N 71 // SD ERROR {}
#define S_SD_ERROR 72 // SD ERROR
#define S_DISK_FULL 73 // DISK FULL
#define S_TOO_BIG 74 // TOO BIG
#define S_SAVED 75 // SAVED
#define S_SAVE_NOT_BACKED_UP 76 // SAVE NOT BACKED UP
#define S_NOT_ASM_FILE 77 // NOT AN ASM FILE
#define S_FILE_TOO_BIG 78 // FILE TOO BIG
#define S_TOO_BIG_TO_COPY 79 // TOO BIG TO COPY
#define S_TEXT_FULL 80 // TEXT FULL
#define S_TOO_MANY_EDITS 81 // TOO MANY EDITS: SAVE
#define S_MODULE_MISSING 82 // MODULE MISSING
#define S_MODULE_DAMAGED 83 // MODULE DAMAGED
#define S_MODULE_NEWER_OS 84 // MODULE NEEDS NEW OS
#define S_RESTORE_FAILED 85 // RESTORE FAILED {}:{}
#define S_MODULE_LOAD_FAILED 86 // MODULE LOAD FAILED {}:{}
#define S_NAME_EXISTS 87 // Name already exists
#define S_CANT_PASTE 88 // Can't paste here
#define S_INVALID_NAME 89 // Invalid name/path
#define S_SD_FAILED 90 // SD operation failed
#define S_FOLDER_NOT_EMPTY 91 // Folder isn't empty
#define S_READ_ONLY 92 // File is read only
#define S_FILE_IS_OPEN 93 // File is open
#define S_CLIPBOARD_EMPTY 94 // Clipboard empty
#define S_SELECT_FILE 95 // Select file/folder
#define S_PATH_TOO_LONG 96 // Path is too long
#define S_LANGUAGE_MISSING 97 // Language file missing
#define S_BROWSER_HINT 98 // <A>Open <SELECT>Shell <START>Menu
#define S_INFO_HINT 99 // <A>Open <B>Exit <START>Menu
#define S_LOADING 100 // Loading...
#define S_DELETING 101 // Deleting...
#define S_RESTARTING 102 // Restarting...
#define S_MOVING 103 // Moving...
#define S_COPYING 104 // Copying...
#define S_RENAMING 105 // Renaming...
#define S_READING_INFO 106 // Reading info...
#define S_ASSEMBLING 107 // Assembling...
#define S_COMPILING 108 // Compiling...
#define S_WRITING 109 // Writing...
#define S_SAVING 110 // Saving...
#define S_PREPARING_GAME 111 // Preparing game...
#define S_LOADING_KB 112 // Loading {}/{} KB
#define S_BUILD_PASS1 113 // Pass 1: {}k lines
#define S_BUILD_PASS2 114 // Pass 2: {}%
#define S_BUILD_UNIT 115 // Assembling: {}%
#define S_BUILD_AT_LINE 116 // line {}
#define S_BUILD_LINE 117 // Line {}
#define S_BUILD_DONE 118 // Built {} KB
#define S_C_ERROR 119 // C ERROR {}
#define S_ERR_SYNTAX 120 // SYNTAX ERROR
#define S_ERR_SYMBOL 121 // UNKNOWN SYMBOL
#define S_ERR_DUPLICATE 122 // ALREADY DEFINED
#define S_ERR_RANGE 123 // VALUE TOO BIG
#define S_ERR_JR 124 // JR TOO FAR
#define S_ERR_OPERAND 125 // BAD OPERAND
#define S_ERR_SECTION 126 // NO SECTION
#define S_ERR_FULL 127 // SECTION FULL
#define S_ERR_FORWARD 128 // NOT YET DEFINED
#define S_ERR_UNSUPPORTED 129 // NOT SUPPORTED
#define S_ERR_NAME 130 // NAME TOO LONG
#define S_ERR_DIVIDE 131 // DIVIDE BY ZERO
#define S_ERR_MNEMONIC 132 // BAD INSTRUCTION
#define S_ERR_PHASE 133 // PHASE ERROR
#define S_ERR_STRING 134 // BAD STRING
#define S_ERR_SCOPE 135 // NO GLOBAL LABEL
#define S_ERR_SYMBOLS 136 // TOO MANY SYMBOLS
#define S_ERR_EMPTY 137 // NO CODE
#define S_ERR_BANK 138 // BAD BANK
#define S_ERR_ASSERT 139 // ASSERT FAILED
#define S_ERR_FILE 140 // NO SUCH FILE
#define S_ERR_NESTING 141 // TOO DEEP
#define S_ERR_OVERLAP 142 // SECTIONS OVERLAP
#define S_UNTITLED 143 // Untitled
#define S_SELECTED 144 // {} selected
#define S_LINE_COL 145 // Line {}, Col {}
#define S_SAVE_AS 146 // Save as
#define S_IN_FOLDER 147 // in
#define S_CLOCK_YEAR 148 // Year
#define S_CLOCK_MONTH 149 // Month
#define S_CLOCK_DAY 150 // Day
#define S_CLOCK_HOUR 151 // Hour
#define S_CLOCK_MINUTE 152 // Minute
#define S_CLOCK_SECOND 153 // Second
#define S_CLOCK_HINT 154 // <LR> Edit <A>Set <B>Back
#define S_CLOCK_INVALID 155 // Invalid date or no clock
#define S_HELP_HINT 156 // <UD>Scroll <B>Exit
#define S_THEME_HINT 157 // <A>Edit <LR>Theme
#define S_ON 158 // On
#define S_OFF 159 // Off
#define S_INFO_TYPE 160 // Type:
#define S_INFO_SIZE 161 // Size:
#define S_INFO_CREATED 162 // Created:
#define S_INFO_ACCESSED 163 // Accessed:
#define S_INFO_MODIFIED 164 // Modified:
#define S_INFO_READ 165 // Read:
#define S_INFO_HEADER 166 // Header:
#define S_INFO_WORDS 167 // Words:
#define S_INFO_LINES 168 // Lines:
#define S_INFO_COUNTS 169 // Counts:
#define S_INFO_TITLE 170 // Title:
#define S_INFO_PLATFORM 171 // Platform:
#define S_INFO_SGB 172 // Super GB:
#define S_INFO_MAPPER 173 // Mapper:
#define S_INFO_ROM 174 // ROM:
#define S_INFO_RAM 175 // RAM:
#define S_INFO_REGION 176 // Region:
#define S_INFO_REVISION 177 // Revision:
#define S_INFO_CHECKSUM 178 // Header checksum:
#define S_TYPE_TEXT 179 // Plain Text
#define S_TYPE_MARKDOWN 180 // Markdown
#define S_TYPE_C 181 // C source
#define S_TYPE_ASM 182 // Assembly
#define S_TYPE_FOLDER 183 // Folder
#define S_TYPE_GAME 184 // Game Boy ROM
#define S_TYPE_BINARY 185 // Binary
#define S_SD_ERROR_LOWER 186 // SD error
#define S_TOO_SHORT 187 // Too short
#define S_BINARY_FILE 188 // Binary file
#define S_SKIPPED 189 // Skipped (>32KB)
#define S_GB_ONLY 190 // Game Boy
#define S_INFO_YES 191 // Yes
#define S_INFO_NO 192 // No
#define S_NONE 193 // --
#define S_RAM_MBC2 194 // 512 x 4 bits
#define S_GB_COLOR_ONLY 195 // Color only
#define S_GB_BOTH 196 // GB / Color
#define S_UNKNOWN 197 // Unknown
#define S_JAPAN 198 // Japan
#define S_OVERSEAS 199 // Overseas
#define S_CHECK_OK 200 // OK
#define S_CHECK_BAD 201 // Bad
#define S_MAPPER_TYPE 202 // type
#define S_KB_TITLE 203 // KEYBOARD TEST
#define S_KB_PS2 204 // Found at boot: PS/2
#define S_KB_NONE 205 // Found at boot: none, listening anyway
#define S_KB_CODES 206 // Raw bytes (newest last):
#define S_KB_BACK 207 // <A> Pause  <B> Back
#define S_KB_BYTES 208 // Bytes {}   with errors {}
#define S_KB_KEY 209 // Key {}   modifiers {}
#define S_KB_FINISH 210 // finish
#define S_KB_PARITY 211 // parity
#define S_KB_START 212 // start
#define S_KB_UNUSED3 213 //
#define S_KB_UNUSED4 214 //
#define S_KB_TIMEOUT 215 // timeout
#define S_TILE_N 216 // Tile
#define S_TOOL_WHITE 217 // White
#define S_TOOL_LIGHT 218 // Light grey
#define S_TOOL_DARK 219 // Dark grey
#define S_TOOL_BLACK 220 // Black
#define S_TOOL_PENCIL 221 // Pencil
#define S_TOOL_FILL 222 // Fill
#define S_TOOL_PICKER 223 // Pick a colour
#define S_TOOL_UNDO 224 // Undo
#define S_TOOL_REDO 225 // Redo
#define S_TOOL_FLIP_H 226 // Flip horizontally
#define S_TOOL_FLIP_V 227 // Flip vertically
#define S_TOOL_ROTATE 228 // Rotate clockwise
#define S_TOOL_SHIFT_L 229 // Shift left
#define S_TOOL_SHIFT_R 230 // Shift right
#define S_TOOL_SHIFT_U 231 // Shift up
#define S_TOOL_SHIFT_D 232 // Shift down
#define S_TOOL_COPY 233 // Copy tile
#define S_TOOL_PASTE 234 // Paste tile
#define S_TOOL_PREV 235 // Previous tiles
#define S_TOOL_NEXT 236 // Next tiles
#define S_TOOL_REPLACE 237 // Replace all
#define S_TILE_UNSAVED 238 // Unsaved edits
#define S_INGAME_RESUME 239 // Resume game
#define S_INGAME_SAVE 240 // Save state
#define S_INGAME_LOAD 241 // Load state
#define S_INGAME_RETURN 242 // Return to OS
#define S_INGAME_ERROR 243 // State / SD error
#define S_INGAME_FOOTER 244 // <A> Select  <B> Resume
#define S_MODULE_COPY_FAILED 245 // COPY FAILED {}:{}
#define S_BUILD_LOADING 246 // loading
#define S_BUILD_LINKING 247 // Placing sections
#define S_BUILD_FINISHING 248 // Finishing
#define S_DRIVER_NONE 249 // NONE
#define S_DRIVER_PS2 250 // PS/2 KEYBOARD
#define S_DRIVER_IGKB 251 // iGKBv1
#define S_DRIVER_IGKB2 252 // iGKBv2
#define S_KB_PAUSED 253 // PAUSED (A resumes)
#define S_MAP_READING 254 // Reading map...
#define S_CSV_READING 255 // Reading table...
#define S_CSV_EMPTY 256 // Empty
#define S_ANIM_NONE 257 // No animations
#define S_ANIM_BAD 258 // Can't read this one
#define S_ANIM_FRAME 259 // Frame
#define S_ANIM_FRAMES 260 //  frames
#define S_ANIM_PARTS 261 //  parts
#define S_TMAP_TILES 262 //  tiles
#define S_TMAP_PALETTES 263 //  palettes
#define S_TMAP_NO_SIZE 264 // No size in .asm
#define S_TMAP_TOO_BIG 265 // Over 32x32 tiles
#define S_TMAP_NO_TILES 266 // No .tiles file
#define S_MAP_LARGE 267 // Close the large
#define S_MAP_LARGE2 268 // file to view maps
#define S_MAP_CANT_BUILD 269 // Can't build the
#define S_MAP_ERROR_N 270 // map: error {}
#define S_MAP_WRAPPER 271 // (wrapper)
#define S_MAP_CHUNK 272 // chunk
#define S_MAP_LINE_N 273 // Map line {}:
#define S_MAP_LONG_LINE 274 // line too long
#define S_MAP_TOO_BIG 275 // map too big
#define S_MAP_UNREADABLE 276 // can't read it
#define S_MAP_READ_ONLY 277 // Old map format:
#define S_MAP_READ_ONLY2 278 // can't save it
#define S_MAP_CHANGED 279 // Changed on card:
#define S_MAP_CHANGED2 280 // Revert or Save As
#define S_MAP_SAVING 281 // Saving map...
#define S_MAP_TOOL_SELECT 282 // Select
#define S_MAP_TOOL_TILE 283 // Tile
#define S_MAP_TOOL_TILES 284 // Tile rectangle
#define S_MAP_TOOL_STAMP 285 // Stamp
#define S_MAP_TOOL_STAMPS 286 // Stamp rectangle
#define S_MAP_TOOL_PICK 287 // Pick
#define S_MAP_TOOL_MOVE 288 // Move
#define S_MAP_TOOL_COPY 289 // Duplicate
#define S_MAP_TOOL_COLLIDE 290 // Collision
#define S_MAP_BTN_TILE_PREV 291 // Previous tile
#define S_MAP_BTN_TILE_NEXT 292 // Next tile
#define S_MAP_BTN_STAMP_PREV 293 // Previous stamp
#define S_MAP_BTN_STAMP_NEXT 294 // Next stamp
#define S_MAP_BTN_PALETTE 295 // Palette
#define S_MAP_BTN_DELETE 296 // Delete
#define S_MAP_BTN_EARLIER 297 // Draw earlier
#define S_MAP_BTN_LATER 298 // Draw later
#define S_MAP_BTN_UNDO 299 // Undo
#define S_MAP_BTN_REDO 300 // Redo
#define S_MAP_BTN_COLL_PREV 301 // Collision
#define S_MAP_BTN_COLL_NEXT 302 // Collision
#define S_MAP_BTN_SET_COLL 303 // Set
#define S_MAP_BTN_EXTRA_PREV 304 // Number
#define S_MAP_BTN_EXTRA_NEXT 305 // Number
#define S_MAP_BTN_OVERLAY 306 // Collision overlay
#define S_MAP_BTN_PAGE 307 // More tools
#define S_MAP_BTN_CHUNK 308 // Chunk
#define S_MAP_COLL_NONE 309 // none
#define S_MAP_COLL_SOLID 310 // solid
#define S_MAP_COLL_WATER 311 // water
#define S_MAP_COLL_DOOR 312 // door
#define S_MAP_COLL_TEXT 313 // text
#define S_MAP_COLL_LEDGE 314 // ledge
#define S_MAP_COLL_GRASS 315 // grass
#define S_MAP_COLL_SCRIPT 316 // script
#define S_MAP_COLL_TEAM 317 // team
#define S_MAP_COLL_ITEM 318 // item
#define S_MAP_NO_SELECTION 319 // Select one first (A)
#define S_MAP_OTHER_CHUNK 320 // Not in this chunk
#define S_MAP_READ_ONLY_CHUNK 321 // Chunk is read only
#define S_MAP_UNDO_FULL 322 // Undo full: Save first
#define S_MAP_NOTHING 323 // Nothing to do
#define S_MAP_NO_ROOM 324 // Past the chunk's side
#define S_MAP_TOO_MANY 325 // Map is full
#define S_MAP_CHUNK_TILE 326 // Tile
#define S_MAP_CHUNK_PALETTE 327 // Palette
#define S_MAP_CHUNK_NORTH 328 // N
#define S_MAP_CHUNK_EAST 329 // E
#define S_MAP_CHUNK_SOUTH 330 // S
#define S_MAP_CHUNK_WEST 331 // W
#define S_MAP_CHUNK_NEW 332 // New chunk
#define S_MAP_CHUNK_BACK_Q 333 // Link back:
#define S_MAP_CHUNK_BACK 334 // LINK BACK
#define S_MAP_CHUNK_ONE_WAY 335 // ONE WAY
#define S_MAP_CHUNK_DOORS 336 // Doors
#define S_MAP_DOOR_DOOR 337 // Door
#define S_MAP_DOOR_MAP 338 // Map
#define S_MAP_DOOR_CHUNK 339 // Chunk
#define S_MAP_DOOR_X 340 // X
#define S_MAP_DOOR_Y 341 // Y
#define S_MAP_DOOR_FACING 342 // Facing
#define S_MAP_DOOR_NEW 343 // New door
#define S_MAP_DOOR_LEFT 344 // left
#define S_MAP_DOOR_RIGHT 345 // right
#define S_MAP_DOOR_UP 346 // up
#define S_MAP_DOOR_DOWN 347 // down
#define S_CC_PASS 348 // Compiling {}/3
#define S_MODULE_CRASHED 349 // CRASH LOGGED {}:{}
#define S_HIDDEN_HIDE 350 // HIDE
#define S_HIDDEN_SHOW 351 // SHOW
#define S_SORT_NONE 352 // NONE
#define S_SORT_NAME 353 // NAME
#define S_SORT_TYPE 354 // TYPE
#define S_SORT_CREATED 355 // CREATED
#define S_SORT_ACCESSED 356 // ACCESSED
#define S_SORT_MODIFIED 357 // MODIFIED
#define S_THEME_HEADER 358 // Theme: {}
#define S_THEME_E_TEXT 359 // Text
#define S_THEME_E_BOLD 360 // Bold
#define S_THEME_E_ITALIC 361 // Italic
#define S_THEME_E_BOLD_ITALIC 362 // Bold italic
#define S_THEME_E_MARK 363 // # * _ ` markers
#define S_THEME_E_CODE 364 // `code`
#define S_THEME_E_HEAD 365 // # Headings
#define S_THEME_E_HEAD_BOLD 366 // ##### Headings 5 and 6
#define S_THEME_E_COMMENT 367 // // comments
#define S_THEME_E_KEYWORD 368 // keywords
#define S_THEME_E_TYPE 369 // types
#define S_THEME_E_STRING 370 // "strings"
#define S_THEME_E_NUMBER 371 // 123456789
#define S_THEME_E_PREPROC 372 // #directives
#define S_THEME_E_LABEL 373 // labels:
#define S_THEME_E_BARS 374 // Header and footer
#define S_THEME_E_THEME 375 // Theme
#define S_THEME_E_PALETTE 376 // Palette {}
#define S_THEME_P_PALETTE 377 // PALETTE {}
#define S_THEME_P_INK 378 // INK: COLOR {}
#define S_THEME_P_BOLD 379 // BOLD: {}
#define S_THEME_P_ITALIC 380 // ITALIC: {}
#define S_THEME_P_FONT 381 // FONT: {}
#define S_THEME_V_TEXT 382 // TEXT
#define S_THEME_V_CODE 383 // CODE
#define S_THEME_P_COLOR 384 // {}  R{}  G{}  B{}
#define S_THEME_BOX_HINT 385 // <LR>Change <B>Done
#define S_THEME_COLOR_HINT 386 // <LR>Change <A>Next <B>Done
#define S_THEME_KEEP 387 // KEEP EDITING
#define S_THEME_DISCARD 388 // DISCARD EDITS
#define S_THEME_HELP 389 // <UD>Pick <A>Edit
#define S_THEME_HELP_CHANGE 390 // <LR>Change a value
#define S_THEME_HELP_NEXT 391 // <A>Next colour
#define S_THEME_HELP_DONE 392 // <B>Close the box
#define S_THEME_UNREADABLE 393 // Can't read the theme
#define S_THEME_NAME_LONG 394 // Up to 12 characters
#define S_FIND_HINT 395 // Find...
#define S_REPLACE_HINT 396 // Replace...
#define S_REPLACE_ALL_HINT 397 // Replace All
#define S_FIND_FOOTER 398 // <SELECT>Keyboard <START>Submit
#define S_FIND_KEYS_FOOTER 399 // <ESC>Exit ↵Find ≡Menu
#define S_MATCHES 400 // {} of {} matches
#define S_NOT_FOUND 401 // No matches
#define S_REPLACED_N 402 // {} replaced
#define S_REPLACED_LEFT 403 // {} replaced, {} left
#define S_FMENU_FIND 404 // FIND
#define S_FMENU_REPLACE 405 // REPLACE
#define S_REPLACE_ALL 406 // REPLACE ALL
#define S_REPLACE_CANCEL 407 // CANCEL
#define S_SEARCH_DIRECTORY 408 // DIRECTORY
#define S_SEARCH_RECURSIVE 409 // RECURSIVE
#define S_SEARCH_ALL_FILES 410 // ALL FILES
#define S_SEARCH_CANCEL 411 // CANCEL
#define S_SEARCHING 412 // Searching... {}
#define S_SEARCH_FOUND 413 // {} found
#define S_SEARCH_PATH 414 // /GBCSYS/MODULES/SEARCH.MOD
#define S_FIND_PATH 415 // /GBCSYS/MODULES/FIND.MOD
#define S_BROWSER_PATH 416 // /GBCSYS/MODULES/BROWSER.MOD
#define S_NAME_PATH 417 // /GBCSYS/MODULES/NAME.MOD
#define S_TERMINAL_PATH 418 // /GBCSYS/MODULES/TERMINAL.MOD
#define S_MAPEDIT_PATH 419 // /GBCSYS/MODULES/MAPEDIT.MOD
#define S_MAPTOOL_PATH 420 // /GBCSYS/MODULES/MAPTOOL.MOD
#define S_MAPCHUNK_PATH 421 // /GBCSYS/MODULES/MAPCHUNK.MOD
#define S_MAPDOOR_PATH 422 // /GBCSYS/MODULES/MAPDOOR.MOD
#define S_PNGVIEW_PATH 423 // /GBCSYS/MODULES/PNGVIEW.MOD
#define S_PNGEDIT_PATH 424 // /GBCSYS/MODULES/PNGEDIT.MOD
#define S_PNGTOOL_PATH 425 // /GBCSYS/MODULES/PNGTOOL.MOD
#define S_PNGLOAD_PATH 426 // /GBCSYS/MODULES/PNGLOAD.MOD
#define S_PNGSAVE_PATH 427 // /GBCSYS/MODULES/PNGSAVE.MOD
#define S_PNGEXP_PATH 428 // /GBCSYS/MODULES/PNGEXP.MOD
#define S_PNGDO_PATH 429 // /GBCSYS/MODULES/PNGDO.MOD
#define S_PNGSGB_PATH 430 // /GBCSYS/MODULES/PNGSGB.MOD
#define S_GIFSAVE_PATH 431 // /GBCSYS/MODULES/GIFSAVE.MOD
#define S_GIFPLAY_PATH 432 // /GBCSYS/MODULES/GIFPLAY.MOD
#define S_TERMINAL_FOOTER 433 // <SELECT>Keyboard <START>Menu
#define S_TERMINAL_KEYS_FOOTER 434 // ↵Run ≡Menu
#define S_TERMINAL_HELP_COMMANDS 435 // help pwd cd ls [-al] stat echo
#define S_TERMINAL_HELP_MORE 436 // cat more head hexdump cp [-r] mv rm
#define S_TERMINAL_HELP_WRITES 437 // touch mkdir rmdir clear history
#define S_TERMINAL_HELP_SCRIPTS 438 // modules source; $? last result
#define S_TERMINAL_HELP_MOVE 439 // Left/Right: move cursor
#define S_TERMINAL_HELP_SELECT 440 // Shift+arrows: select
#define S_TERMINAL_HELP_PAD 441 // Hold A + D-pad: select
#define S_TERMINAL_HELP_ALL 442 // Ctrl+A: select all
#define S_TERMINAL_HELP_COPY 443 // Ctrl+X/C/V: cut/copy/paste
#define S_TERMINAL_HELP_HISTORY 444 // Up/Down: history
#define S_TERMINAL_HELP_OSK 445 // Tab/Edit: complete; Select: OSK
#define S_TERMINAL_HELP_MENU 446 // Start: menu; Close: browser
#define S_TERMINAL_READ_PATH 447 // /GBCSYS/MODULES/TERMREAD.MOD
#define S_TERMINAL_MORE 448 // -- more --
#define S_TERMINAL_PAGE_HINT 449 // <A>More <B>Cancel <START>Menu
#define S_TERMINAL_FILE_ERROR 450 // Cannot open path
#define S_TERMINAL_READ_ERROR 451 // File read failed
#define S_TERMINAL_DIRECTORY_ERROR 452 // Cannot read directory
#define S_TERMINAL_ENTRY_ERROR 453 // Cannot read entry
#define S_TERMINAL_EMPTY 454 // (empty)
#define S_TERMINAL_FILE 455 // File
#define S_TERMINAL_DIRECTORY 456 // Directory
#define S_TERMINAL_SIZE 457 // Bytes:
#define S_TERMINAL_MODIFIED 458 // Modified:
#define S_TERMINAL_PATH_REQUIRED 459 // A path is required
#define S_TERMINAL_EDIT_PATH 460 // /GBCSYS/MODULES/TERMEDIT.MOD
#define S_TERMINAL_COMPLETE 461 // COMPLETE
#define S_TERMINAL_NO_MATCH 462 // No matching completion
#define S_TERMINAL_COMPLETE_LONG 463 // Completion exceeds line limit
#define S_TERMINAL_COMPLETE_POSITION 464 // Complete at end without selection
#define S_TERMINAL_COMPLETE_SYNTAX 465 // Cannot complete this syntax
#define S_TERMINAL_NO_MODULES 466 // No registered modules found
#define S_TERMINAL_SHELL_PATH 467 // /GBCSYS/MODULES/TERMCMD.MOD
#define S_TERMINAL_WRITE_HOST 468 // Host lacks write support
#define S_TERMINAL_DIRECTORY_BUSY 469 // Directory is in use
#define S_TERMINAL_NOT_DIRECTORY 470 // Not a directory
#define S_TERMINAL_WRITE_ERROR 471 // Directory operation failed
#define S_TERMINAL_WRITE_PATH 472 // Use exact directory entry names
#define S_TERMINAL_COPY_DIRECTORY 473 // Use cp -r for a folder
#define S_TERMINAL_COPY_INSIDE 474 // Cannot copy into itself
#define S_TERMINAL_COPY_ERROR 475 // File copy failed
#define S_TERMINAL_REMOVE_DIRECTORY 476 // rm accepts files only
#define S_TERMINAL_FILE_BUSY 477 // File or directory is in use
#define S_TERMINAL_MOVE_INSIDE 478 // Cannot move into itself
#define S_TERMINAL_MOVE_ERROR 479 // File move failed
#define S_TERMINAL_REMOVE_ERROR 480 // File removal failed
#define S_TERMINAL_REMOVE_HELP 481 // rm [--] file: permanent delete
#define S_TERMINAL_TOUCH_DIRECTORY 482 // touch accepts files only
#define S_TERMINAL_TOUCH_ERROR 483 // File touch failed
#define S_TERMINAL_TOOL_PATH 484 // /GBCSYS/MODULES/TERMTOOL.MOD
#define S_TERMINAL_TOOL_DIRECTORY 485 // A file is required
#define S_TERMINAL_TOOL_APPLICATION 486 // Use a .gb or .gbc application
#define S_TERMINAL_HELP_TOOLS 487 // edit open run find grep build asm cc
#define S_TERMINAL_STORAGE_ERROR 488 // Terminal storage error
#define S_TERMINAL_HELP_REDIRECT 489 // > file, >> append, 2> errors; && ||
#define S_TERMINAL_REDIRECT_UNSUPPORTED 490 // This command can't redirect
#define S_TERMINAL_SEQUENCE_SYNTAX 491 // Missing command near ; && ||
#define S_TERMINAL_SCRIPT_NESTED 492 // A script can't run source
#define S_TERMINAL_SCRIPT_LONG 493 // Script line {} is too long
#define S_TERMINAL_STOPPED 494 // Stopped
#define S_TERMINAL_SYNTAX 495 // Syntax: command [word]
#define S_TERMINAL_UNKNOWN 496 // Unknown command. Try help.
#define S_TERMINAL_UNEXPECTED 497 // Unexpected argument
#define S_TERMINAL_BAD_PATH 498 // Invalid/long path
#define S_TERMINAL_USE_PROJECT 499 // Use project.gbp
#define S_TERMINAL_REDIRECT_IO 500 // Redirection I/O error
#define S_TERMINAL_REDIRECT_PATH 501 // Invalid/busy output path
#define S_TERMINAL_RECOVERY_KEPT 502 // Recovery files retained:
#define S_TERMINAL_REDIRECT_FAILED 503 // Redirection failed
#define S_TERMINAL_ASM_USAGE 504 // Usage: asm source.asm [-o file]
#define S_TERMINAL_CC_USAGE 505 // Usage: cc [-S] source.c [-o file]
#define S_TERMINAL_SOURCE_OPEN 506 // Cannot open source
#define S_TERMINAL_SOURCE_C 507 // Use a .c source
#define S_TERMINAL_SOURCE_ASM 508 // Use an .asm source
#define S_TERMINAL_SOURCE_BIG 509 // Source exceeds 65535 bytes
#define S_TERMINAL_OUTPUT_EXISTS 510 // Output exists/invalid
#define S_TERMINAL_SOURCE_READ 511 // Cannot read source
#define S_TERMINAL_OUTPUT_KEPT 512 // Incomplete output retained:
#define S_TERMINAL_CLOSE_LARGE 513 // Close large document first
#define S_TERMINAL_CLIP_LONG 514 // Clipboard exceeds line limit
#define S_TERMINAL_PASTE_LINE 515 // Paste requires one text line
#define S_TERMINAL_CLIP_UNAVAILABLE 516 // Clipboard unavailable
#define S_TERMINAL_GIT_PATH 517 // /GBCSYS/MODULES/GIT.MOD
#define S_GIT_USAGE 518 // git init|add|status|commit|config|...
#define S_GIT_UNKNOWN 519 // git: unknown command
#define S_GIT_INITIALIZED 520 // Initialized empty repository in
#define S_GIT_REINITIALIZED 521 // Reinitialized repository in
#define S_GIT_INIT_FAILED 522 // git init: can't write the folder
#define S_GIT_NOT_REPOSITORY 523 // Not a git repository
#define S_GIT_KEY 524 // Key must be section.name
#define S_GIT_CONFIG_READ 525 // Can't read .git/config
#define S_GIT_CONFIG_WRITE 526 // Can't write .git/config
#define S_GIT_BAD_OBJECT 527 // Not a valid object name
#define S_GIT_OBJECT_BAD 528 // Damaged object
#define S_GIT_OBJECT_WRITE 529 // Can't write the object
#define S_GIT_AMBIGUOUS 530 // Ambiguous object name
#define S_GIT_COMMIT_USAGE 531 // git commit -m "message" | -F file
#define S_GIT_INDEX_BAD 532 // Index damaged or unsupported
#define S_GIT_INDEX_WRITE 533 // Can't write .git/index
#define S_GIT_OUTSIDE 534 // Path is outside the repository
#define S_GIT_NO_MATCH 535 // Path matches no files
#define S_GIT_TOO_MANY 536 // Too many files or folders
#define S_GIT_HEAD_BAD 537 // HEAD or a branch is damaged
#define S_GIT_NO_BRANCH 538 // HEAD (no branch)
#define S_GIT_NO_COMMITS 539 // No commits yet on
#define S_GIT_IDENTITY 540 // Set user.name and user.email first
#define S_GIT_CLOCK 541 // Set the clock first
#define S_GIT_NOTHING 542 // Nothing to commit
#define S_GIT_EMPTY_MESSAGE 543 // Empty commit message
#define S_GIT_ROOT_COMMIT 544 //  (root-commit)
#define S_GIT_DETACHED 545 // detached HEAD
#define S_GIT_IGNORED 546 // Path is ignored (add -f adds it)
#define S_GIT_MESSAGE_LONG 547 // Commit message too long
#define S_PNG_READING 548 // Reading image...
#define S_PNG_UNREADABLE 549 // Can't read the PNG
#define S_PNG_UNSUPPORTED 550 // Unsupported PNG
#define S_PNG_TOO_BIG 551 // PNG too big
#define S_PNG_NOT_CELLS 552 // Not in 8x8 cells
#define S_PNG_MANY_TILES 553 // Over 256 tiles
#define S_PNG_SAVING 554 // Saving image...
#define S_PNG_REBUILDING 555 // Rebuilding...
#define S_PNG_REBUILT 556 // REBUILT
#define S_PNG_NOT_IMG 557 // Not under img/
#define S_PNG_FOLDER_SET 558 // Rebuild it on a PC
#define S_PNG_STAMP 559 // Stamp the copied cell
#define S_PNG_FILL_CELLS 560 // Fill matching cells
#define S_PNG_COPY_CELL 561 // Copy a cell
#define S_PNG_ZOOM 562 // Pixels or cells
#define S_PNG_NEXT_PALETTE 563 // Next palette
#define S_PNG_NO_CELL 564 // Copy a cell first
#define S_PNG_FILL_BIG 565 // Fill too big
#define S_PNG_FULL_SCREEN 566 // Not in full screen
#define S_PNG_CELLS 567 // tiles
#define S_PNG_LARGE 568 // Large file is open
#define S_PNG_PLAY 569 // Play
#define S_PNG_PLAYING 570 // Playing
#define S_PNG_PAUSED 571 // Paused
#define S_PNG_STILL 572 // Not animated
#endif
