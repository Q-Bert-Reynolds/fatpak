// Module loader and the resident wrappers behind the module ABI (notes/MODULES.md).
#include "runtime.h"
#include "../app/dialogs.h"
#include "../fatfs/file_api.h"
#include "../game/loader.h"
#include "../ui/dialogs.h"
#include "../ui/render.h"
#include "../ui/text.h"
#include "../ui/screen.h"
#include "../ui/footer.h"
#include "../ui/panel.h"
#include "../input.h"
#include "../keyboard/keyboard.h"
#include "../rtc/rtc.h"
#include "../editor/settings.h"
#include "../editor/state.h"
#include "../editor/text_buffer.h"
#include "../ui/theme.h"
#include "../../build/modules/sdk.h"

#define FR_NO_FILE        4 // FRESULT (src/fatfs/lib/ff.h), defined locally like src/app/dialogs.c
#define FR_NO_PATH        5
#define FR_INVALID_OBJECT 9
#define FR_LOCKED         16
#define MENU_LINES ((BUFFER_SIZE - (TB_ROWS + 2) * TB_STRIDE) / BOX_STRIDE) // box text stays inside tile_buffer

unsigned char module_busy;
unsigned int module_entry;
unsigned char module_status;
extern unsigned char fs_LoadModule(const char* path, unsigned char id); // src/fatfs/fatfs.c
extern unsigned char ModuleSwap(unsigned char operation); // 0 when the copy read back
extern unsigned char ModuleSwapRAM(unsigned char operation);
extern unsigned int module_fail; // runtime.asm: operation and block of the first copy that never read back
extern unsigned char module_wide; // fs_LoadModule: a wide module's pages after the first (0 for others)
extern unsigned int tb_read_pos; // src/editor/text_buffer.asm
extern unsigned int tb_Read(unsigned char* buffer, unsigned int size); // from tb_read_pos, returns bytes copied
extern unsigned char ModuleEnter(void);
extern void ModuleAbort(unsigned char status); // runtime.asm: back out of the module, ModuleEnter returns status
extern unsigned int module_retries; // runtime.asm: block copies made again since RunModule started
extern void ModulePanic(void); // resident error screen; never returns to damaged module state (it records the failure)
extern unsigned char module_id; // runtime.asm: the module RunModule runs
extern unsigned char fs, save_file; // src/fatfs/fatfs.c: FatFs's volume and the loader's file (ModStat gives their addresses)
extern unsigned long sd_sector; // src/fatfs/sd.asm
extern unsigned char sd_ReadSector(unsigned char* buffer);
extern unsigned char buffer[512]; // synchronous scratch; no module file services
extern void SetWindowBlock(unsigned int block);
#define WINDOW_BLOCK (*(volatile unsigned int*)0xBD02)
#define INTERRUPT_ENABLE (*(volatile unsigned char*)0xFFFF) // rIE
#define IEF_LCD_ONLY 0x02 // IEF_STAT
#define WINDOW ((const unsigned char*)0xBE00u)

// Wide modules (MODULE_FORMAT_WIDE) also take MODULE_PAGE2, maybe MODULE_PAGE3, and the
// editor's WRAMX buffers, which come back before HideBox needs them.
// A restore that never read back: record it in PSRAM, then stop on a resident error screen.
static void Unrecoverable(void) {
  SetWindowBlock(MODULE_FAIL_BLOCK);
  ((unsigned char*)WINDOW)[0] = 'M';
  ((unsigned char*)WINDOW)[1] = 'F';
  ((unsigned char*)WINDOW)[2] = ((unsigned char*)&module_fail)[0];
  ((unsigned char*)WINDOW)[3] = ((unsigned char*)&module_fail)[1];
  ModulePanic();
}

