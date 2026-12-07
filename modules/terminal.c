// Foreground console. Its PSRAM state belongs to the current Browse session;
// no module-owned pointer survives return. File arguments/entries use host WRAM.
#include "../build/modules/sdk.h"
#include "../src/browser/browse.h"
#include "../src/browser/terminal.h"
#include "../src/ui/panel.h"
#include "lib/field.h"
#include "lib/psram.h"

#define LINES 16
#define WIDTH 64
#define HISTORY 4

typedef struct {
  char cwd[PATH_SIZE];
  Field input;
  char history[HISTORY][FIELD_MAX + 1];
  unsigned char histories, next, count;
} TerminalState;
typedef char TerminalStateFitsBlock[sizeof(TerminalState) <= 512 ? 1 : -1];

static TerminalState state;
static BrowseContext* c;
static char browser_path[PATH_SIZE + FS_NAME_SIZE];
static char path[PATH_SIZE];
static char words[FIELD_MAX + 1];
static char line[WIDTH + 1];
static char piece[WIDTH];
static unsigned char rows, visible, offset, recalled;
static char menu_lines[BOX_STRIDE * 4];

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

// Control bytes in filenames cannot become renderer markup.
static void Print(const char* text) {
  unsigned char n, ch;
  char* dest;
  do {
    n = Segment(text);
    text += n;
    dest = Slot(state.next);
    for (ch = 0; ch < n; ++ch) dest[ch] = piece[ch];
    dest[n] = 0;
    state.next = (state.next + 1) & (LINES - 1);
    if (state.count < LINES) ++state.count;
  } while (*text);
  offset = 0;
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
  // One editable range. The trailing blank gives an end-of-line sprite room.
  Copy(Copy(path, ">"), state.input.text);
  at = state.input.length + 1;
  path[at++] = ' ';
  path[at] = 0;
  caret = state.input.caret + 1;
  first = (state.input.caret < state.input.anchor ? state.input.caret : state.input.anchor) + 1;
  last = (state.input.caret > state.input.anchor ? state.input.caret : state.input.anchor) + 1;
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

// The same text clipboard as the editor, with all-or-nothing bounded paste.
static void Edit(unsigned char action) {
  unsigned char first, last, count, i, ch;
  first = state.input.caret < state.input.anchor ? state.input.caret : state.input.anchor;
  last = state.input.caret > state.input.anchor ? state.input.caret : state.input.anchor;
  if (action == 3) { FieldKey(&state.input, 'a', KB_MOD_CTRL); return; }
  if (action == 2) {
    count = ModClipboard(0, words, FIELD_MAX - state.input.length + last - first);
    if (count == 0xFF) { Print("Clipboard exceeds line limit"); return; }
    for (i = 0; i < count; ++i) {
      ch = words[i];
      if (ch < ' ' || (ch >= 0x7F && ch < 0xA0)) { Print("Paste requires one text line"); return; }
    }
    if (!count) return;
    if (first != last) FieldKey(&state.input, KEY_DELETE, 0);
    for (i = 0; i < count; ++i) FieldKey(&state.input, words[i], 0);
  }
  else if (first != last) {
    count = last - first;
    for (i = 0; i < count; ++i) words[i] = state.input.text[first + i];
    if (ModClipboard(1, words, count) == 0xFF) { Print("Clipboard unavailable"); return; }
    if (!action) FieldKey(&state.input, KEY_DELETE, 0);
  }
  offset = 0;
}

// Same menu controls and localized labels as the editor; no File category.
static unsigned char Pick(unsigned int first, unsigned char count, unsigned char selected) {
  unsigned char i, key;
  for (i = 0; i < count; ++i) {
    menu_lines[i * BOX_STRIDE] = ' ';
    ModString(menu_lines + i * BOX_STRIDE + 1, first + i);
  }
  while (1) {
    ModMenu(menu_lines, count, selected);
    do key = ModKey(); while (!key);
    if (key == KEY_UP) selected = selected ? selected - 1 : count - 1;
    else if (key == KEY_DOWN) selected = selected + 1 < count ? selected + 1 : 0;
    else if (key == KEY_ENTER) return selected;
    else if (key == KEY_BACKSPACE) return 0xFE;
    else if (key == KEY_MENU || key == KEY_ESCAPE) return 0xFF;
  }
}

static void Help(void) {
  unsigned char row, key;
  ModHideBox();
  ModSelect(0xFF, 0, 0xFF);
  ModString(line, S_MENU_HELP);
  ModText(MOD_HEADER, 1, line);
  for (row = 0; row < rows; ++row) {
    if (row < 10) ModString(line, S_TERMINAL_HELP_COMMANDS + row);
    else line[0] = 0;
    ModText(row, 0, line);
  }
  ModString(line, S_HELP_HINT);
  ModText(MOD_STATUS, 1, line);
  do key = ModKey(); while (key != KEY_BACKSPACE && key != KEY_MENU && key != KEY_ESCAPE);
}

static unsigned char Menu(void) {
  unsigned char choice, edit, selected = c->result ? 1 : 0;
  c->result = 0;
  ModCaret(0xFF, 0);
  while (1) {
    choice = Pick(S_MENU_EDIT, 4, selected);
    if (choice >= 0xFE) break;
    if (choice == 3) { ModHideBox(); return 0; }
    if (choice == 1) { ModHideBox(); return TERMINAL_SETTINGS; }
    if (choice == 2) { Help(); break; }
    edit = Pick(S_SUB_CUT, 4, 0);
    if (edit == 0xFE) { selected = 0; continue; }
    if (edit != 0xFF) Edit(edit);
    break;
  }
  ModHideBox();
  return 0xFF;
}

// One optional word, quotes and backslash escapes. Unsupported composition is
// rejected before any command executes. This is deliberately not a POSIX shell.
static unsigned char Parse(char** command, char** argument) {
  const char* s = state.input.text;
  char* d = words;
  unsigned char quote = 0, word = 0, active = 0, ch;
  *command = words;
  *argument = 0;
  while ((ch = *s++)) {
    if (!quote && (ch == ' ' || ch == '\t')) {
      if (active) { *d++ = 0; active = 0; }
      continue;
    }
    if (!active) {
      if (++word > 2) return 0;
      if (word == 2) *argument = d;
      active = 1;
    }
    if (ch == '\\' && quote != '\'') {
      if (!(ch = *s++)) return 0;
    }
    else if (ch == '\'' || ch == '"') {
      if (!quote) { quote = ch; continue; }
      if (quote == ch) { quote = 0; continue; }
    }
    else if (!quote && (ch == ';' || ch == '|' || ch == '&' || ch == '<' || ch == '>' || ch == '$')) return 0;
    *d++ = ch;
  }
  *d = 0;
  return !quote;
}

// Canonical absolute/relative paths, never truncated or allowed above SD root.
static unsigned char Resolve(const char* arg) {
  unsigned char n, size;
  if (*arg == '/') path[0] = 0;
  else Copy(path, state.cwd);
  n = Length(path);
  while (*arg) {
    if (*arg == '/') { ++arg; continue; }
    if (arg[0] == '.' && (!arg[1] || arg[1] == '/')) { ++arg; continue; }
    if (arg[0] == '.' && arg[1] == '.' && (!arg[2] || arg[2] == '/')) {
      if (!n) return 0;
      while (n && path[--n] != '/');
      path[n] = 0;
      arg += 2;
      continue;
    }
    size = 0;
    if (n + 1 >= PATH_SIZE) return 0;
    path[n++] = '/';
    while (*arg && *arg != '/') {
      if (n + 1 >= PATH_SIZE || ++size >= FS_NAME_SIZE || (unsigned char)*arg < 32 || *arg == '\\' || *arg == ':') return 0;
      path[n++] = *arg++;
    }
    path[n] = 0;
  }
  return 1;
}

static void Execute(void) {
  char *command, *arg;
  unsigned char i, n, result;
  unsigned int at, total;
  Copy(Copy(line, ">"), state.input.text);
  Print(line);
  if (!Parse(&command, &arg)) { Print("Syntax: command [word]"); return; }
  if (!*command) return;
  if (Equal(command, "cd") || Equal(command, "ls")) {
    if (!Resolve(arg ? (const char*)arg : (Equal(command, "cd") ? "/" : "."))) { Print("Invalid/long path"); return; }
    Copy(c->path, path); // ModList needs host memory while FatFs is mapped.
    result = ModList(c->path, 0);
    if (result) { Print("Cannot read directory"); return; }
    if (Equal(command, "cd")) { Copy(state.cwd, path); return; }
    total = c->counts[0];
    // Bound each listing until streaming output/paging is added. State this
    // explicitly rather than silently dropping the start of a long listing.
    for (at = 0; at < total && at < 12; ++at) {
      if (ModEntry(at, c->entry)) { Print("Cannot read entry"); return; }
      n = 0;
      while (n < 60 && c->entry->name[n]) { line[n] = c->entry->name[n]; ++n; }
      if (c->entry->name[n]) line[n++] = '~';
      if (c->entry->dir) line[n++] = '/';
      line[n] = 0;
      Print(line);
    }
    if (total > 12) Print("Listing limited to 12 entries");
    if (!total) Print("(empty)");
    return;
  }
  if (arg) { Print("Unexpected argument"); return; }
  if (Equal(command, "pwd")) Print(state.cwd[0] ? (const char*)state.cwd : "/");
  else if (Equal(command, "clear")) state.count = state.next = 0;
  else if (Equal(command, "help")) {
    Print("help pwd cd [dir] ls [dir]");
    Print("clear history");
    Print("Up/Down: history");
    Print("PgUp/PgDn: scroll output");
    Print("Select: keyboard");
    Print("Start: menu > Close");
  }
  else if (Equal(command, "history")) {
    for (i = 0; i < state.histories; ++i) Print(state.history[i]);
  }
  else Print("Unknown command. Try help.");
}

unsigned char ModuleMain(BrowseContext* context) {
  unsigned int event;
  unsigned char key, mods, panel, i, request = 0;
  c = context;
  Copy(browser_path, c->path);
  if (c->terminal) Save(1);
  else {
    Copy(state.cwd, c->path);
    c->terminal = 1;
  }
  ModHideBox();
  ModSelect(0xFF, 0, 0xFF);
  recalled = state.histories;
  while (1) {
    panel = ModPanel(1 | PANEL_INLINE);
    rows = c->rows - ((panel & PANEL_OSK) && c->rows <= TB_ROWS ? OSK_ROWS : 0);
    Draw();
    ModString(line, panel & PANEL_INPUT_KEYS ? S_TERMINAL_KEYS_FOOTER : S_TERMINAL_FOOTER);
    ModText(MOD_STATUS, 1, line);
    if (c->result) { key = KEY_MENU; mods = 0; }
    else {
      do event = ModInput(); while (!(key = (unsigned char)event));
      mods = event >> 8;
    }
    if (mods & KB_MOD_CTRL) {
      i = key | 0x20;
      if (i == 'x' || i == 'c' || i == 'v') {
        Edit(i == 'x' ? 0 : i == 'c' ? 1 : 2);
        continue;
      }
    }
    if (key == KEY_LAYOUT) continue; // Select toggled the OSK; redraw the background.
    if (key == KEY_MENU || key == KEY_ESCAPE) {
      request = Menu();
      if (request != 0xFF) break;
      continue;
    }
    if (key == KEY_ENTER) {
      if (state.input.length) {
        Execute();
        if (state.histories == HISTORY) {
          for (i = 1; i < HISTORY; ++i) Copy(state.history[i - 1], state.history[i]);
          --state.histories;
        }
        Copy(state.history[state.histories++], state.input.text);
      }
      else Print(">");
      FieldSet(&state.input, "", 0);
      recalled = state.histories;
      offset = 0;
    }
    else if (key == KEY_UP || key == KEY_DOWN) {
      if (key == KEY_UP && recalled) --recalled;
      else if (key == KEY_DOWN && recalled < state.histories) ++recalled;
      FieldSet(&state.input, recalled < state.histories ? (const char*)state.history[recalled] : "",
               recalled < state.histories ? Length(state.history[recalled]) : 0);
      state.input.anchor = state.input.caret;
    }
    else if ((mods & KB_MOD_PAD) && key == KEY_HOME) offset = state.count > visible ? state.count - visible : 0;
    else if ((mods & KB_MOD_PAD) && key == KEY_END) offset = 0;
    else if (key == KEY_PAGE_UP && offset + visible < state.count) ++offset;
    else if (key == KEY_PAGE_DOWN && offset) --offset;
    else if (FieldKey(&state.input, key, mods)) offset = 0;
  }
  ModPanel(0);
  // Settings runs in the host: repaint rows released by the keyboard before yielding.
  if (request == TERMINAL_SETTINGS) { rows = c->rows; Draw(); }
  ModCaret(0xFF, 0);
  Save(0);
  Copy(c->path, browser_path);
  return request;
}
