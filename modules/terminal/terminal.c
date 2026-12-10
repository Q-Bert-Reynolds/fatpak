// Foreground console. Its PSRAM state belongs to the current Browse session;
// no module-owned pointer survives return. File arguments/entries use host WRAM.
#define TERMINAL_PROMPT
#include "terminal_console.h"
#include "terminal_say.h"
#include "../lib/field_edit.c" // here, not in modules.json: its fields are TERMINAL_LINE long

#define words path // clipboard scratch (TERMINAL_LINE fits): Draw fills path again before it's shown
static char menu_lines[BOX_STRIDE * 5];

// The same text clipboard as the editor, with all-or-nothing bounded paste.
static void Edit(unsigned char action) {
  unsigned char first, last, count, i, ch;
  first = lines.input.caret < lines.input.anchor ? lines.input.caret : lines.input.anchor;
  last = lines.input.caret > lines.input.anchor ? lines.input.caret : lines.input.anchor;
  if (action == 3) { FieldKey(&lines.input, 'a', KB_MOD_CTRL); return; }
  if (action == 2) {
    count = ModClipboard(0, words, FIELD_MAX - lines.input.length + last - first);
    if (count == 0xFF) { Say(S_TERMINAL_CLIP_LONG); return; }
    for (i = 0; i < count; ++i) {
      ch = words[i];
      if (ch < ' ' || (ch >= 0x7F && ch < 0xA0)) { Say(S_TERMINAL_PASTE_LINE); return; }
    }
    if (!count) return;
    if (first != last) FieldKey(&lines.input, KEY_DELETE, 0);
    for (i = 0; i < count; ++i) FieldKey(&lines.input, words[i], 0);
  }
  else if (first != last) {
    count = last - first;
    for (i = 0; i < count; ++i) words[i] = lines.input.text[first + i];
    if (ModClipboard(1, words, count) == 0xFF) { Say(S_TERMINAL_CLIP_UNAVAILABLE); return; }
    if (!action) FieldKey(&lines.input, KEY_DELETE, 0);
  }
  offset = 0;
}

// Same menu controls and localized labels as the editor; no File category.
static unsigned char Pick(unsigned int first, unsigned char count, unsigned char selected) {
  unsigned char i, key;
  for (i = 0; i < count; ++i) {
    menu_lines[i * BOX_STRIDE] = ' ';
    ModString(menu_lines + i * BOX_STRIDE + 1, first == S_SUB_CUT && i == 4 ? S_TERMINAL_COMPLETE : first + i);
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
    if (row < 12) ModString(line, S_TERMINAL_HELP_COMMANDS + row);
    else if (row == 12) ModString(line, S_TERMINAL_HELP_TOOLS);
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
    edit = Pick(S_SUB_CUT, 5, 0);
    if (edit == 4) { ModHideBox(); return TERMINAL_COMPLETE; }
    if (edit == 0xFE) { selected = 0; continue; }
    if (edit != 0xFF) Edit(edit);
    break;
  }
  ModHideBox();
  return 0xFF;
}