#define PROGRESS_FRAMES 300 // ModProgress draws at most every 5 s: each costs about 30 frames on DMG
static unsigned int progress_at; // render_frames when the module started or ModProgress last drew
static unsigned char module_ie; // RunModule: the interrupts outside the module (a wide one runs with the LCD's only)
unsigned char file_level; // ModFile/ModLoad: the folder level (characters of file_dir) that found the first one
// (ASM.MOD's project.gbp: BuildFile reads it after), tried first; 0xFF none yet
// ModStat's counts, from RunModule's start: frames (as render_frames moves, which wraps after 18
// minutes: counted at least every ModProgress), those spent finding and reading files, the files
unsigned long module_frames;
static unsigned int frames_at;
const char* module_loading; // ModFile/ModLoad: the name of the file being read, for module_progress; else 0
static unsigned char module_aborted; // ModProgress: a copy failed, the module was stopped (ModuleAbort)
static unsigned char buffers_live; // and the editor's buffers stayed in WRAMX (their backup may be partial)
static void CountFrames(void) {
  module_frames += (unsigned int)(render_frames - frames_at);
  frames_at = render_frames;
}
unsigned char RunModule(const char* path, unsigned char id) {
  unsigned char result, pages = 0, buffers = 0, i, ie; // pages backed up (each is restored), the buffers saved
  unsigned int window = WINDOW_BLOCK; // modules may move it
  if (module_busy) return FR_LOCKED;
  module_busy = 1;
  module_id = id;
  module_fail = 0;
  module_retries = 0;
  if (id != MODULE_LINK && id != MODULE_ASM) module_frames = 0; // BUILD's go on from its first (the box, build.log)
  frames_at = render_frames;
  module_aborted = buffers_live = 0;
  module_loading = 0;
  file_level = 0xFF;
  result = fs_LoadModule(path, id);
  if (!result) {
    for (i = 0; i <= module_wide && !result; ++i) { // the first page, then a wide module's others
      if (ModuleSwap(i << 2)) result = MODULE_ERR_VERIFY; // backup unreadable: that page is untouched
      else {
        ++pages;
        if (ModuleSwap(i << 2 | 1)) result = MODULE_ERR_VERIFY; // partly installed: restored below
      }
    }
    if (!result && module_wide) {
      if (ModuleSwapRAM(0)) result = MODULE_ERR_VERIFY; // the buffers are intact
      else buffers = 1;
    }
    if (!result) {
      // A wide module can't draw or read input, so only the LCD interrupt (the screen's
      // layout) stays on: no VBlank (sprite DMA, pad latch) and no keyboard
      module_ie = ie = INTERRUPT_ENABLE;
      progress_at = render_frames;
      if (module_wide) INTERRUPT_ENABLE = ie & IEF_LCD_ONLY;
      if (id == MODULE_BROWSER || id == MODULE_SEARCH) module_busy = 2; // its list, once loaded: clicks are the browser's, no BUSY, the SGB log flushes
      module_status = ModuleEnter();
      module_busy = 1;
      INTERRUPT_ENABLE = ie;
      if (module_aborted) result = MODULE_ERR_COPY;
    }
    if (buffers && !buffers_live && ModuleSwapRAM(2)) Unrecoverable(); // never run on state that didn't come back
    while (pages > 1) if (ModuleSwap(--pages << 2 | 2)) Unrecoverable();
    HideBox(); // remove any modal state before restoring the page
    if (pages && ModuleSwap(2)) Unrecoverable();
    SetWindowBlock(window);
  }
  module_context = 0;
  module_progress = 0;
  module_busy = 0;
  return result;
}

