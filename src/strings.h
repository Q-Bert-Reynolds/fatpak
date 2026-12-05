/* Generated from data/strings/strings.csv by scripts/strings.py. */
#ifndef FATPAK_STRINGS_H
#define FATPAK_STRINGS_H
// PutStr(dest, id) and Str(id) (src/strings.asm), ModString in modules; S_PART(id, n) is the
// text after its nth {}, up to the next
#define S_PART(id, n) ((id) | ((n) << 12))
#define STR_COUNT 301
#define STR_HASH 0x28D6u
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
#define S_FONT_STANDARD 44 // STANDARD
#define S_FONT_TILES 45 // 8X8 TILES
#define S_RES_160 46 // 160x144
#define S_RES_256 47 // 256x224
#define S_RES_512 48 // 512x448
#define S_VFILE_REBUILD 49 // REBUILD
#define S_VFILE_OPEN_AS 50 // OPEN AS
#define S_VFILE_INFO 51 // INFO
#define S_BEDIT_CUT 52 // CUT
#define S_BEDIT_COPY 53 // COPY
#define S_BEDIT_PASTE 54 // PASTE
#define S_BEDIT_FIND 55 // FIND
#define S_NO 56 // NO
#define S_YES 57 // YES
#define S_LANG_EN 58 // ENGLISH
#define S_LANG_ES 59 // ESPAÑOL
#define S_DISCARD_CHANGES 60 // DISCARD CHANGES?
#define S_DELETE_TITLE 61 // DELETE {}?
#define S_NO_SD_CARD 62 // NO SD CARD
#define S_NO_FAT_VOLUME 63 // NO FAT VOLUME
#define S_SD_ERROR_N 64 // SD ERROR {}
#define S_SD_ERROR 65 // SD ERROR
#define S_DISK_FULL 66 // DISK FULL
#define S_TOO_BIG 67 // TOO BIG
#define S_SAVED 68 // SAVED
#define S_SAVE_NOT_BACKED_UP 69 // SAVE NOT BACKED UP
#define S_NOT_ASM_FILE 70 // NOT AN ASM FILE
#define S_FILE_TOO_BIG 71 // FILE TOO BIG
#define S_TOO_BIG_TO_COPY 72 // TOO BIG TO COPY
#define S_TEXT_FULL 73 // TEXT FULL
#define S_TOO_MANY_EDITS 74 // TOO MANY EDITS: SAVE
#define S_MODULE_MISSING 75 // MODULE MISSING
#define S_MODULE_DAMAGED 76 // MODULE DAMAGED
#define S_MODULE_NEWER_OS 77 // MODULE NEEDS NEW OS
#define S_RESTORE_FAILED 78 // RESTORE FAILED {}:{}
#define S_MODULE_LOAD_FAILED 79 // MODULE LOAD FAILED {}:{}
#define S_NAME_EXISTS 80 // Name already exists
#define S_CANT_PASTE 81 // Can't paste here
#define S_INVALID_NAME 82 // Invalid name/path
#define S_SD_FAILED 83 // SD operation failed
#define S_FOLDER_NOT_EMPTY 84 // Folder isn't empty
#define S_READ_ONLY 85 // File is read only
#define S_FILE_IS_OPEN 86 // File is open
#define S_CLIPBOARD_EMPTY 87 // Clipboard empty
#define S_SELECT_FILE 88 // Select file/folder
#define S_PATH_TOO_LONG 89 // Path is too long
#define S_LANGUAGE_MISSING 90 // Language file missing
#define S_BROWSER_HINT 91 // <A>Open <SELECT>Info <START>Menu
#define S_INFO_HINT 92 // <A>Open <B>Exit <START>Menu
#define S_LOADING 93 // Loading...
#define S_DELETING 94 // Deleting...
#define S_RESTARTING 95 // Restarting...
#define S_MOVING 96 // Moving...
#define S_COPYING 97 // Copying...
#define S_RENAMING 98 // Renaming...
#define S_READING_INFO 99 // Reading info...
#define S_ASSEMBLING 100 // Assembling...
#define S_COMPILING 101 // Compiling...
#define S_WRITING 102 // Writing...
#define S_SAVING 103 // Saving...
#define S_PREPARING_GAME 104 // Preparing game...
#define S_LOADING_KB 105 // Loading {}/{} KB
#define S_BUILD_PASS1 106 // Pass 1: {}k lines
#define S_BUILD_PASS2 107 // Pass 2: {}%
#define S_BUILD_UNIT 108 // Assembling: {}%
#define S_BUILD_AT_LINE 109 // line {}
#define S_BUILD_LINE 110 // Line {}
#define S_BUILD_DONE 111 // Built {} KB
#define S_C_ERROR 112 // C ERROR {}
#define S_ERR_SYNTAX 113 // SYNTAX ERROR
#define S_ERR_SYMBOL 114 // UNKNOWN SYMBOL
#define S_ERR_DUPLICATE 115 // ALREADY DEFINED
#define S_ERR_RANGE 116 // VALUE TOO BIG
#define S_ERR_JR 117 // JR TOO FAR
#define S_ERR_OPERAND 118 // BAD OPERAND
#define S_ERR_SECTION 119 // NO SECTION
#define S_ERR_FULL 120 // SECTION FULL
#define S_ERR_FORWARD 121 // NOT YET DEFINED
#define S_ERR_UNSUPPORTED 122 // NOT SUPPORTED
#define S_ERR_NAME 123 // NAME TOO LONG
#define S_ERR_DIVIDE 124 // DIVIDE BY ZERO
#define S_ERR_MNEMONIC 125 // BAD INSTRUCTION
#define S_ERR_PHASE 126 // PHASE ERROR
#define S_ERR_STRING 127 // BAD STRING
#define S_ERR_SCOPE 128 // NO GLOBAL LABEL
#define S_ERR_SYMBOLS 129 // TOO MANY SYMBOLS
#define S_ERR_EMPTY 130 // NO CODE
#define S_ERR_BANK 131 // BAD BANK
#define S_ERR_ASSERT 132 // ASSERT FAILED
#define S_ERR_FILE 133 // NO SUCH FILE
#define S_ERR_NESTING 134 // TOO DEEP
#define S_ERR_OVERLAP 135 // SECTIONS OVERLAP
#define S_UNTITLED 136 // Untitled
#define S_SELECTED 137 // {} selected
#define S_LINE_COL 138 // Line {}, Col {}
#define S_SAVE_AS 139 // Save as
#define S_IN_FOLDER 140 // in
#define S_CLOCK_YEAR 141 // Year
#define S_CLOCK_MONTH 142 // Month
#define S_CLOCK_DAY 143 // Day
#define S_CLOCK_HOUR 144 // Hour
#define S_CLOCK_MINUTE 145 // Minute
#define S_CLOCK_SECOND 146 // Second
#define S_CLOCK_HINT 147 // <LR> Edit <A>Set <B>Back
#define S_CLOCK_INVALID 148 // Invalid date or no clock
#define S_HELP_HINT 149 // <UD>Scroll <B>Exit
#define S_THEME_HINT 150 // <A>Edit <LR>Theme
#define S_ON 151 // On
#define S_OFF 152 // Off
#define S_INFO_TYPE 153 // Type:
#define S_INFO_SIZE 154 // Size:
#define S_INFO_CREATED 155 // Created:
#define S_INFO_ACCESSED 156 // Accessed:
#define S_INFO_MODIFIED 157 // Modified:
#define S_INFO_READ 158 // Read:
#define S_INFO_HEADER 159 // Header:
#define S_INFO_WORDS 160 // Words:
#define S_INFO_LINES 161 // Lines:
#define S_INFO_COUNTS 162 // Counts:
#define S_INFO_TITLE 163 // Title:
#define S_INFO_PLATFORM 164 // Platform:
#define S_INFO_SGB 165 // Super GB:
#define S_INFO_MAPPER 166 // Mapper:
#define S_INFO_ROM 167 // ROM:
#define S_INFO_RAM 168 // RAM:
#define S_INFO_REGION 169 // Region:
#define S_INFO_REVISION 170 // Revision:
#define S_INFO_CHECKSUM 171 // Header checksum:
#define S_TYPE_TEXT 172 // Plain Text
#define S_TYPE_MARKDOWN 173 // Markdown
#define S_TYPE_C 174 // C source
#define S_TYPE_ASM 175 // Assembly
#define S_TYPE_FOLDER 176 // Folder
#define S_TYPE_GAME 177 // Game Boy ROM
#define S_TYPE_BINARY 178 // Binary
#define S_SD_ERROR_LOWER 179 // SD error
#define S_TOO_SHORT 180 // Too short
#define S_BINARY_FILE 181 // Binary file
#define S_SKIPPED 182 // Skipped (>32KB)
#define S_GB_ONLY 183 // Game Boy
#define S_INFO_YES 184 // Yes
#define S_INFO_NO 185 // No
#define S_NONE 186 // --
#define S_RAM_MBC2 187 // 512 x 4 bits
#define S_GB_COLOR_ONLY 188 // Color only
#define S_GB_BOTH 189 // GB / Color
#define S_UNKNOWN 190 // Unknown
#define S_JAPAN 191 // Japan
#define S_OVERSEAS 192 // Overseas
#define S_CHECK_OK 193 // OK
#define S_CHECK_BAD 194 // Bad
#define S_MAPPER_TYPE 195 // type
#define S_KB_TITLE 196 // KEYBOARD TEST
#define S_KB_PS2 197 // Found at boot: PS/2
#define S_KB_NONE 198 // Found at boot: none, listening anyway
#define S_KB_CODES 199 // Raw bytes (newest last):
#define S_KB_BACK 200 // <A> Pause  <B> Back
#define S_KB_BYTES 201 // Bytes {}   with errors {}
#define S_KB_KEY 202 // Key {}   modifiers {}
#define S_KB_FINISH 203 // finish
#define S_KB_PARITY 204 // parity
#define S_KB_START 205 // start
#define S_KB_UNUSED3 206 //
#define S_KB_UNUSED4 207 //
#define S_KB_TIMEOUT 208 // timeout
#define S_TILE_N 209 // Tile
#define S_INGAME_RESUME 210 // Resume game
#define S_INGAME_SAVE 211 // Save state
#define S_INGAME_LOAD 212 // Load state
#define S_INGAME_RETURN 213 // Return to OS
#define S_INGAME_ERROR 214 // State / SD error
#define S_INGAME_FOOTER 215 // <A> Select  <B> Resume
#define S_MODULE_COPY_FAILED 216 // COPY FAILED {}:{}
#define S_BUILD_LOADING 217 // loading
#define S_BUILD_LINKING 218 // Placing sections
#define S_BUILD_FINISHING 219 // Finishing
#define S_DRIVER_NONE 220 // NONE
#define S_DRIVER_PS2 221 // PS/2 KEYBOARD
#define S_DRIVER_IGKB 222 // iGKB USB
#define S_KB_PAUSED 223 // PAUSED (A resumes)
#define S_MAP_READING 224 // Reading map...
#define S_MAP_LARGE 225 // Close the large
#define S_MAP_LARGE2 226 // file to view maps
#define S_MAP_CANT_BUILD 227 // Can't build the
#define S_MAP_ERROR_N 228 // map: error {}
#define S_MAP_WRAPPER 229 // (wrapper)
#define S_MAP_CHUNK 230 // chunk
#define S_CC_PASS 231 // Compiling {}/3
#define S_MODULE_CRASHED 232 // CRASH LOGGED {}:{}
#define S_HIDDEN_HIDE 233 // HIDE
#define S_HIDDEN_SHOW 234 // SHOW
#define S_SORT_NONE 235 // NONE
#define S_SORT_NAME 236 // NAME
#define S_SORT_TYPE 237 // TYPE
#define S_SORT_CREATED 238 // CREATED
#define S_SORT_ACCESSED 239 // ACCESSED
#define S_SORT_MODIFIED 240 // MODIFIED
#define S_THEME_HEADER 241 // Theme: {}
#define S_THEME_E_TEXT 242 // Text
#define S_THEME_E_BOLD 243 // Bold
#define S_THEME_E_ITALIC 244 // Italic
#define S_THEME_E_BOLD_ITALIC 245 // Bold italic
#define S_THEME_E_MARK 246 // # * _ ` markers
#define S_THEME_E_CODE 247 // `code`
#define S_THEME_E_HEAD 248 // # Headings
#define S_THEME_E_HEAD_BOLD 249 // ##### Headings 5 and 6
#define S_THEME_E_COMMENT 250 // // comments
#define S_THEME_E_KEYWORD 251 // keywords
#define S_THEME_E_TYPE 252 // types
#define S_THEME_E_STRING 253 // "strings"
#define S_THEME_E_NUMBER 254 // 123456789
#define S_THEME_E_PREPROC 255 // #directives
#define S_THEME_E_LABEL 256 // labels:
#define S_THEME_E_BARS 257 // Header and footer
#define S_THEME_E_THEME 258 // Theme
#define S_THEME_E_PALETTE 259 // Palette {}
#define S_THEME_P_PALETTE 260 // PALETTE {}
#define S_THEME_P_INK 261 // INK: COLOR {}
#define S_THEME_P_BOLD 262 // BOLD: {}
#define S_THEME_P_ITALIC 263 // ITALIC: {}
#define S_THEME_P_FONT 264 // FONT: {}
#define S_THEME_V_TEXT 265 // TEXT
#define S_THEME_V_CODE 266 // CODE
#define S_THEME_P_COLOR 267 // {}  R{}  G{}  B{}
#define S_THEME_BOX_HINT 268 // <LR>Change <B>Done
#define S_THEME_COLOR_HINT 269 // <LR>Change <A>Next <B>Done
#define S_THEME_KEEP 270 // KEEP EDITING
#define S_THEME_DISCARD 271 // DISCARD EDITS
#define S_THEME_HELP 272 // <UD>Pick <A>Edit
#define S_THEME_HELP_CHANGE 273 // <LR>Change a value
#define S_THEME_HELP_NEXT 274 // <A>Next colour
#define S_THEME_HELP_DONE 275 // <B>Close the box
#define S_THEME_UNREADABLE 276 // Can't read the theme
#define S_THEME_NAME_LONG 277 // Up to 12 characters
#define S_FIND_HINT 278 // Find...
#define S_REPLACE_HINT 279 // Replace...
#define S_REPLACE_ALL_HINT 280 // Replace All
#define S_FIND_FOOTER 281 // <SELECT>Keyboard <START>Submit
#define S_FIND_KEYS_FOOTER 282 // <ESC>Exit ↵Find ≡Menu
#define S_MATCHES 283 // {} of {} matches
#define S_NOT_FOUND 284 // No matches
#define S_REPLACED_N 285 // {} replaced
#define S_REPLACED_LEFT 286 // {} replaced, {} left
#define S_FMENU_FIND 287 // FIND
#define S_FMENU_REPLACE 288 // REPLACE
#define S_REPLACE_ALL 289 // REPLACE ALL
#define S_REPLACE_CANCEL 290 // CANCEL
#define S_SEARCH_DIRECTORY 291 // DIRECTORY
#define S_SEARCH_RECURSIVE 292 // RECURSIVE
#define S_SEARCH_ALL_FILES 293 // ALL FILES
#define S_SEARCH_CANCEL 294 // CANCEL
#define S_SEARCHING 295 // Searching... {}
#define S_SEARCH_FOUND 296 // {} found
#define S_SEARCH_PATH 297 // /GBCSYS/MODULES/SEARCH.MOD
#define S_FIND_PATH 298 // /GBCSYS/MODULES/FIND.MOD
#define S_BROWSER_PATH 299 // /GBCSYS/MODULES/BROWSER.MOD
#define S_NAME_PATH 300 // /GBCSYS/MODULES/NAME.MOD
#endif
