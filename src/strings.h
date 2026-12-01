/* Generated from data/strings/strings.csv by scripts/strings.py. */
#ifndef FATPAK_STRINGS_H
#define FATPAK_STRINGS_H
// PutStr(dest, id) and Str(id) (src/strings.asm), ModString in modules; S_PART(id, n) is the
// text after its nth {}, up to the next
#define S_PART(id, n) ((id) | ((n) << 12))
#define STR_COUNT 280
#define STR_HASH 0x720Fu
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
#define S_SUB_RESOLUTION 32 // RESOLUTION
#define S_SUB_KEYBOARD_TEST 33 // TEST
#define S_FILE_OPEN 34 // OPEN
#define S_FILE_OPEN_AS 35 // OPEN AS
#define S_FILE_INFO 36 // INFO
#define S_FILE_RENAME 37 // RENAME
#define S_FILE_DELETE 38 // DELETE
#define S_VIEW_TEXT 39 // TEXT
#define S_VIEW_HEX 40 // HEX
#define S_VIEW_TILES 41 // TILES
#define S_FONT_STANDARD 42 // STANDARD
#define S_FONT_TILES 43 // 8X8 TILES
#define S_RES_160 44 // 160x144
#define S_RES_256 45 // 256x224
#define S_RES_512 46 // 512x448
#define S_VFILE_REBUILD 47 // REBUILD
#define S_VFILE_OPEN_AS 48 // OPEN AS
#define S_VFILE_INFO 49 // INFO
#define S_BEDIT_CUT 50 // CUT
#define S_BEDIT_COPY 51 // COPY
#define S_BEDIT_PASTE 52 // PASTE
#define S_NO 53 // NO
#define S_YES 54 // YES
#define S_LANG_EN 55 // ENGLISH
#define S_LANG_ES 56 // ESPAÑOL
#define S_DISCARD_CHANGES 57 // DISCARD CHANGES?
#define S_DELETE_TITLE 58 // DELETE {}?
#define S_NO_SD_CARD 59 // NO SD CARD
#define S_NO_FAT_VOLUME 60 // NO FAT VOLUME
#define S_SD_ERROR_N 61 // SD ERROR {}
#define S_SD_ERROR 62 // SD ERROR
#define S_DISK_FULL 63 // DISK FULL
#define S_TOO_BIG 64 // TOO BIG
#define S_SAVED 65 // SAVED
#define S_SAVE_NOT_BACKED_UP 66 // SAVE NOT BACKED UP
#define S_NOT_ASM_FILE 67 // NOT AN ASM FILE
#define S_FILE_TOO_BIG 68 // FILE TOO BIG
#define S_TOO_BIG_TO_COPY 69 // TOO BIG TO COPY
#define S_TEXT_FULL 70 // TEXT FULL
#define S_TOO_MANY_EDITS 71 // TOO MANY EDITS: SAVE
#define S_MODULE_MISSING 72 // MODULE MISSING
#define S_MODULE_DAMAGED 73 // MODULE DAMAGED
#define S_MODULE_NEWER_OS 74 // MODULE NEEDS NEW OS
#define S_RESTORE_FAILED 75 // RESTORE FAILED {}:{}
#define S_MODULE_LOAD_FAILED 76 // MODULE LOAD FAILED {}:{}
#define S_NAME_EXISTS 77 // Name already exists
#define S_CANT_PASTE 78 // Can't paste here
#define S_INVALID_NAME 79 // Invalid name/path
#define S_SD_FAILED 80 // SD operation failed
#define S_FOLDER_NOT_EMPTY 81 // Folder isn't empty
#define S_READ_ONLY 82 // File is read only
#define S_FILE_IS_OPEN 83 // File is open
#define S_CLIPBOARD_EMPTY 84 // Clipboard empty
#define S_SELECT_FILE 85 // Select file/folder
#define S_PATH_TOO_LONG 86 // Path is too long
#define S_LANGUAGE_MISSING 87 // Language file missing
#define S_BROWSER_HINT 88 // <A>Open <SELECT>Info <START>Menu
#define S_INFO_HINT 89 // <A>Open <START>Menu
#define S_LOADING 90 // Loading...
#define S_DELETING 91 // Deleting...
#define S_RESTARTING 92 // Restarting...
#define S_MOVING 93 // Moving...
#define S_COPYING 94 // Copying...
#define S_RENAMING 95 // Renaming...
#define S_READING_INFO 96 // Reading info...
#define S_ASSEMBLING 97 // Assembling...
#define S_COMPILING 98 // Compiling...
#define S_WRITING 99 // Writing...
#define S_SAVING 100 // Saving...
#define S_PREPARING_GAME 101 // Preparing game...
#define S_LOADING_KB 102 // Loading {}/{} KB
#define S_BUILD_PASS1 103 // Pass 1: {}k lines
#define S_BUILD_PASS2 104 // Pass 2: {}%
#define S_BUILD_UNIT 105 // Assembling: {}%
#define S_BUILD_AT_LINE 106 // line {}
#define S_BUILD_LINE 107 // Line {}
#define S_BUILD_DONE 108 // Built {} KB
#define S_C_ERROR 109 // C ERROR {}
#define S_ERR_SYNTAX 110 // SYNTAX ERROR
#define S_ERR_SYMBOL 111 // UNKNOWN SYMBOL
#define S_ERR_DUPLICATE 112 // ALREADY DEFINED
#define S_ERR_RANGE 113 // VALUE TOO BIG
#define S_ERR_JR 114 // JR TOO FAR
#define S_ERR_OPERAND 115 // BAD OPERAND
#define S_ERR_SECTION 116 // NO SECTION
#define S_ERR_FULL 117 // SECTION FULL
#define S_ERR_FORWARD 118 // NOT YET DEFINED
#define S_ERR_UNSUPPORTED 119 // NOT SUPPORTED
#define S_ERR_NAME 120 // NAME TOO LONG
#define S_ERR_DIVIDE 121 // DIVIDE BY ZERO
#define S_ERR_MNEMONIC 122 // BAD INSTRUCTION
#define S_ERR_PHASE 123 // PHASE ERROR
#define S_ERR_STRING 124 // BAD STRING
#define S_ERR_SCOPE 125 // NO GLOBAL LABEL
#define S_ERR_SYMBOLS 126 // TOO MANY SYMBOLS
#define S_ERR_EMPTY 127 // NO CODE
#define S_ERR_BANK 128 // BAD BANK
#define S_ERR_ASSERT 129 // ASSERT FAILED
#define S_ERR_FILE 130 // NO SUCH FILE
#define S_ERR_NESTING 131 // TOO DEEP
#define S_ERR_OVERLAP 132 // SECTIONS OVERLAP
#define S_UNTITLED 133 // Untitled
#define S_SELECTED 134 // {} selected
#define S_LINE_COL 135 // Line {}, Col {}
#define S_SAVE_AS 136 // Save as
#define S_IN_FOLDER 137 // in
#define S_CLOCK_YEAR 138 // Year
#define S_CLOCK_MONTH 139 // Month
#define S_CLOCK_DAY 140 // Day
#define S_CLOCK_HOUR 141 // Hour
#define S_CLOCK_MINUTE 142 // Minute
#define S_CLOCK_SECOND 143 // Second
#define S_CLOCK_HINT 144 // <LR> Edit <A>Set <B>Back
#define S_CLOCK_INVALID 145 // Invalid date or no clock
#define S_HELP_HINT 146 // <UD>Scroll <B>Exit
#define S_THEME_HINT 147 // <A>Edit <LR>Theme
#define S_ON 148 // On
#define S_OFF 149 // Off
#define S_INFO_TYPE 150 // Type:
#define S_INFO_SIZE 151 // Size:
#define S_INFO_CREATED 152 // Created:
#define S_INFO_ACCESSED 153 // Accessed:
#define S_INFO_MODIFIED 154 // Modified:
#define S_INFO_READ 155 // Read:
#define S_INFO_HEADER 156 // Header:
#define S_INFO_WORDS 157 // Words:
#define S_INFO_LINES 158 // Lines:
#define S_INFO_COUNTS 159 // Counts:
#define S_INFO_TITLE 160 // Title:
#define S_INFO_PLATFORM 161 // Platform:
#define S_INFO_SGB 162 // Super GB:
#define S_INFO_MAPPER 163 // Mapper:
#define S_INFO_ROM 164 // ROM:
#define S_INFO_RAM 165 // RAM:
#define S_INFO_REGION 166 // Region:
#define S_INFO_REVISION 167 // Revision:
#define S_INFO_CHECKSUM 168 // Header checksum:
#define S_TYPE_TEXT 169 // Plain Text
#define S_TYPE_MARKDOWN 170 // Markdown
#define S_TYPE_C 171 // C source
#define S_TYPE_ASM 172 // Assembly
#define S_TYPE_FOLDER 173 // Folder
#define S_TYPE_GAME 174 // Game Boy ROM
#define S_TYPE_BINARY 175 // Binary
#define S_SD_ERROR_LOWER 176 // SD error
#define S_TOO_SHORT 177 // Too short
#define S_BINARY_FILE 178 // Binary file
#define S_SKIPPED 179 // Skipped (>32KB)
#define S_GB_ONLY 180 // Game Boy
#define S_INFO_YES 181 // Yes
#define S_INFO_NO 182 // No
#define S_NONE 183 // --
#define S_RAM_MBC2 184 // 512 x 4 bits
#define S_GB_COLOR_ONLY 185 // Color only
#define S_GB_BOTH 186 // GB / Color
#define S_UNKNOWN 187 // Unknown
#define S_JAPAN 188 // Japan
#define S_OVERSEAS 189 // Overseas
#define S_CHECK_OK 190 // OK
#define S_CHECK_BAD 191 // Bad
#define S_MAPPER_TYPE 192 // type
#define S_KB_TITLE 193 // KEYBOARD TEST
#define S_KB_PS2 194 // Found at boot: PS/2
#define S_KB_NONE 195 // Found at boot: none, listening anyway
#define S_KB_CODES 196 // Raw bytes (newest last):
#define S_KB_BACK 197 // <A> Pause  <B> Back
#define S_KB_BYTES 198 // Bytes {}   with errors {}
#define S_KB_KEY 199 // Key {}   modifiers {}
#define S_KB_FINISH 200 // finish
#define S_KB_PARITY 201 // parity
#define S_KB_START 202 // start
#define S_KB_UNUSED3 203 //
#define S_KB_UNUSED4 204 //
#define S_KB_TIMEOUT 205 // timeout
#define S_TILE_N 206 // Tile
#define S_INGAME_RESUME 207 // Resume game
#define S_INGAME_SAVE 208 // Save state
#define S_INGAME_LOAD 209 // Load state
#define S_INGAME_RETURN 210 // Return to OS
#define S_INGAME_ERROR 211 // State / SD error
#define S_INGAME_FOOTER 212 // <A> Select  <B> Resume
#define S_MODULE_COPY_FAILED 213 // COPY FAILED {}:{}
#define S_BUILD_LOADING 214 // loading
#define S_BUILD_LINKING 215 // Placing sections
#define S_BUILD_FINISHING 216 // Finishing
#define S_DRIVER_NONE 217 // NONE
#define S_DRIVER_PS2 218 // PS/2 KEYBOARD
#define S_DRIVER_IGKB 219 // iGKB USB
#define S_KB_PAUSED 220 // PAUSED (A resumes)
#define S_MAP_READING 221 // Reading map...
#define S_MAP_LARGE 222 // Close the large
#define S_MAP_LARGE2 223 // file to view maps
#define S_MAP_CANT_BUILD 224 // Can't build the
#define S_MAP_ERROR_N 225 // map: error {}
#define S_MAP_WRAPPER 226 // (wrapper)
#define S_MAP_CHUNK 227 // chunk
#define S_CC_PASS 228 // Compiling {}/3
#define S_MODULE_CRASHED 229 // CRASH LOGGED {}:{}
#define S_HIDDEN_HIDE 230 // HIDE
#define S_HIDDEN_SHOW 231 // SHOW
#define S_THEME_HEADER 232 // Theme: {}
#define S_THEME_E_TEXT 233 // Text
#define S_THEME_E_BOLD 234 // Bold
#define S_THEME_E_ITALIC 235 // Italic
#define S_THEME_E_BOLD_ITALIC 236 // Bold italic
#define S_THEME_E_MARK 237 // # * _ ` markers
#define S_THEME_E_CODE 238 // `code`
#define S_THEME_E_HEAD 239 // # Headings
#define S_THEME_E_HEAD_BOLD 240 // ##### Headings 5 and 6
#define S_THEME_E_COMMENT 241 // // comments
#define S_THEME_E_KEYWORD 242 // keywords
#define S_THEME_E_TYPE 243 // types
#define S_THEME_E_STRING 244 // "strings"
#define S_THEME_E_NUMBER 245 // 123456789
#define S_THEME_E_PREPROC 246 // #directives
#define S_THEME_E_LABEL 247 // labels:
#define S_THEME_E_BARS 248 // Header and footer
#define S_THEME_E_THEME 249 // Theme
#define S_THEME_E_PALETTE 250 // Palette {}
#define S_THEME_P_PALETTE 251 // PALETTE {}
#define S_THEME_P_INK 252 // INK: COLOR {}
#define S_THEME_P_BOLD 253 // BOLD: {}
#define S_THEME_P_ITALIC 254 // ITALIC: {}
#define S_THEME_P_FONT 255 // FONT: {}
#define S_THEME_V_TEXT 256 // TEXT
#define S_THEME_V_CODE 257 // CODE
#define S_THEME_P_COLOR 258 // {}  R{}  G{}  B{}
#define S_THEME_BOX_HINT 259 // <LR>Change <B>Done
#define S_THEME_COLOR_HINT 260 // <LR>Change <A>Next <B>Done
#define S_THEME_KEEP 261 // KEEP EDITING
#define S_THEME_DISCARD 262 // DISCARD EDITS
#define S_THEME_HELP 263 // <UD>Pick <A>Edit
#define S_THEME_HELP_CHANGE 264 // <LR>Change a value
#define S_THEME_HELP_NEXT 265 // <A>Next colour
#define S_THEME_HELP_DONE 266 // <B>Close the box
#define S_THEME_UNREADABLE 267 // Can't read the theme
#define S_THEME_NAME_LONG 268 // Up to 12 characters
#define S_FIND_PROMPT 269 // FIND:
#define S_REPLACE_PROMPT 270 // REPLACE WITH:
#define S_FIND_NEXT 271 // ENTER: NEXT
#define S_NOT_FOUND 272 // NOT FOUND
#define S_REPLACED_N 273 // {} REPLACED
#define S_REPLACE_THIS 274 // REPLACE
#define S_REPLACE_SKIP 275 // SKIP
#define S_REPLACE_ALL 276 // ALL
#define S_FIND_PATH 277 // /GBCSYS/MODULES/FIND.MOD
#define S_BROWSER_PATH 278 // /GBCSYS/MODULES/BROWSER.MOD
#define S_NAME_PATH 279 // /GBCSYS/MODULES/NAME.MOD
#endif