// text and the failed copy as operation:block (ModuleSwap's operation, 32 and up for ModuleSwapRAM's)
void ShowFailure(unsigned int text) {
  char line[LANG_MAX + 8], *end;
  unsigned char op = ((unsigned char*)&module_fail)[0];
  end = PutStr(line, S_PART(text, 0));
  end = PutStr(PutNumber(end, op), S_PART(text, 1));
  PutStr(PutNumber(end, ((unsigned char*)&module_fail)[1]), S_PART(text, 2));
  ShowMessage(line);
}
// after a restart for a restore that never read back: says so once (main.c)
#define CRASH_RECORD 24 // ModulePanic's bytes
#define CRASH_COPY 400 // where in buffer they wait for CrashLog (src/fatfs/fatfs.c, page 14)
extern void CrashLog(void);
void ShowModuleRestart(void) {
  unsigned char* w = (unsigned char*)WINDOW;
  unsigned int saved = WINDOW_BLOCK;
  unsigned char found, saved_n;
  SetWindowBlock(MODULE_FAIL_BLOCK);
  found = w[0] == 'M' && w[1] == 'F';
  if (found) {
    ((unsigned char*)&module_fail)[0] = w[2];
    ((unsigned char*)&module_fail)[1] = w[3];
    for (saved_n = 0; saved_n < CRASH_RECORD; ++saved_n) buffer[CRASH_COPY + saved_n] = w[saved_n];
    w[0] = 0;
  }
  SetWindowBlock(saved);
  if (!found) return;
  CrashLog();
  ShowFailure(((unsigned char*)&module_fail)[0] == 0xFE ? S_MODULE_CRASHED : S_RESTORE_FAILED); // (its code: FE an RST $38)
}


void ShowModuleError(unsigned char result) {
  if (result == FR_NO_FILE || result == FR_NO_PATH) ShowMessage(Str(S_MODULE_MISSING));
  else if (result == FR_INVALID_OBJECT) ShowMessage(Str(S_MODULE_DAMAGED));
  else if (result == MODULE_ERR_ABI) ShowMessage(Str(S_MODULE_NEWER_OS));
  else if (result == MODULE_ERR_VERIFY) ShowFailure(S_MODULE_LOAD_FAILED);
  else if (result == MODULE_ERR_COPY) ShowFailure(S_MODULE_COPY_FAILED);
  else ShowError(result, S_MODULE_MISSING);
}

// Copy while the module is still mapped; paged render functions must never see
// a pointer into its code/data. Interrupts do not use the filesystem buffer.
static void Marshal(const char* text, unsigned char limit) {
  unsigned char i = 0;
  while (i < limit && text[i]) { buffer[i] = text[i]; ++i; }
  buffer[i] = 0;
}

unsigned char ModuleAPIVersion(void) { return MODULE_ABI; }
void ModuleAPIRow(unsigned char row, const char* text) {
  if (row == TB_ROWS - 1) row = screen_rows - 1;
  if (row >= screen_rows) return;
  Marshal(text, screen_stride);
  if (row == screen_rows - 1) FooterDraw(row, 0, (char*)buffer);
  else DrawRow(row, 0, (char*)buffer);
}
unsigned char ModuleAPIFrame(void) {
  EditorDraw();
  WaitFrame();
  return PadPressed();
}
unsigned int ModuleAPIEvent(void) { return KBPopEvent(); }
void ModuleAPIListen(void) { KBListen(); }
void ModuleAPIKeyboard(ModuleKeyboard* state) {
  state->type = kb_type;
  state->write = kb_buffer_write;
  state->bytes = kb_interrupt_count;
  state->errors = kb_error_count;
}
unsigned int ModuleAPIScan(unsigned char index) {
  index &= 63;
  return kb_scan_code_buffer[index] | ((unsigned int)kb_error_buffer[index] << 8);
}
void ModuleAPIBox(const char* text) {
  Marshal(text, 19);
  ShowBusy((char*)buffer);
}
void ModuleAPIHideBox(void) { HideBox(); }
unsigned char ModuleAPIClock(ModuleClock* clock) {
  ClockDate local;
  unsigned char i, result;
  for (i = 0; i < sizeof(local); ++i) ((unsigned char*)&local)[i] = 0;
  result = ClockRead(&local);
  for (i = 0; i < sizeof(local); ++i) ((unsigned char*)clock)[i] = ((unsigned char*)&local)[i];
  return result;
}

