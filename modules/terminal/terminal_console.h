// Shared console storage and row rendering for TERMINAL and TERMREAD.
#ifndef FATPAK_TERMINAL_CONSOLE_H
#define FATPAK_TERMINAL_CONSOLE_H
#include "../../build/modules/sdk.h"
#include "../../src/browser/browse.h"
#include "../../src/browser/terminal.h"
#include "../../src/ui/panel.h"
// A typed line's characters, in the terminal's modules and GIT.MOD (FIND's and SEARCH's fields
// keep 40). Fields here are that long: field.h takes FIELD_MAX from here.
#define TERMINAL_LINE 120
#define TERMINAL_WORD 40 // a word completion or a redirection works on
#define FIELD_MAX TERMINAL_LINE
#include "../lib/field.h"
#include "../lib/psram.h"
#include <stddef.h>

// Builtins without a host action (Command()); TERMTOOL's shell page runs some.
#define COMMAND_HELP 9
#define COMMAND_PWD 10
#define COMMAND_CD 11
#define COMMAND_CLEAR 12
#define COMMAND_HISTORY 13
#define COMMAND_ECHO 30 // past the TERMINAL_* actions the command table also holds
#define COMMAND_SOURCE 31
#define COMMAND_GIT 32 // GIT.MOD reads the whole line (lines.history)

