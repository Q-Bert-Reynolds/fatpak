// Shared console storage and row rendering for TERMINAL and TERMREAD.
#ifndef FATPAK_TERMINAL_CONSOLE_H
#define FATPAK_TERMINAL_CONSOLE_H
#include "../../build/modules/sdk.h"
#include "../../src/browser/browse.h"
#include "../../src/browser/terminal.h"
#include "../../src/ui/panel.h"
#include "field.h"
#include "psram.h"

#define LINES 16
#define WIDTH 64
#define HISTORY 4

typedef struct {
  char cwd[PATH_SIZE];
  char browser[PATH_SIZE]; // browser return path, retained across command-module handoffs
  Field input;
  char history[HISTORY][FIELD_MAX + 1];
  unsigned char histories, next, count, options;
} TerminalState;
typedef char TerminalStateFitsBlock[sizeof(TerminalState) <= 512 ? 1 : -1];

static TerminalState state;
static BrowseContext* c;
static char path[PATH_SIZE];
static char line[WIDTH + 1];
static char piece[WIDTH];
static unsigned char rows, visible, offset;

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
static void Save(unsigned char load) {
  unsigned int i;
  unsigned char* p = (unsigned char*)&state;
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
    n = Segment(text);
    text += n;
    dest = Slot(state.next);
    for (ch = 0; ch < n; ++ch) dest[ch] = piece[ch];
    dest[n] = 0;
    state.next = (state.next + 1) & (LINES - 1);
    if (state.count < LINES) ++state.count;
  } while (*text);
  offset = 0;
  return 1;
}

static void Draw(void) {
  unsigned char row, n, i, at, prompt_rows = 0, first, last, lo, hi, caret;
  char* src;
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
  if (offset + n > state.count) offset = state.count > n ? state.count - n : 0;
  if (n > state.count) n = state.count;
  for (row = 0; row < rows; ++row) {
    line[0] = 0;
    if (row < n) {
      src = Slot((state.next + LINES - n - offset + row) & (LINES - 1));
      for (i = 0; (line[i] = src[i]); ++i);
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