// ABI 2: row MOD_HEADER or MOD_STATUS draws on the bars
// (copied to the stack, not buffer: the file browser's directory marks are there, BROWSER.MOD draws between
// its ModEntry reads)
void ModuleAPIText(unsigned char row, unsigned char col, const char* text) {
  char copy[MAX_ROW_STRIDE + 1];
  unsigned char i = 0;
  if (row == MOD_HEADER) row = HEADER_LINE;
  else if (row == MOD_STATUS) row = STATUS_LINE;
  else if (row >= MOD_FIELD) { // the panel's text fields (src/ui/panel.h)
    if ((unsigned char)(row - MOD_FIELD) >= FIELD_ROWS) return;
    row += tb_rows - MOD_FIELD;
  }
  if (row > STATUS_LINE || col >= screen_stride) return; // text rows and both bars
  while (i < screen_stride && text[i]) { copy[i] = text[i]; ++i; }
  copy[i] = 0;
  DrawRow(row, col, copy);
}
// ABI 18: text's width in the variable width font (the bars' and the fields'), 4 a character at 512x448
unsigned char ModuleAPIWidth(const char* text) {
  unsigned char width = 0;
  if ((panel_state & PANEL_INLINE) && font == FONT_MONO && !screen_cells) {
    while (*text++) width += 8;
    return width;
  }
  return RenderTextWidth(text);
}
unsigned char ModuleAPIKey(void) {
  EditorDraw();
  return MenuKey();
}
// count lines of BOX_STRIDE chars, selected 0xFF for no highlight
void ModuleAPIMenu(const char* lines, unsigned char count, unsigned char selected) {
  char* dest;
  unsigned char row, col;
  if (count > MENU_LINES) count = MENU_LINES;
  for (row = 0; row < count; ++row) {
    dest = BoxLine(row);
    for (col = 0; col < BOX_STRIDE; ++col) dest[col] = *lines++;
    BoxCommit(row);
  }
  OpenBox(count);
  render_box_sel = selected < count ? selected + 1 : 0xFF;
}
unsigned char ModuleAPIClockSet(const ModuleClock* clock) {
  ClockDate local;
  unsigned char i;
  for (i = 0; i < sizeof(local); ++i) ((unsigned char*)&local)[i] = ((const unsigned char*)clock)[i];
  return ClockWrite(&local);
}

// ABI 3
// Bytes of EDITOR.DAT (offset from its first block); 1 if it isn't loaded or the range is outside it.
// DATA_HELP's blocks come from the loaded language's help (LANG_HELP) instead.
#define HELP_START (DATA_HELP * 512u)
#define HELP_END ((DATA_HELP + 4) * 512u)
unsigned char ModuleAPIData(unsigned int offset, char* dest, unsigned char length) {
  unsigned int saved = WINDOW_BLOCK, block = 0xFFFF, at, base = DATA_BLOCK;
  unsigned char i;
  if (!data_loaded || offset > DATA_BLOCKS * 512u - length) return 1;
  if (offset >= HELP_START && offset < HELP_END && lang_count) {
    if (offset > HELP_END - length) return 1;
    offset -= HELP_START;
    base = LANG_BLOCK + LANG_HELP;
  }
  for (i = 0; i < length; ++i) {
    at = offset + i;
    if ((at >> 9) != block) SetWindowBlock(base + (block = at >> 9));
    dest[i] = WINDOW[at & 511];
  }
  SetWindowBlock(saved);
  return 0;
}
void ModuleAPIScroll(unsigned char down) { ScrollRows(down); }
void ModuleAPIDraw(void) { EditorDraw(); }
// the theme in the settings block (src/ui/theme.asm), which THEME.MOD edits, on screen now; redraw:
// its looks changed, so every row is drawn again. Returns theme (1: dark)
unsigned char ModuleAPITheme(unsigned char redraw) {
  ThemeApply();
  if (redraw) EditorRedraw();
  return theme;
}

// ABI 4
// up to MODULE_SOURCE_CHUNK bytes of the text buffer from pos, returns how many (0 past the end)
unsigned char ModuleAPISource(unsigned int pos, char* dest) {
  unsigned int saved = WINDOW_BLOCK, n; // the text buffer selects its blocks with the low byte only
  SetWindowBlock(TB_PSRAM_HIGH << 8);
  tb_read_pos = pos;
  n = tb_Read((unsigned char*)dest, MODULE_SOURCE_CHUNK);
  SetWindowBlock(saved);
  return (unsigned char)n;
}
// ModuleAPIFar is in runtime.asm: wide modules' cross-page thunks