unsigned char ModuleMain(BrowseContext* context) {
  unsigned int event;
  unsigned char key, mods, panel, i, request = 0;
  c = context;
  if (c->terminal & 1) Save(1);
  else {
    request = TERMINAL_HISTORY_INIT;
    Window(TERMINAL_BLOCK);
    for (i = 0; i < TERMINAL_OUTPUT_BYTES; ++i) WINDOW[TERMINAL_OUTPUT_OFFSET + i] = 0;
    *LineAt(LINE_HISTORY) = *LineAt(LINE_SEQUENCE) = 0;
    Copy(state.cwd, c->path);
    state.spool = !OpenStream(TERMINAL_SPOOL, STREAM_REPLACE_OPEN);
    if (state.spool && ModStream(STREAM_CLOSE, &stream)) state.spool = 0;
    if (!state.spool) state.storage_error = 1;

  }
  if (!(c->terminal & TERMINAL_RESUME)) Copy(state.browser, c->path);
  c->terminal = (c->terminal & (TERMINAL_WRITES | TERMINAL_COPY_HOST | TERMINAL_FILES_HOST | TERMINAL_TOOLS_HOST)) | 1;
  ModHideBox();
  ModSelect(0xFF, 0, 0xFF);

  // A ; && || line (or a script) runs its next command without waiting for a key,
  // unless held B, Escape or Ctrl+C stops it: TERMTOOL can't look (a wide module).
  if (!request && *LineAt(LINE_SEQUENCE)) {
    request = TERMINAL_EXECUTE;
    if (ModStat(MODULE_STAT_STOP)) state.last_status = COMMAND_STOPPED;
  }
  if (request) goto finished;
  while (1) {
    panel = ModPanel(1 | PANEL_INLINE);
    rows = c->rows - ((panel & PANEL_OSK) && c->rows <= TB_ROWS ? OSK_ROWS : 0);
    Draw();
    ModString(line, state.storage_error ? S_TERMINAL_STORAGE_ERROR : panel & PANEL_INPUT_KEYS ? S_TERMINAL_KEYS_FOOTER : S_TERMINAL_FOOTER);
    ModText(MOD_STATUS, 1, line);
    if (c->result) { key = KEY_MENU; mods = 0; }
    else {
      do event = ModInput(); while (!(key = (unsigned char)event));
      mods = event >> 8;
    }
    if (mods & KB_MOD_CTRL) {
      i = key | 0x20;
      if (i == 'c' && lines.input.caret == lines.input.anchor) {
        Copy(Copy(Copy(path, ">"), lines.input.text), "^C"); // path: the line may be longer than line
        Print(path);
        FieldSet(&lines.input, "", 0);

        continue;
      }
      if (i == 'x' || i == 'c' || i == 'v') {
        Edit(i == 'x' ? 0 : i == 'c' ? 1 : 2);
        continue;
      }
    }
    if (key == KEY_TAB) { request = TERMINAL_COMPLETE; break; }
    if (key == KEY_LAYOUT) continue; // Select toggled the OSK; redraw the background.
    if (key == KEY_MENU || key == KEY_ESCAPE) {
      request = Menu();
      if (request != 0xFF) break;
      continue;
    }
    if (key == KEY_ENTER) {
      request = TERMINAL_EXECUTE;
      break;
    }
    else if (key == KEY_UP || key == KEY_DOWN) {
      request = key == KEY_UP ? TERMINAL_HISTORY_UP : TERMINAL_HISTORY_DOWN;
      break;
    }
    else if ((mods & KB_MOD_PAD) && key == KEY_HOME) {
      state.cleared = 0;
      offset = (state.spool ? state.total : state.count) > visible ? (state.spool ? state.total : state.count) - visible : 0;
    }
    else if ((mods & KB_MOD_PAD) && key == KEY_END) offset = 0;
    else if (key == KEY_PAGE_UP || key == KEY_PAGE_DOWN) {
      // The pad and OSK step one row; a keyboard's Page keys keep one row of context.
      i = (mods & KB_MOD_PAD) || visible < 3 ? 1 : visible - 1;
      if (key == KEY_PAGE_UP) {
        unsigned long total = state.spool ? state.total : state.count;
        state.cleared = 0;
        offset = offset + visible + i <= total ? offset + i : total > visible ? total - visible : 0;
      }
      else offset = offset > i ? offset - i : 0;
    }
    else if (FieldKey(&lines.input, key, mods)) offset = 0;
  }
finished:
  ModPanel(0);
  // Settings runs in the host: repaint rows released by the keyboard before yielding.
  if (request == TERMINAL_SETTINGS) { rows = c->rows; Draw(); }
  ModCaret(0xFF, 0);
  Save(0);
  if (request < TERMINAL_LIST) Copy(c->path, state.browser);
  return request;
}
