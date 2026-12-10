// Shared console storage and row rendering for TERMINAL and TERMREAD.
#ifndef FATPAK_TERMINAL_CONSOLE_H
#define FATPAK_TERMINAL_CONSOLE_H
#include "../../build/modules/sdk.h"
#include "../../src/browser/browse.h"
#include "../../src/browser/terminal.h"
#include "../../src/ui/panel.h"
#include "../lib/field.h"
#include "../lib/psram.h"

// Builtins without a host action (Command()); TERMTOOL's shell page runs some.
#define COMMAND_HELP 9
#define COMMAND_PWD 10
#define COMMAND_CD 11
#define COMMAND_CLEAR 12
#define COMMAND_HISTORY 13
#define COMMAND_ECHO 30 // past the TERMINAL_* actions the command table also holds
#define COMMAND_SOURCE 31
#define COMMAND_GIT 32 // GIT.MOD reads the whole line (state.history[0])

// A running script (source file), in FIND_BLOCK after FIND.MOD's two texts: a
// flag, the line number (2 bytes), the next line's offset (4), the typed line's
// rest (it runs after the script), then the script's path. state.sequence
// holds SCRIPT_MARK while the next line comes from the file.
#define SCRIPT_OFFSET 256
#define SCRIPT_LINE (SCRIPT_OFFSET + 1)
#define SCRIPT_POSITION (SCRIPT_OFFSET + 3)
#define SCRIPT_REST (SCRIPT_OFFSET + 7)
#define SCRIPT_PATH (SCRIPT_REST + FIELD_MAX + 1)
#define SCRIPT_MARK '\n'
typedef char ScriptFitsBlock[SCRIPT_PATH + PATH_SIZE <= 512 ? 1 : -1];

#define LINES 16
#define WIDTH 64
#define HISTORY 1

// 32 bits on both: the native tests keep the device's block layout.
#ifdef HOST_TEST
typedef unsigned int TerminalRows;
#else
typedef unsigned long TerminalRows;
#endif
typedef struct {
  char cwd[PATH_SIZE];
  char browser[PATH_SIZE]; // browser return path, retained across command-module handoffs
  Field input;
  char history[HISTORY][FIELD_MAX + 1];
  unsigned char histories, next, count, options;
  TerminalRows total, saved, cleared;
  unsigned int history_count, history_next, recalled;
  unsigned char spool, storage_error, history_valid;
  unsigned int invocation;
  unsigned char last_status;
  // The rest of a ; && || line, from its next operator. TERMINAL runs it
  // without waiting for a key; TERMTOOL's history page takes the next command.
  char sequence[FIELD_MAX + 1];
} TerminalState;
// A command's redirection (termredirect.c), after the state, also natively
// (wider ints). mode: 0 none, 1 replace, 2 append. stage: ready, backup,
// install, remove backup, rollback, remove temp, done. Never overwrite
// recovery files from an old run.
typedef struct {
  char name[FIELD_MAX + 1];
  unsigned char mode, channel, stage, exists, error, invocation[2];
} TerminalRedirectState;
#define TERMINAL_REDIRECT_OFFSET 424
#define TERMINAL_RECURSIVE 4 // state.options: cp -r
#define TERMINAL_QUIET 64 // state.options: the whole line was echoed already
#define TERMINAL_OUTPUT_OFFSET 477 // the final 35 bytes hold partial command output
#define TERMINAL_OUTPUT_BYTES 35
typedef char TerminalStateFitsBlock[sizeof(TerminalState) <= TERMINAL_OUTPUT_OFFSET ? 1 : -1];

// TERMTOOL's pages share one copy in their common WRAMX BSS (it's full): the
// first page defines it. A page Saves before calling another, which loads.
#if defined(TERMINAL_STATE_OWNER) || defined(TERMINAL_STATE_SHARED)
#define state terminal_state
#ifdef TERMINAL_STATE_SHARED
extern TerminalState state;
#else
TerminalState state;
#endif
#else
static TerminalState state;
#endif
static BrowseContext* c;
static char path[PATH_SIZE];
static char line[WIDTH + 1];
static char piece[WIDTH];
static unsigned char rows, visible;
static unsigned long offset;

static char* Copy(char* d, const char* s) {
  while ((*d = *s++)) ++d;
  return d;
}
static unsigned char Equal(const char* a, const char* b) {
  while (*a && *a == *b) { ++a; ++b; }
  return *a == *b;
}
static unsigned char Length(const char* s) {
  unsigned char n = 0;
  while (s[n]) ++n;
  return n;
}
static char* Slot(unsigned char n) {
  Window(TERMINAL_BLOCK + 1 + (n >> 3));
  return (char*)WINDOW + ((n & 7) << 6);
}
#include "terminal_storage.h"

static void Save(unsigned char load) {
  unsigned int i;
  unsigned char* p = (unsigned char*)&state;
  if (!load) Flush();
  Window(TERMINAL_BLOCK);
  for (i = 0; i < sizeof(state); ++i)
    if (load) p[i] = WINDOW[i];
    else WINDOW[i] = p[i];
}