// ABI 5 and 7: ASM.MOD's files, read whole into PSRAM. The path is tried relative to the document's folder, then to each folder above it (RGBDS resolves
// includes from where it runs, usually a project's root: "src/x.inc" from src/main.asm), then
// its base name in the document's folder. A build's files mostly resolve from one folder, so
// the one that worked last is tried first.
// FileTry and FileSearch: 0 read, 1 not there or unreadable, 2 too big
// The path goes in buffer's upper half, not on the stack: a progress draw from inside the read
// (fs_LoadFile) is the deepest the stack gets, and with the path on it, it ran past stack_top into
// module_wide. The draw's text uses buffer's first 80 bytes; FatFs doesn't use buffer (FF_FS_TINY).
#define FILE_PATH ((char*)buffer + 256)
typedef char file_path_fits[PATH_SIZE + FS_NAME_SIZE <= 256 ? 1 : -1];
static unsigned char FileTry(unsigned char n, const char* name, ModuleLoad* load) { // the folder's first n characters, "/", name
  char* full = FILE_PATH; // name is in the module's WRAMX BSS, readable throughout
  const char* dir = module_dir ? module_dir : file_dir;
  unsigned char i;
  for (i = 0; i < n; ++i) full[i] = dir[i];
  full[i++] = '/';
  module_loading = full + i; // the progress box names it (full is the host's: the module's BSS may be swapped out)
  while (*name) {
    if (i == PATH_SIZE + FS_NAME_SIZE - 1) { module_loading = 0; return 1; }
    if ((full[i++] = *name++) == '/') module_loading = full + i;
  }
  full[i] = 0;
  i = FileLoadFile(full, load);
  module_loading = 0;
  return i;
}
// Compiler-generated runtime/include paths name the OS namespace from SD root.
// Keep this legacy spelling working without enabling general ancestor fallback.
static unsigned char SystemPath(const char* name) {
  unsigned char i;
  for (i = 0; i < 7; ++i) if (name[i] != "GBCSYS/"[i]) return 0;
  return 1;
}
extern unsigned char build_c; // bit 1: an explicit project build stays in its selected root
unsigned char FileSearch(const char* path, ModuleLoad* load) { // also build.c's (is there a project.gbp?)
  const char *base = path, *p, *dir = module_dir ? module_dir : file_dir;
  unsigned char n = 0, end, result;
  while (dir[n]) ++n;
  end = n;
  if (build_c & 2) {
    file_level = n;
    return FileTry(*path == '/' || SystemPath(path) ? 0 : n, path, load);
  }
  if (file_level <= end && (result = FileTry(file_level, path, load)) != 1) return result;
  while (1) {
    if (n != file_level && (result = FileTry(n, path, load)) != 1) {
      if (file_level == 0xFF) file_level = n;
      return result;
    }
    if (!n) break;
    while (n && dir[--n] != '/'); // up a folder
  }
  for (p = path; *p; ++p) if (*p == '/') base = p + 1;
  return base != path ? FileTry(end, base, load) : 1;
}
// ModFile: into PSRAM from block; the length, 0 if it can't be read, 0xFFFF if it's 64 KiB or more
unsigned int ModuleAPIFile(const char* path, unsigned int block) {
  ModuleLoad load;
  unsigned char result;
  load.block = block;
  load.blocks = 128;
  result = FileSearch(path, &load);
  return result ? result == 2 ? 0xFFFF : 0 : (unsigned int)load.size;
}
// ABI 7: the same search for a file of any size: into load->blocks blocks from load->block;
// load->size gets its size. 0 if it's there, 1 if it can't be read, 2 if it doesn't fit.
unsigned char ModuleAPILoad(const char* path, ModuleLoad* load) {
  ModuleLoad here; // the module's is in WRAMX
  unsigned char result;
  here.block = load->block;
  here.blocks = load->blocks;
  result = FileSearch(path, &here);
  load->size = here.size;
  return result;
}

