/* Generated from data/strings/strings.csv by scripts/strings.py. */
#ifndef FATPAK_STRINGS_H
#define FATPAK_STRINGS_H
// PutStr(dest, id) and Str(id) (src/strings.asm), ModString in modules; S_PART(id, n) is the
// text after its nth {}, up to the next
#define S_PART(id, n) ((id) | ((n) << 12))
#define STR_COUNT 289
#define STR_HASH 0x817Au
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
#define S_SUB_LINE_WRAP 24 // LINE WRAP
#define S_SUB_FULL_SCREEN 25 // FULL SCREEN
#define S_SUB_THEME 26 // THEME
#define S_SUB_LANGUAGE 27 // LANGUAGE
#define S_SUB_CLOCK 28 // CLOCK
#define S_SUB_KEYBOARD 29 // KEYBOARD
#define S_SUB_FONT 30 // FONT
#define S_SUB_HIDDEN 31 // HIDDEN FILES
#define S_SUB_SORT 32 // SORT
#define S_SUB_RESOLUTION 33 // RESOLUTION
#define S_SUB_KEYBOARD_TEST 34 // TEST
#define S_FILE_OPEN 35 // OPEN
#define S_FILE_OPEN_AS 36 // OPEN AS
#define S_FILE_INFO 37 // INFO
#define S_FILE_RENAME 38 // RENAME
#define S_FILE_DELETE 39 // DELETE
#define S_VIEW_TEXT 40 // TEXT
#define S_VIEW_HEX 41 // HEX
#define S_VIEW_TILES 42 // TILES
#define S_FONT_STANDARD 43 // STANDARD
#define S_FONT_TILES 44 // 8X8 TILES
#define S_RES_160 45 // 160x144
#define S_RES_256 46 // 256x224
#define S_RES_512 47 // 512x448
#define S_VFILE_REBUILD 48 // REBUILD
#define S_VFILE_OPEN_AS 49 // OPEN AS
#define S_VFILE_INFO 50 // INFO
#define S_BEDIT_CUT 51 // CUT
#define S_BEDIT_COPY 52 // COPY
#define S_BEDIT_PASTE 53 // PASTE
#define S_BEDIT_FIND 54 // FIND
#define S_NO 55 // NO
#define S_YES 56 // YES
#define S_LANG_EN 57 // ENGLISH
#define S_LANG_ES 58 // ESPAÑOL
#define S_DISCARD_CHANGES 59 // DISCARD CHANGES?
#define S_DELETE_TITLE 60 // DELETE {}?
#define S_NO_SD_CARD 61 // NO SD CARD
#define S_NO_FAT_VOLUME 62 // NO FAT VOLUME
#define S_SD_ERROR_N 63 // SD ERROR {}
#define S_SD_ERROR 64 // SD ERROR
#define S_DISK_FULL 65 // DISK FULL
#define S_TOO_BIG 66 // TOO BIG
#define S_SAVED 67 // SAVED
#define S_SAVE_NOT_BACKED_UP 68 // SAVE NOT BACKED UP
#define S_NOT_ASM_FILE 69 // NOT AN ASM FILE
#define S_FILE_TOO_BIG 70 // FILE TOO BIG
#define S_TOO_BIG_TO_COPY 71 // TOO BIG TO COPY
#define S_TEXT_FULL 72 // TEXT FULL
#define S_TOO_MANY_EDITS 73 // TOO MANY EDITS: SAVE
#define S_MODULE_MISSING 74 // MODULE MISSING
#define S_MODULE_DAMAGED 75 // MODULE DAMAGED
#define S_MODULE_NEWER_OS 76 // MODULE NEEDS NEW OS
#define S_RESTORE_FAILED 77 // RESTORE FAILED {}:{}
#define S_MODULE_LOAD_FAILED 78 // MODULE LOAD FAILED {}:{}
#define S_NAME_EXISTS 79 // Name already exists
#define S_CANT_PASTE 80 // Can't paste here
#define S_INVALID_NAME 81 // Invalid name/path
#define S_SD_FAILED 82 // SD operation failed
#define S_FOLDER_NOT_EMPTY 83 // Folder isn't empty
#define S_READ_ONLY 84 // File is read only
#define S_FILE_IS_OPEN 85 // File is open
#define S_CLIPBOARD_EMPTY 86 // Clipboard empty
#define S_SELECT_FILE 87 // Select file/folder
#define S_PATH_TOO_LONG 88 // Path is too long
#define S_LANGUAGE_MISSING 89 // Language file missing
#define S_BROWSER_HINT 90 // <A>Open <SELECT>Info <START>Menu
#define S_INFO_HINT 91 // <A>Open <START>Menu
#define S_LOADING 92 // Loading...
#define S_DELETING 93 // Deleting...
#define S_RESTARTING 94 // Restarting...
#define S_MOVING 95 // Moving...
#define S_COPYING 96 // Copying...
#define S_RENAMING 97 // Renaming...
#define S_READING_INFO 98 // Reading info...
#define S_ASSEMBLING 99 // Assembling...
#define S_COMPILING 100 // Compiling...
#define S_WRITING 101 // Writing...
#define S_SAVING 102 // Saving...
#define S_PREPARING_GAME 103 // Preparing game...
#define S_LOADING_KB 104 // Loading {}/{} KB
#define S_BUILD_PASS1 105 // Pass 1: {}k lines
#define S_BUILD_PASS2 106 // Pass 2: {}%
#define S_BUILD_UNIT 107 // Assembling: {}%
#define S_BUILD_AT_LINE 108 // line {}
#define S_BUILD_LINE 109 // Line {}
#define S_BUILD_DONE 110 // Built {} KB
#define S_C_ERROR 111 // C ERROR {}
#define S_ERR_SYNTAX 112 // SYNTAX ERROR
#define S_ERR_SYMBOL 113 // UNKNOWN SYMBOL
#define S_ERR_DUPLICATE 114 // ALREADY DEFINED
#define S_ERR_RANGE 115 // VALUE TOO BIG
#define S_ERR_JR 116 // JR TOO FAR
#define S_ERR_OPERAND 117 // BAD OPERAND
#define S_ERR_SECTION 118 // NO SECTION
#define S_ERR_FULL 119 // SECTION FULL
#define S_ERR_FORWARD 120 // NOT YET DEFINED
#define S_ERR_UNSUPPORTED 121 // NOT SUPPORTED
#define S_ERR_NAME 122 // NAME TOO LONG
#define S_ERR_DIVIDE 123 // DIVIDE BY ZERO
#define S_ERR_MNEMONIC 124 // BAD INSTRUCTION
#define S_ERR_PHASE 125 // PHASE ERROR
#define S_ERR_STRING 126 // BAD STRING
#define S_ERR_SCOPE 127 // NO GLOBAL LABEL
#define S_ERR_SYMBOLS 128 // TOO MANY SYMBOLS
#define S_ERR_EMPTY 129 // NO CODE
#define S_ERR_BANK 130 // BAD BANK
#define S_ERR_ASSERT 131 // ASSERT FAILED
#define S_ERR_FILE 132 // NO SUCH FILE
#define S_ERR_NESTING 133 // TOO DEEP
#define S_ERR_OVERLAP 134 // SECTIONS OVERLAP
#define S_UNTITLED 135 // Untitled
#define S_SELECTED 136 // {} selected
#define S_LINE_COL 137 // Line {}, Col {}
#define S_SAVE_AS 138 // Save as
#define S_IN_FOLDER 139 // in
#define S_CLOCK_YEAR 140 // Year
#define S_CLOCK_MONTH 141 // Month
#define S_CLOCK_DAY 142 // Day
#define S_CLOCK_HOUR 143 // Hour
#define S_CLOCK_MINUTE 144 // Minute
#define S_CLOCK_SECOND 145 // Second
#define S_CLOCK_HINT 146 // <LR> Edit <A>Set <B>Back
#define S_CLOCK_INVALID 147 // Invalid date or no clock
#define S_HELP_HINT 148 // <UD>Scroll <B>Exit
#define S_THEME_HINT 149 // <A>Edit <LR>Theme
#define S_ON 150 // On
#define S_OFF 151 // Off
#define S_INFO_TYPE 152 // Type:
#define S_INFO_SIZE 153 // Size:
#define S_INFO_CREATED 154 // Created:
#define S_INFO_ACCESSED 155 // Accessed:
#define S_INFO_MODIFIED 156 // Modified:
#define S_INFO_READ 157 // Read:
#define S_INFO_HEADER 158 // Header:
#define S_INFO_WORDS 159 // Words:
#define S_INFO_LINES 160 // Lines:
#define S_INFO_COUNTS 161 // Counts:
#define S_INFO_TITLE 162 // Title:
#define S_INFO_PLATFORM 163 // Platform:
#define S_INFO_SGB 164 // Super GB:
#define S_INFO_MAPPER 165 // Mapper:
#define S_INFO_ROM 166 // ROM:
#define S_INFO_RAM 167 // RAM:
#define S_INFO_REGION 168 // Region:
#define S_INFO_REVISION 169 // Revision:
#define S_INFO_CHECKSUM 170 // Header checksum:
#define S_TYPE_TEXT 171 // Plain Text
#define S_TYPE_MARKDOWN 172 // Markdown
#define S_TYPE_C 173 // C source
#define S_TYPE_ASM 174 // Assembly
#define S_TYPE_FOLDER 175 // Folder
#define S_TYPE_GAME 176 // Game Boy ROM
#define S_TYPE_BINARY 177 // Binary
#define S_SD_ERROR_LOWER 178 // SD error
#define S_TOO_SHORT 179 // Too short
#define S_BINARY_FILE 180 // Binary file
#define S_SKIPPED 181 // Skipped (>32KB)
#define S_GB_ONLY 182 // Game Boy
#define S_INFO_YES 183 // Yes
#define S_INFO_NO 184 // No
#define S_NONE 185 // --
#define S_RAM_MBC2 186 // 512 x 4 bits
#define S_GB_COLOR_ONLY 187 // Color only
#define S_GB_BOTH 188 // GB / Color
#define S_UNKNOWN 189 // Unknown
#define S_JAPAN 190 // Japan
#define S_OVERSEAS 191 // Overseas
#define S_CHECK_OK 192 // OK
#define S_CHECK_BAD 193 // Bad
#define S_MAPPER_TYPE 194 // type
#define S_KB_TITLE 195 // KEYBOARD TEST
#define S_KB_PS2 196 // Found at boot: PS/2
#define S_KB_NONE 197 // Found at boot: none, listening anyway
#define S_KB_CODES 198 // Raw bytes (newest last):
#define S_KB_BACK 199 // <A> Pause  <B> Back
#define S_KB_BYTES 200 // Bytes {}   with errors {}
#define S_KB_KEY 201 // Key {}   modifiers {}
#define S_KB_FINISH 202 // finish
#define S_KB_PARITY 203 // parity
#define S_KB_START 204 // start
#define S_KB_UNUSED3 205 //
#define S_KB_UNUSED4 206 //
#define S_KB_TIMEOUT 207 // timeout
#define S_TILE_N 208 // Tile
#define S_INGAME_RESUME 209 // Resume game
#define S_INGAME_SAVE 210 // Save state
#define S_INGAME_LOAD 211 // Load state
#define S_INGAME_RETURN 212 // Return to OS
#define S_INGAME_ERROR 213 // State / SD error
#define S_INGAME_FOOTER 214 // <A> Select  <B> Resume
#define S_MODULE_COPY_FAILED 215 // COPY FAILED {}:{}
#define S_BUILD_LOADING 216 // loading
#define S_BUILD_LINKING 217 // Placing sections
#define S_BUILD_FINISHING 218 // Finishing
#define S_DRIVER_NONE 219 // NONE
#define S_DRIVER_PS2 220 // PS/2 KEYBOARD
#define S_DRIVER_IGKB 221 // iGKB USB
#define S_KB_PAUSED 222 // PAUSED (A resumes)
#define S_MAP_READING 223 // Reading map...
#define S_MAP_LARGE 224 // Close the large
#define S_MAP_LARGE2 225 // file to view maps
#define S_MAP_CANT_BUILD 226 // Can't build the
#define S_MAP_ERROR_N 227 // map: error {}
#define S_MAP_WRAPPER 228 // (wrapper)
#define S_MAP_CHUNK 229 // chunk
#define S_CC_PASS 230 // Compiling {}/3
#define S_MODULE_CRASHED 231 // CRASH LOGGED {}:{}
#define S_HIDDEN_HIDE 232 // HIDE
#define S_HIDDEN_SHOW 233 // SHOW
#define S_SORT_NONE 234 // NONE
#define S_SORT_NAME 235 // NAME
#define S_SORT_TYPE 236 // TYPE
#define S_SORT_CREATED 237 // CREATED
#define S_SORT_ACCESSED 238 // ACCESSED
#define S_SORT_MODIFIED 239 // MODIFIED
#define S_THEME_HEADER 240 // Theme: {}
#define S_THEME_E_TEXT 241 // Text
#define S_THEME_E_BOLD 242 // Bold
#define S_THEME_E_ITALIC 243 // Italic
#define S_THEME_E_BOLD_ITALIC 244 // Bold italic
#define S_THEME_E_MARK 245 // # * _ ` markers
#define S_THEME_E_CODE 246 // `code`
#define S_THEME_E_HEAD 247 // # Headings
#define S_THEME_E_HEAD_BOLD 248 // ##### Headings 5 and 6
#define S_THEME_E_COMMENT 249 // // comments
#define S_THEME_E_KEYWORD 250 // keywords
#define S_THEME_E_TYPE 251 // types
#define S_THEME_E_STRING 252 // "strings"
#define S_THEME_E_NUMBER 253 // 123456789
#define S_THEME_E_PREPROC 254 // #directives
#define S_THEME_E_LABEL 255 // labels:
#define S_THEME_E_BARS 256 // Header and footer
#define S_THEME_E_THEME 257 // Theme
#define S_THEME_E_PALETTE 258 // Palette {}
#define S_THEME_P_PALETTE 259 // PALETTE {}
#define S_THEME_P_INK 260 // INK: COLOR {}
#define S_THEME_P_BOLD 261 // BOLD: {}
#define S_THEME_P_ITALIC 262 // ITALIC: {}
#define S_THEME_P_FONT 263 // FONT: {}
#define S_THEME_V_TEXT 264 // TEXT
#define S_THEME_V_CODE 265 // CODE
#define S_THEME_P_COLOR 266 // {}  R{}  G{}  B{}
#define S_THEME_BOX_HINT 267 // <LR>Change <B>Done
#define S_THEME_COLOR_HINT 268 // <LR>Change <A>Next <B>Done
#define S_THEME_KEEP 269 // KEEP EDITING
#define S_THEME_DISCARD 270 // DISCARD EDITS
#define S_THEME_HELP 271 // <UD>Pick <A>Edit
#define S_THEME_HELP_CHANGE 272 // <LR>Change a value
#define S_THEME_HELP_NEXT 273 // <A>Next colour
#define S_THEME_HELP_DONE 274 // <B>Close the box
#define S_THEME_UNREADABLE 275 // Can't read the theme
#define S_THEME_NAME_LONG 276 // Up to 12 characters
#define S_FIND_HINT 277 // Find...
#define S_REPLACE_HINT 278 // Replace...
#define S_MATCHES 279 // {} of {} matches
#define S_NOT_FOUND 280 // No matches
#define S_REPLACED_N 281 // {} replaced
#define S_REPLACED_LEFT 282 // {} replaced, {} left
#define S_REPLACE_ALL 283 // REPLACE ALL
#define S_REPLACE_CANCEL 284 // CANCEL
#define S_SEARCH_PATH 285 // /GBCSYS/MODULES/SEARCH.MOD
#define S_FIND_PATH 286 // /GBCSYS/MODULES/FIND.MOD
#define S_BROWSER_PATH 287 // /GBCSYS/MODULES/BROWSER.MOD
#define S_NAME_PATH 288 // /GBCSYS/MODULES/NAME.MOD
#endif