// A running script (source file), in FIND_BLOCK after FIND.MOD's two texts: a
// flag, the line number (2 bytes), the next line's offset (4), the typed line's
// rest (it runs after the script), then the script's path. lines.sequence
// holds SCRIPT_MARK while the next line comes from the file.
#define SCRIPT_OFFSET 256
#define SCRIPT_LINE (SCRIPT_OFFSET + 1)
#define SCRIPT_POSITION (SCRIPT_OFFSET + 3)
#define SCRIPT_REST (SCRIPT_OFFSET + 7)
#define SCRIPT_PATH (SCRIPT_REST + TERMINAL_LINE + 1)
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
  unsigned char histories, next, count, options;
  TerminalRows total, saved, cleared;
  unsigned int history_count, history_next, recalled;
  unsigned char spool, storage_error, history_valid;
  unsigned int invocation;
  unsigned char last_status;
} TerminalState;
// The lines, in TERMINAL_LINE_BLOCK (the state block has no room for them at TERMINAL_LINE).
// sequence: the rest of a ; && || line, from its next operator; TERMINAL runs it without waiting
// for a key, TERMTOOL's history page takes the next command. A module keeps in WRAM only what it
// uses (Save copies it): TERMINAL_LINES_ALL (TERMTOOL), TERMINAL_LINES_NONE (TERMREAD, GIT.MOD:
// they read the block), or else the input alone; it's first, so that's a prefix of the block.
typedef struct {
  Field input;
  char history[TERMINAL_LINE + 1]; // the last command, as typed
  char sequence[TERMINAL_LINE + 1];
} TerminalLines;
#define LINE_HISTORY offsetof(TerminalLines, history)
#define LINE_SEQUENCE offsetof(TerminalLines, sequence)
typedef char TerminalLinesFitBlock[sizeof(TerminalLines) <= 512 ? 1 : -1];
// A command's redirection (termredirect.c), after the state, also natively
// (wider ints). mode: 0 none, 1 replace, 2 append. stage: ready, backup,
// install, remove backup, rollback, remove temp, done. Never overwrite
// recovery files from an old run.
typedef struct {
  char name[TERMINAL_WORD + 1];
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
#if defined(TERMINAL_LINES_ALL) || defined(HOST_TEST) // the native tests build several modules as one
typedef TerminalLines TerminalHeld;
#else
typedef struct { Field input; } TerminalHeld;
#endif
#if !defined(TERMINAL_LINES_NONE) || defined(HOST_TEST)
#if defined(TERMINAL_STATE_OWNER) || defined(TERMINAL_STATE_SHARED)
#define lines terminal_lines
#ifdef TERMINAL_STATE_SHARED
extern TerminalHeld lines;
#else
TerminalHeld lines;
#endif
#else
static TerminalHeld lines;
#endif
#endif
static BrowseContext* c;
static char path[PATH_SIZE];
static char line[WIDTH + 1];
#if defined(TERMINAL_STATE_OWNER) || defined(TERMINAL_STATE_SHARED)
#define piece terminal_piece // one for TERMTOOL's pages: each fills and uses it within a call
#ifdef TERMINAL_STATE_SHARED
extern char piece[WIDTH];
#else
char piece[WIDTH];
#endif
#else
static char piece[WIDTH];
#endif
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

// n bytes between p and the window's start: into p when load, out of it otherwise. Assembly:
// SDCC's loop was 86 bytes.
#ifdef HOST_TEST
static void Move(unsigned char load, unsigned char* p, unsigned int n) {
  unsigned int i;
  for (i = 0; i < n; ++i)
    if (load) p[i] = WINDOW[i];
    else WINDOW[i] = p[i];
}
#else
static void Move(unsigned char load, unsigned char* p, unsigned int n) __naked {
  (void)load; (void)p; (void)n; // A, DE, the stack (the callee drops it)
  __asm
    ld hl, sp+2
    ld C, [hl] ;// capital: a page's #define c renames c
    inc hl
    ld b, [hl]
    ld hl, 0xBE00
    or a, a
    jr nz, .move
    ld h, d ;// out of p: HL p, DE the window
    ld l, e
    ld de, 0xBE00
.move:
    ld a, b
    or a, C
    jr z, .moved
    ld a, [hl+]
    ld [de], a
    inc de
    dec bc
    jr .move
.moved:
    pop hl
    add sp, 2
    jp hl
  __endasm;
}
#endif
static void Save(unsigned char load) {
  if (!load) Flush();
  Window(TERMINAL_BLOCK);
  Move(load, (unsigned char*)&state, sizeof(state));
#if !defined(TERMINAL_LINES_NONE) || defined(HOST_TEST)
  Window(TERMINAL_LINE_BLOCK);
  Move(load, (unsigned char*)&lines, sizeof(lines));
#endif
}
// A line in TERMINAL_LINE_BLOCK, for a module that doesn't keep it: the window's mapped to it.
static char* LineAt(unsigned int at) {
  Window(TERMINAL_LINE_BLOCK);
  return (char*)WINDOW + at;
}

// One printable segment, wrapped to the ordinary screen's pixel width: piece; returns how much of
// text it took. echo_prefix (">" before a typed line, which may be longer than line) goes first.
static char echo_prefix;
static unsigned char Segment(const char* text) {
  unsigned char n = 0, k = 0, ch, width = c->stride > 32 ? 30 : c->stride - 2;
  char measured[WIDTH]; // ModWidth maps the font page: its text must survive that swap.
  if (echo_prefix) { piece[0] = measured[0] = echo_prefix; k = 1; echo_prefix = 0; }
  while (text[n] && k < width) {
    ch = text[n];
    piece[k] = ch < 32 || ch >= 127 ? '?' : ch;
    measured[k] = piece[k];
    measured[k + 1] = 0;
    if (k && ModWidth(measured) > TB_WIDTH - 8) break;
    ++n;
    ++k;
  }
  piece[k] = 0;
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
  unsigned char ch;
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
    text += Segment(text);
    dest = Slot(state.next);
    for (ch = 0; (dest[ch] = piece[ch]); ++ch);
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
  Copy(Copy(path, ">"), lines.input.text);
  at = lines.input.length + 1;
  path[at++] = ' ';
  path[at] = 0;
  caret = lines.input.caret + 1;
  first = (lines.input.caret < lines.input.anchor ? lines.input.caret : lines.input.anchor) + 1;
  last = (lines.input.caret > lines.input.anchor ? lines.input.caret : lines.input.anchor) + 1;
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