// ABI 6: HEXVIEW.MOD
// up to MODULE_SOURCE_CHUNK bytes of the file the host opened with FileViewOpen, from offset;
// returns how many (0 past the end)
unsigned char ModuleAPIRead(unsigned long offset, char* dest, unsigned char length) {
  unsigned char n, i;
  if (length > MODULE_SOURCE_CHUNK) length = MODULE_SOURCE_CHUNK;
  view_pos = offset;
  n = (unsigned char)FileViewRead(length);
  for (i = 0; i < n; ++i) dest[i] = buffer[i];
  return n;
}
// screen_stride tile_attrs (STYLE_* << 4 | width) for a text row, drawn as styled text while
// render_text is set (the host sets it and the font). A width of 0 is the char's in its style's look
// (ModText the row first): a theme's bold and code font
void ModuleAPIStyle(unsigned char row, const char* styles) {
  unsigned char *dest, *chars;
  unsigned char i, s;
  if (row >= tb_rows) return;
  dest = AttrAddress(row);
  chars = tile_buffer + (unsigned int)(dest - tile_attrs);
  for (i = 0; i < screen_stride; ++i) {
    s = styles[i];
    if (!(s & STYLE_WIDTH) && screen_rows == TB_ROWS) s |= ThemeWidth(chars[i], s);
    dest[i] = s;
  }
}
// selects columns first to end (exclusive) of a text row and nothing else on the text rows (0xFF: none);
// row | MOD_SPAN: that row's other selection too (render_spans' first, as the editor's kept ones)
void ModuleAPISelect(unsigned char row, unsigned char first, unsigned char end) {
  unsigned char i, at;
  if (row != 0xFF && (row & MOD_KEEP)) { // (a row below MOD_KEEP: never with MOD_SPAN)
    at = (render_text_top + (row & (unsigned char)~MOD_KEEP)) << 1;
    render_sel[at] = first;
    render_sel[at + 1] = end;
    return;
  }
  if (row != 0xFF && (row & MOD_SPAN)) {
    render_spans[0] = render_text_top + (row & (unsigned char)~MOD_SPAN);
    render_spans[1] = first;
    render_spans[2] = end;
    return;
  }
  for (i = 0; i < RENDER_SPANS * 3; ++i) render_spans[i] = 0xFF;
  for (i = 0; i < tb_rows; ++i) {
    at = (render_text_top + i) << 1;
    render_sel[at] = i == row ? first : 0;
    render_sel[at + 1] = i == row ? end : 0;
  }
}
// TB_COLS tiles of 2bpp (16 bytes each) drawn as they are over a text row, which keeps them
// until it changes; the host calls EditorRedraw after (RenderRawRow)
// (row | THEME_TILES: TB_COLS GBC palette numbers follow them, the theme's palettes)
void ModuleAPITiles(unsigned char row, const unsigned char* tiles) {
  unsigned char themed = row & THEME_TILES;
  row &= (unsigned char)~THEME_TILES;
  if (row >= tb_rows) return;
  if (screen_rows != TB_ROWS) { DrawRow(row, 0, "RAW TILES: USE GB MODE"); return; }
  EditorDraw(); // the row's text first, so drawing it later doesn't cover the tiles
  if (themed) raw_palettes = tiles + TB_COLS * 16;
  RenderRawRow(render_text_top + row, tiles);
  raw_palettes = 0;
}

// ABI 13: ModBackground is ModuleAPIBackground in src/ui/render.asm

