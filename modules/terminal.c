// Foreground console. Its PSRAM state belongs to the current Browse session;
// no module-owned pointer survives return. File arguments/entries use host WRAM.
#include "lib/terminal_console.h"

static char words[FIELD_MAX + 1];
static char menu_lines[BOX_STRIDE * 4];
static unsigned char recalled;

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
  unsigned char choice, edit, selected = c->result == 1 ? 1 : 0;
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

static unsigned char Execute(void) {
  char *command, *arg;
  unsigned char i;
  Copy(Copy(line, ">"), state.input.text);
  Print(line);
  if (!Parse(&command, &arg)) { Print("Syntax: command [word]"); return 0; }
  if (!*command) return 0;
  if (Equal(command, "ls") || Equal(command, "stat") || Equal(command, "cat") || Equal(command, "more") || Equal(command, "head") || Equal(command, "hexdump")) {
    if (!arg && !Equal(command, "ls")) { ModString(line, S_TERMINAL_PATH_REQUIRED); Print(line); return 0; }
    if (!Resolve(arg ? (const char*)arg : ".")) { Print("Invalid/long path"); return 0; }
    Copy(c->path, path);
    return Equal(command, "ls") ? TERMINAL_LIST : Equal(command, "stat") ? TERMINAL_STAT :
      Equal(command, "head") ? TERMINAL_HEAD : Equal(command, "hexdump") ? TERMINAL_HEX : TERMINAL_CAT;
  }
  if (Equal(command, "cd")) {
    if (!Resolve(arg ? (const char*)arg : "/")) { Print("Invalid/long path"); return 0; }
    Copy(c->path, path);
    if (ModList(c->path, 0)) Print("Cannot read directory");
    else Copy(state.cwd, path);
    return 0;
  }
  if (arg) { Print("Unexpected argument"); return 0; }
  if (Equal(command, "pwd")) Print(state.cwd[0] ? (const char*)state.cwd : "/");
  else if (Equal(command, "clear")) state.count = state.next = 0;
  else if (Equal(command, "help")) {
    Print("help pwd cd [dir] ls [dir]");
    Print("stat cat more head hexdump");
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
  return 0;
}

unsigned char ModuleMain(BrowseContext* context) {
  unsigned int event;
  unsigned char key, mods, panel, i, request = 0;
  c = context;
  if (c->terminal) Save(1);
  else {
    Copy(state.cwd, c->path);
    c->terminal = 1;
  }
  if (!(c->terminal & TERMINAL_RESUME)) Copy(state.browser, c->path);
  c->terminal = 1;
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
      request = 0;
      if (state.input.length) {
        request = Execute();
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
      if (request >= TERMINAL_LIST) break;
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
  if (request < TERMINAL_LIST) Copy(c->path, state.browser);
  return request;
}
