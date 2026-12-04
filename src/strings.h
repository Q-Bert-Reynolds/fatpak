/* Generated from data/strings/strings.csv by scripts/strings.py. */
#ifndef FATPAK_STRINGS_H
#define FATPAK_STRINGS_H
// PutStr(dest, id) and Str(id) (src/strings.asm), ModString in modules; S_PART(id, n) is the
// text after its nth {}, up to the next
#define S_PART(id, n) ((id) | ((n) << 12))
#define STR_COUNT 287
#define STR_HASH 0x2054u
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
#define S_NO 54 // NO
#define S_YES 55 // YES
#define S_LANG_EN 56 // ENGLISH
#define S_LANG_ES 57 // ESPAÑOL
#define S_DISCARD_CHANGES 58 // DISCARD CHANGES?
#define S_DELETE_TITLE 59 // DELETE {}?
#define S_NO_SD_CARD 60 // NO SD CARD
#define S_NO_FAT_VOLUME 61 // NO FAT VOLUME
#define S_SD_ERROR_N 62 // SD ERROR {}
#define S_SD_ERROR 63 // SD ERROR
#define S_DISK_FULL 64 // DISK FULL
#define S_TOO_BIG 65 // TOO BIG
#define S_SAVED 66 // SAVED
#define S_SAVE_NOT_BACKED_UP 67 // SAVE NOT BACKED UP
#define S_NOT_ASM_FILE 68 // NOT AN ASM FILE
#define S_FILE_TOO_BIG 69 // FILE TOO BIG
#define S_TOO_BIG_TO_COPY 70 // TOO BIG TO COPY
#define S_TEXT_FULL 71 // TEXT FULL
#define S_TOO_MANY_EDITS 72 // TOO MANY EDITS: SAVE
#define S_MODULE_MISSING 73 // MODULE MISSING
#define S_MODULE_DAMAGED 74 // MODULE DAMAGED
#define S_MODULE_NEWER_OS 75 // MODULE NEEDS NEW OS
#define S_RESTORE_FAILED 76 // RESTORE FAILED {}:{}
#define S_MODULE_LOAD_FAILED 77 // MODULE LOAD FAILED {}:{}
#define S_NAME_EXISTS 78 // Name already exists
#define S_CANT_PASTE 79 // Can't paste here
#define S_INVALID_NAME 80 // Invalid name/path
#define S_SD_FAILED 81 // SD operation failed
#define S_FOLDER_NOT_EMPTY 82 // Folder isn't empty
#define S_READ_ONLY 83 // File is read only
#define S_FILE_IS_OPEN 84 // File is open
#define S_CLIPBOARD_EMPTY 85 // Clipboard empty
#define S_SELECT_FILE 86 // Select file/folder
#define S_PATH_TOO_LONG 87 // Path is too long
#define S_LANGUAGE_MISSING 88 // Language file missing
#define S_BROWSER_HINT 89 // <A>Open <SELECT>Info <START>Menu
#define S_INFO_HINT 90 // <A>Open <START>Menu
#define S_LOADING 91 // Loading...
#define S_DELETING 92 // Deleting...
#define S_RESTARTING 93 // Restarting...
#define S_MOVING 94 // Moving...
#define S_COPYING 95 // Copying...
#define S_RENAMING 96 // Renaming...
#define S_READING_INFO 97 // Reading info...
#define S_ASSEMBLING 98 // Assembling...
#define S_COMPILING 99 // Compiling...
#define S_WRITING 100 // Writing...
#define S_SAVING 101 // Saving...
#define S_PREPARING_GAME 102 // Preparing game...
#define S_LOADING_KB 103 // Loading {}/{} KB
#define S_BUILD_PASS1 104 // Pass 1: {}k lines
#define S_BUILD_PASS2 105 // Pass 2: {}%
#define S_BUILD_UNIT 106 // Assembling: {}%
#define S_BUILD_AT_LINE 107 // line {}
#define S_BUILD_LINE 108 // Line {}
#define S_BUILD_DONE 109 // Built {} KB
#define S_C_ERROR 110 // C ERROR {}
#define S_ERR_SYNTAX 111 // SYNTAX ERROR
#define S_ERR_SYMBOL 112 // UNKNOWN SYMBOL
#define S_ERR_DUPLICATE 113 // ALREADY DEFINED
#define S_ERR_RANGE 114 // VALUE TOO BIG
#define S_ERR_JR 115 // JR TOO FAR
#define S_ERR_OPERAND 116 // BAD OPERAND
#define S_ERR_SECTION 117 // NO SECTION
#define S_ERR_FULL 118 // SECTION FULL
#define S_ERR_FORWARD 119 // NOT YET DEFINED
#define S_ERR_UNSUPPORTED 120 // NOT SUPPORTED
#define S_ERR_NAME 121 // NAME TOO LONG
#define S_ERR_DIVIDE 122 // DIVIDE BY ZERO
#define S_ERR_MNEMONIC 123 // BAD INSTRUCTION
#define S_ERR_PHASE 124 // PHASE ERROR
#define S_ERR_STRING 125 // BAD STRING
#define S_ERR_SCOPE 126 // NO GLOBAL LABEL
#define S_ERR_SYMBOLS 127 // TOO MANY SYMBOLS
#define S_ERR_EMPTY 128 // NO CODE
#define S_ERR_BANK 129 // BAD BANK
#define S_ERR_ASSERT 130 // ASSERT FAILED
#define S_ERR_FILE 131 // NO SUCH FILE
#define S_ERR_NESTING 132 // TOO DEEP
#define S_ERR_OVERLAP 133 // SECTIONS OVERLAP
#define S_UNTITLED 134 // Untitled
#define S_SELECTED 135 // {} selected
#define S_LINE_COL 136 // Line {}, Col {}
#define S_SAVE_AS 137 // Save as
#define S_IN_FOLDER 138 // in
#define S_CLOCK_YEAR 139 // Year
#define S_CLOCK_MONTH 140 // Month
#define S_CLOCK_DAY 141 // Day
#define S_CLOCK_HOUR 142 // Hour
#define S_CLOCK_MINUTE 143 // Minute
#define S_CLOCK_SECOND 144 // Second
#define S_CLOCK_HINT 145 // <LR> Edit <A>Set <B>Back
#define S_CLOCK_INVALID 146 // Invalid date or no clock
#define S_HELP_HINT 147 // <UD>Scroll <B>Exit
#define S_THEME_HINT 148 // <A>Edit <LR>Theme
#define S_ON 149 // On
#define S_OFF 150 // Off
#define S_INFO_TYPE 151 // Type:
#define S_INFO_SIZE 152 // Size:
#define S_INFO_CREATED 153 // Created:
#define S_INFO_ACCESSED 154 // Accessed:
#define S_INFO_MODIFIED 155 // Modified:
#define S_INFO_READ 156 // Read:
#define S_INFO_HEADER 157 // Header:
#define S_INFO_WORDS 158 // Words:
#define S_INFO_LINES 159 // Lines:
#define S_INFO_COUNTS 160 // Counts:
#define S_INFO_TITLE 161 // Title:
#define S_INFO_PLATFORM 162 // Platform:
#define S_INFO_SGB 163 // Super GB:
#define S_INFO_MAPPER 164 // Mapper:
#define S_INFO_ROM 165 // ROM:
#define S_INFO_RAM 166 // RAM:
#define S_INFO_REGION 167 // Region:
#define S_INFO_REVISION 168 // Revision:
#define S_INFO_CHECKSUM 169 // Header checksum:
#define S_TYPE_TEXT 170 // Plain Text
#define S_TYPE_MARKDOWN 171 // Markdown
#define S_TYPE_C 172 // C source
#define S_TYPE_ASM 173 // Assembly
#define S_TYPE_FOLDER 174 // Folder
#define S_TYPE_GAME 175 // Game Boy ROM
#define S_TYPE_BINARY 176 // Binary
#define S_SD_ERROR_LOWER 177 // SD error
#define S_TOO_SHORT 178 // Too short
#define S_BINARY_FILE 179 // Binary file
#define S_SKIPPED 180 // Skipped (>32KB)
#define S_GB_ONLY 181 // Game Boy
#define S_INFO_YES 182 // Yes
#define S_INFO_NO 183 // No
#define S_NONE 184 // --
#define S_RAM_MBC2 185 // 512 x 4 bits
#define S_GB_COLOR_ONLY 186 // Color only
#define S_GB_BOTH 187 // GB / Color
#define S_UNKNOWN 188 // Unknown
#define S_JAPAN 189 // Japan
#define S_OVERSEAS 190 // Overseas
#define S_CHECK_OK 191 // OK
#define S_CHECK_BAD 192 // Bad
#define S_MAPPER_TYPE 193 // type
#define S_KB_TITLE 194 // KEYBOARD TEST
#define S_KB_PS2 195 // Found at boot: PS/2
#define S_KB_NONE 196 // Found at boot: none, listening anyway
#define S_KB_CODES 197 // Raw bytes (newest last):
#define S_KB_BACK 198 // <A> Pause  <B> Back
#define S_KB_BYTES 199 // Bytes {}   with errors {}
#define S_KB_KEY 200 // Key {}   modifiers {}
#define S_KB_FINISH 201 // finish
#define S_KB_PARITY 202 // parity
#define S_KB_START 203 // start
#define S_KB_UNUSED3 204 //
#define S_KB_UNUSED4 205 //
#define S_KB_TIMEOUT 206 // timeout
#define S_TILE_N 207 // Tile
#define S_INGAME_RESUME 208 // Resume game
#define S_INGAME_SAVE 209 // Save state
#define S_INGAME_LOAD 210 // Load state
#define S_INGAME_RETURN 211 // Return to OS
#define S_INGAME_ERROR 212 // State / SD error
#define S_INGAME_FOOTER 213 // <A> Select  <B> Resume
#define S_MODULE_COPY_FAILED 214 // COPY FAILED {}:{}
#define S_BUILD_LOADING 215 // loading
#define S_BUILD_LINKING 216 // Placing sections
#define S_BUILD_FINISHING 217 // Finishing
#define S_DRIVER_NONE 218 // NONE
#define S_DRIVER_PS2 219 // PS/2 KEYBOARD
#define S_DRIVER_IGKB 220 // iGKB USB
#define S_KB_PAUSED 221 // PAUSED (A resumes)
#define S_MAP_READING 222 // Reading map...
#define S_MAP_LARGE 223 // Close the large
#define S_MAP_LARGE2 224 // file to view maps
#define S_MAP_CANT_BUILD 225 // Can't build the
#define S_MAP_ERROR_N 226 // map: error {}
#define S_MAP_WRAPPER 227 // (wrapper)
#define S_MAP_CHUNK 228 // chunk
#define S_CC_PASS 229 // Compiling {}/3
#define S_MODULE_CRASHED 230 // CRASH LOGGED {}:{}
#define S_HIDDEN_HIDE 231 // HIDE
#define S_HIDDEN_SHOW 232 // SHOW
#define S_SORT_NONE 233 // NONE
#define S_SORT_NAME 234 // NAME
#define S_SORT_TYPE 235 // TYPE
#define S_SORT_CREATED 236 // CREATED
#define S_SORT_ACCESSED 237 // ACCESSED
#define S_SORT_MODIFIED 238 // MODIFIED
#define S_THEME_HEADER 239 // Theme: {}
#define S_THEME_E_TEXT 240 // Text
#define S_THEME_E_BOLD 241 // Bold
#define S_THEME_E_ITALIC 242 // Italic
#define S_THEME_E_BOLD_ITALIC 243 // Bold italic
#define S_THEME_E_MARK 244 // # * _ ` markers
#define S_THEME_E_CODE 245 // `code`
#define S_THEME_E_HEAD 246 // # Headings
#define S_THEME_E_HEAD_BOLD 247 // ##### Headings 5 and 6
#define S_THEME_E_COMMENT 248 // // comments
#define S_THEME_E_KEYWORD 249 // keywords
#define S_THEME_E_TYPE 250 // types
#define S_THEME_E_STRING 251 // "strings"
#define S_THEME_E_NUMBER 252 // 123456789
#define S_THEME_E_PREPROC 253 // #directives
#define S_THEME_E_LABEL 254 // labels:
#define S_THEME_E_BARS 255 // Header and footer
#define S_THEME_E_THEME 256 // Theme
#define S_THEME_E_PALETTE 257 // Palette {}
#define S_THEME_P_PALETTE 258 // PALETTE {}
#define S_THEME_P_INK 259 // INK: COLOR {}
#define S_THEME_P_BOLD 260 // BOLD: {}
#define S_THEME_P_ITALIC 261 // ITALIC: {}
#define S_THEME_P_FONT 262 // FONT: {}
#define S_THEME_V_TEXT 263 // TEXT
#define S_THEME_V_CODE 264 // CODE
#define S_THEME_P_COLOR 265 // {}  R{}  G{}  B{}
#define S_THEME_BOX_HINT 266 // <LR>Change <B>Done
#define S_THEME_COLOR_HINT 267 // <LR>Change <A>Next <B>Done
#define S_THEME_KEEP 268 // KEEP EDITING
#define S_THEME_DISCARD 269 // DISCARD EDITS
#define S_THEME_HELP 270 // <UD>Pick <A>Edit
#define S_THEME_HELP_CHANGE 271 // <LR>Change a value
#define S_THEME_HELP_NEXT 272 // <A>Next colour
#define S_THEME_HELP_DONE 273 // <B>Close the box
#define S_THEME_UNREADABLE 274 // Can't read the theme
#define S_THEME_NAME_LONG 275 // Up to 12 characters
#define S_FIND_HINT 276 // Find...
#define S_REPLACE_HINT 277 // Replace...
#define S_MATCHES 278 // {} of {} matches
#define S_NOT_FOUND 279 // No matches
#define S_REPLACED_N 280 // {} replaced
#define S_REPLACED_LEFT 281 // {} replaced, {} left
#define S_REPLACE_ALL 282 // REPLACE ALL
#define S_REPLACE_CANCEL 283 // CANCEL
#define S_FIND_PATH 284 // /GBCSYS/MODULES/FIND.MOD
#define S_BROWSER_PATH 285 // /GBCSYS/MODULES/BROWSER.MOD
#define S_NAME_PATH 286 // /GBCSYS/MODULES/NAME.MOD
#endif