// ABI 8: text in the busy box (a line at each '\n', wrapped at 19 characters), if 5 s have passed
// since the module started or last drew (call it often: the rest return at once); 0 for
// the host's own text from the module's context (module_progress). A wide module's BSS is on the
// editor's buffers: it's held in PSRAM while they come back to draw it.
void (*module_progress)(char* text); // RunModule's caller sets it for ModProgress(0)
static void Abort(void) {
  module_aborted = 1;
  ModuleAbort(0);
}
// A copy that fails here stops the module (ModuleAbort): restarting the device instead has left
// the screen frozen on hardware. Also called between the sectors of ModFile and ModLoad's reads.
void ModuleAPIProgress(const char* text) {
  CountFrames();
  if ((unsigned int)(render_frames - progress_at) < PROGRESS_FRAMES) return; // a build that ends soon never draws
  if (text) Marshal(text, 80);
  else if (module_progress) module_progress((char*)buffer); // before the swap: the context may be in the BSS
  else return;
  if (module_wide) {
    if (ModuleSwapRAM(4)) return; // not held: nothing drawn, the module goes on
    if (ModuleSwapRAM(2)) { // the buffers didn't come back: the module's BSS does
      if (ModuleSwapRAM(6)) Abort(); // nor that: the buffers' backup is whole
      return;
    }
    INTERRUPT_ENABLE = module_ie; // drawing waits for VBlank
  }
  OpenBox(BoxText(0, (char*)buffer));
  EditorDraw(); // the renderer uses CPU copies throughout wide module execution
  if (module_wide) {
    INTERRUPT_ENABLE = module_ie & IEF_LCD_ONLY;
    if (ModuleSwapRAM(0)) { // the buffers stay where they are
      buffers_live = 1;
      Abort();
    }
    if (ModuleSwapRAM(6)) Abort(); // never run on state that didn't come back
  }
  progress_at = render_frames;
}

// ABI 10: ModStat (MODULE_STAT_*)
unsigned int Seconds(unsigned long frames) { // 60 a second: the Game Boy's 59.7 makes it 0.5% slow
  unsigned int seconds = 0;
  for (; frames >= 3600; frames -= 3600) seconds += 60;
  for (; (unsigned int)frames >= 60; frames -= 60) ++seconds;
  return seconds;
}
// MODULE_STAT_*: in asm, FIXED is full (SDCC's long compares and returns took ~240 bytes). A long is
// returned in DEBC. STOP is the build's check (StopPoll).
unsigned long ModuleAPIStat(unsigned char which) __naked {
  (void)which;
  __asm
    push af
    call _CountFrames
    pop af
    or a, a                 ;// MODULE_STAT_SECONDS
    jr z, .seconds
    dec a                   ;// MODULE_STAT_FRAMES
    jr z, .frames
    ld de, 0
    ld bc, _doc_large
    dec a                   ;// MODULE_STAT_LARGE
    ret z
    ld bc, _fs
    sub a, 2                ;// MODULE_STAT_FS
    ret z
    ld bc, _save_file
    dec a                   ;// MODULE_STAT_FILE
    ret z
    ld bc, _render_box_top
    dec a                   ;// MODULE_STAT_BOX
    ret z
    dec a                   ;// MODULE_STAT_ROWS
    jr z, .rows
    dec a                   ;// MODULE_STAT_STOP
    jr z, .stop
    ld hl, _module_retries  ;// MODULE_STAT_RETRIES, and the rest
    ld a, [hl+]
    ld c, a
    ld b, [hl]
    ret
.rows:
    ld a, [_tb_rows]
    ld c, a
    ld b, d
    ret
.stop:
    ld a, [_module_wide]    ;// 0 for a wide module: its interrupts are the LCD's only (no frame, no keys)
    or a, a
    ld a, 0
    call Z, _StopPoll
    ld c, a
    ld b, 0
    ld d, b
    ld e, b
    ret
.seconds:
    call .frames
    call _Seconds
    ld de, 0
    ret
.frames:
    ld hl, _module_frames
    ld a, [hl+]
    ld c, a
    ld a, [hl+]
    ld b, a
    ld a, [hl+]
    ld e, a
    ld d, [hl]
    ret
  __endasm;
}
// ABI 10: ModSector, a card sector into PSRAM block (ASM.MOD's build.cache reads files by their
// clusters); 0 if it was read
unsigned char ModuleAPISector(unsigned long sector, unsigned int block) {
  unsigned int window = WINDOW_BLOCK;
  unsigned char result;
  SetWindowBlock(block);
  sd_sector = sector;
  result = sd_ReadSector((unsigned char*)WINDOW);
  SetWindowBlock(window);
  return result;
}

// ABI 9
// string id (or an S_PART piece) of the loaded language at dest, and a 0; returns the 0's address
char* ModuleAPIString(char* dest, unsigned int id) { return PutStr(dest, id); }
