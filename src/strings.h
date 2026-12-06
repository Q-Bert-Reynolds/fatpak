/* Generated from data/strings/strings.csv by scripts/strings.py. */
#ifndef FATPAK_STRINGS_H
#define FATPAK_STRINGS_H
// PutStr(dest, id) and Str(id) (src/strings.asm), ModString in modules; S_PART(id, n) is the
// text after its nth {}, up to the next
#define S_PART(id, n) ((id) | ((n) << 12))
#define STR_COUNT 309
#define STR_HASH 0x696Du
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
#define S_SUB_KEYBOARD 30 // KEYBOARD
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
#define S_BROWSER_HINT 92 // <A>Open <SELECT>Info <START>Menu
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
#define S_DRIVER_IGKB 223 // iGKB USB
#define S_KB_PAUSED 224 // PAUSED (A resumes)
#define S_MAP_READING 225 // Reading map...
#define S_CSV_READING 226 // Reading table...
#define S_CSV_EMPTY 227 // Empty
#define S_ANIM_NONE 228 // No animations
#define S_ANIM_BAD 229 // Can't read this one
#define S_ANIM_FRAME 230 // Frame
#define S_ANIM_FRAMES 231 //  frames
#define S_ANIM_PARTS 232 //  parts
#define S_MAP_LARGE 233 // Close the large
#define S_MAP_LARGE2 234 // file to view maps
#define S_MAP_CANT_BUILD 235 // Can't build the
#define S_MAP_ERROR_N 236 // map: error {}
#define S_MAP_WRAPPER 237 // (wrapper)
#define S_MAP_CHUNK 238 // chunk
#define S_CC_PASS 239 // Compiling {}/3
#define S_MODULE_CRASHED 240 // CRASH LOGGED {}:{}
#define S_HIDDEN_HIDE 241 // HIDE
#define S_HIDDEN_SHOW 242 // SHOW
#define S_SORT_NONE 243 // NONE
#define S_SORT_NAME 244 // NAME
#define S_SORT_TYPE 245 // TYPE
#define S_SORT_CREATED 246 // CREATED
#define S_SORT_ACCESSED 247 // ACCESSED
#define S_SORT_MODIFIED 248 // MODIFIED
#define S_THEME_HEADER 249 // Theme: {}
#define S_THEME_E_TEXT 250 // Text
#define S_THEME_E_BOLD 251 // Bold
#define S_THEME_E_ITALIC 252 // Italic
#define S_THEME_E_BOLD_ITALIC 253 // Bold italic
#define S_THEME_E_MARK 254 // # * _ ` markers
#define S_THEME_E_CODE 255 // `code`
#define S_THEME_E_HEAD 256 // # Headings
#define S_THEME_E_HEAD_BOLD 257 // ##### Headings 5 and 6
#define S_THEME_E_COMMENT 258 // // comments
#define S_THEME_E_KEYWORD 259 // keywords
#define S_THEME_E_TYPE 260 // types
#define S_THEME_E_STRING 261 // "strings"
#define S_THEME_E_NUMBER 262 // 123456789
#define S_THEME_E_PREPROC 263 // #directives
#define S_THEME_E_LABEL 264 // labels:
#define S_THEME_E_BARS 265 // Header and footer
#define S_THEME_E_THEME 266 // Theme
#define S_THEME_E_PALETTE 267 // Palette {}
#define S_THEME_P_PALETTE 268 // PALETTE {}
#define S_THEME_P_INK 269 // INK: COLOR {}
#define S_THEME_P_BOLD 270 // BOLD: {}
#define S_THEME_P_ITALIC 271 // ITALIC: {}
#define S_THEME_P_FONT 272 // FONT: {}
#define S_THEME_V_TEXT 273 // TEXT
#define S_THEME_V_CODE 274 // CODE
#define S_THEME_P_COLOR 275 // {}  R{}  G{}  B{}
#define S_THEME_BOX_HINT 276 // <LR>Change <B>Done
#define S_THEME_COLOR_HINT 277 // <LR>Change <A>Next <B>Done
#define S_THEME_KEEP 278 // KEEP EDITING
#define S_THEME_DISCARD 279 // DISCARD EDITS
#define S_THEME_HELP 280 // <UD>Pick <A>Edit
#define S_THEME_HELP_CHANGE 281 // <LR>Change a value
#define S_THEME_HELP_NEXT 282 // <A>Next colour
#define S_THEME_HELP_DONE 283 // <B>Close the box
#define S_THEME_UNREADABLE 284 // Can't read the theme
#define S_THEME_NAME_LONG 285 // Up to 12 characters
#define S_FIND_HINT 286 // Find...
#define S_REPLACE_HINT 287 // Replace...
#define S_REPLACE_ALL_HINT 288 // Replace All
#define S_FIND_FOOTER 289 // <SELECT>Keyboard <START>Submit
#define S_FIND_KEYS_FOOTER 290 // <ESC>Exit ↵Find ≡Menu
#define S_MATCHES 291 // {} of {} matches
#define S_NOT_FOUND 292 // No matches
#define S_REPLACED_N 293 // {} replaced
#define S_REPLACED_LEFT 294 // {} replaced, {} left
#define S_FMENU_FIND 295 // FIND
#define S_FMENU_REPLACE 296 // REPLACE
#define S_REPLACE_ALL 297 // REPLACE ALL
#define S_REPLACE_CANCEL 298 // CANCEL
#define S_SEARCH_DIRECTORY 299 // DIRECTORY
#define S_SEARCH_RECURSIVE 300 // RECURSIVE
#define S_SEARCH_ALL_FILES 301 // ALL FILES
#define S_SEARCH_CANCEL 302 // CANCEL
#define S_SEARCHING 303 // Searching... {}
#define S_SEARCH_FOUND 304 // {} found
#define S_SEARCH_PATH 305 // /GBCSYS/MODULES/SEARCH.MOD
#define S_FIND_PATH 306 // /GBCSYS/MODULES/FIND.MOD
#define S_BROWSER_PATH 307 // /GBCSYS/MODULES/BROWSER.MOD
#define S_NAME_PATH 308 // /GBCSYS/MODULES/NAME.MOD
#endif