// One printable segment, wrapped to the ordinary screen's pixel width.
static unsigned char Segment(const char* text) {
  unsigned char n, ch, width = c->stride > 32 ? 30 : c->stride - 2;
  char measured[WIDTH]; // ModWidth maps the font page: its text must survive that swap.
  n = 0;
  while (text[n] && n < width) {
    ch = text[n];
    piece[n] = ch < 32 || ch >= 127 ? '?' : ch;
    measured[n] = piece[n];
    measured[n + 1] = 0;
    if (n && ModWidth(measured) > TB_WIDTH - 8) break;
    ++n;
  }
  piece[n] = 0;
  return n;
}

#ifdef TERMINAL_READER
static unsigned char remaining, cancelled;
static void Draw(void);
static unsigned char Page(void) {
  unsigned char key, pad;
  unsigned int event;
  Draw();
  ModString(line, S_TERMINAL_PAGE_HINT);
  ModText(MOD_STATUS, 1, line);
  while (1) {
    pad = ModFrame();
    event = ModEvent();
    key = (unsigned char)event;
    if (!key) key = pad & PADF_A ? KEY_ENTER : pad & PADF_B ? KEY_BACKSPACE :
      pad & PADF_START ? KEY_MENU : pad & PADF_DOWN ? KEY_DOWN : KEY_NONE;
    if ((event >> 8) & KB_MOD_CTRL) {
      if ((key | 0x20) == 'c') { cancelled = 1; return 0; }
      continue;
    }
    if (key == KEY_ESCAPE) key = KEY_MENU;
    if (key == KEY_ENTER || key == ' ' || key == KEY_DOWN || key == KEY_PAGE_DOWN || key == KEY_RIGHT) break;
    if (key == KEY_MENU) c->result = 2; // Start opens the terminal menu after cancelling this command.
    if (key == KEY_BACKSPACE || key == 'q' || key == KEY_MENU) { cancelled = 1; return 0; }
  }
  remaining = rows > LINES ? LINES : rows - 1;
  return 1;
}
#endif

// Control bytes in filenames cannot become renderer markup.
static unsigned char Print(const char* text) {
  unsigned char n, ch;
  char* dest;
#ifdef TERMINAL_READER
  char held[WIDTH + 1]; // Page redraws the shared line buffer before this row is appended.
  Copy(held, text);
  text = held;
#endif
  do {
#ifdef TERMINAL_READER
    if (!remaining && !Page()) return 0;
    --remaining;
#endif
    if (state.spool && state.total - state.saved == LINES) Flush();
    n = Segment(text);
    text += n;
    dest = Slot(state.next);
    for (ch = 0; ch < n; ++ch) dest[ch] = piece[ch];
    dest[n] = 0;
    ++state.total;
    state.next = (state.next + 1) & (LINES - 1);
    if (state.count < LINES) ++state.count;
  } while (*text);
  offset = 0;
  return 1;
}

#if defined(TERMINAL_PROMPT) || defined(TERMINAL_READER)
static void Draw(void) {
  unsigned char row, n, i, at, prompt_rows = 0, first, last, lo, hi, caret;
#ifdef TERMINAL_PROMPT
  unsigned long count = state.spool ? state.total : state.count;
#else
  unsigned long count = state.count;
#endif
  for (i = 0; i < WIDTH - 2 && state.cwd[i]; ++i)
    line[i] = (unsigned char)state.cwd[i] < 32 || (unsigned char)state.cwd[i] >= 127 ? '?' : state.cwd[i];
  if (state.cwd[i]) line[i++] = '~';
  if (!i) line[i++] = '/';
  line[i] = 0;
  ModText(MOD_HEADER, 1, line);
#ifdef TERMINAL_READER
  ModString(path, S_TERMINAL_MORE);
  caret = 0xFF;
  first = last = 0;
#else
  // One editable range. The trailing blank gives an end-of-line sprite room.
  Copy(Copy(path, ">"), state.input.text);
  at = state.input.length + 1;
  path[at++] = ' ';
  path[at] = 0;
  caret = state.input.caret + 1;
  first = (state.input.caret < state.input.anchor ? state.input.caret : state.input.anchor) + 1;
  last = (state.input.caret > state.input.anchor ? state.input.caret : state.input.anchor) + 1;
#endif
  for (at = 0; path[at]; at += Segment(path + at)) ++prompt_rows;
  ModSelect(0xFF, 0, 0xFF);
  n = visible = rows - prompt_rows;
  if (offset + n > count) offset = count > n ? count - n : 0;
  if (n > count) n = count;
#ifdef TERMINAL_PROMPT
  if (state.spool && !offset && count - state.cleared < n) n = count - state.cleared;
#endif
  for (row = 0; row < rows; ++row) {
    line[0] = 0;
    if (row < n) {
      StoredRow(count - n - offset + row);
    }
    ModText(row, 0, line);
  }
  at = 0;
  while (path[at]) {
    i = Segment(path + at);
    ModText(n, 0, piece);
    lo = first > at ? first : at;
    hi = last < at + i ? last : at + i;
    if (lo < hi) ModSelect(n | MOD_KEEP, lo - at, hi - at);
    if (caret >= at && caret < at + i) ModCaret(n, caret - at);
    ++n;
    at += i;
  }
}

#endif

#endif
