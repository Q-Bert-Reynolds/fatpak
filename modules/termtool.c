// Prepare existing browser/editor actions. Return before the host invokes any
// viewer, application, info or search module. No editor document is loaded here.
#define TERMINAL_HISTORY_WRITER
#define TERMINAL_HISTORY_READER
#include "lib/terminal_console.h"
#include "lib/terminal_history.h"
#include "lib/terminal_path.h"
#include "lib/terminal_commands.h"
#include "lib/terminal_parse.h"
#include "../src/browser/viewer.h"
#include "../src/editor/find.h"

static unsigned char Prepare(void) {
  char *command, *arg;
  unsigned char action, i, slash = 0;
  if (!state.histories) return 0;
  Copy(state.input.text, state.history[state.histories - 1]);
  if (!Parse(&command, &arg)) return 0; // TERMCMD already checked syntax.
  action = Command(command);
  if (action == TERMINAL_GREP) {
    c->view = arg ? FIND_SEEDED : FIND_SEARCH;
    if (arg) {
      Window(FIND_BLOCK);
      WINDOW[0] = 0xF1;
      Copy((char*)WINDOW + 1, arg);
      WINDOW[65] = 0;
    }
    Copy(c->path, state.browser);
    c->length = Length(c->path);
    return BROWSE_GREP;
  }
  if (action == TERMINAL_EDIT && !arg) {
    Copy(c->path, state.browser);
    c->length = Length(c->path);
    return BROWSE_EDITOR;
  }
  if (action == TERMINAL_FIND) {
    Copy(c->path, state.cwd);
    c->length = Length(c->path);
    c->start = BROWSE_SEARCH;
    c->view = SEARCH_SEEDED;
    c->sorted = c->selected = c->first = 0;
    c->find[0] = 0;
    Window(SORT_META);
    Copy((char*)WINDOW + FILTER_TEXT, arg ? (const char*)arg : "");
    return BROWSE_TERMINAL;
  }
  if (!arg || !*arg) { ModString(line, S_TERMINAL_PATH_REQUIRED); Print(line); return 0; }
  if (!Resolve(arg)) { Print("Invalid/long path"); return 0; }
  if (*path) {
    if (!Spelled(path, 2)) { ModString(line, S_TERMINAL_FILE_ERROR); Print(line); return 0; }
  }
  else {
    unsigned char* p = (unsigned char*)c->entry;
    for (i = 0; i < sizeof(FileEntry); ++i) p[i] = 0;
    c->entry->dir = 1;
    Copy(c->entry->name, "/");
  }
  if (action == TERMINAL_RUN) {
    const char* dot = 0;
    for (i = 0; path[i]; ++i) if (path[i] == '.') dot = path + i;
    if (!dot || PathFold(dot[1]) != 'G' || PathFold(dot[2]) != 'B' ||
        dot[3] && (PathFold(dot[3]) != 'C' || dot[4])) {
      ModString(line, S_TERMINAL_TOOL_APPLICATION); Print(line); return 0;
    }
  }
  if (c->entry->dir && action != TERMINAL_OPEN && action != TERMINAL_INFO) {
    ModString(line, S_TERMINAL_TOOL_DIRECTORY); Print(line); return 0;
  }
  Copy(c->path, path);
  if (c->entry->dir && action == TERMINAL_OPEN) {
    c->length = Length(c->path);
    c->find[0] = 0;
    c->selected = c->first = c->sorted = 0;
    return BROWSE_TERMINAL;
  }
  for (i = 0; path[i]; ++i) if (path[i] == '/') slash = i;
  c->length = slash;
  Copy(c->find, c->entry->name);
  c->view = action == TERMINAL_EDIT ? VIEW_TEXT : VIEW_AUTO;
  c->terminal |= TERMINAL_RETURN | TERMINAL_RESUME;
  return action == TERMINAL_INFO ? BROWSE_INFO : BROWSE_OPEN;
}

unsigned char ModuleMain(TerminalCommandContext* request) {
  unsigned char action = 0;
  unsigned int index;
  c = request->browser;
  Save(1);
  if (request->command == TERMINAL_EXECUTE) {
    HistoryAppend();
    state.recalled = state.history_count;
  }
  else if (request->command == TERMINAL_HISTORY) {
    for (index = 0; index < state.history_count; ++index)
      if (!HistoryRead(index, line) || !Print(line)) break;
  }
  else if (request->command >= TERMINAL_HISTORY_INIT && request->command <= TERMINAL_HISTORY_DOWN) {
    if (request->command == TERMINAL_HISTORY_INIT) {
      HistoryLoad();
      state.recalled = state.history_count;
    }
    else {
      if (!state.input.length) state.recalled = state.history_count;
      if (request->command == TERMINAL_HISTORY_UP && state.recalled) --state.recalled;
      if (request->command == TERMINAL_HISTORY_DOWN && state.recalled < state.history_count) ++state.recalled;
      if (state.recalled == state.history_count) line[0] = 0;
      else if (!HistoryRead(state.recalled, line)) goto saved;
      Copy(state.input.text, line);
      state.input.length = state.input.caret = state.input.anchor = Length(line);
      state.input.left = 0;
    }
    action = 0;
  }
  else {
    action = Prepare();
    state.input.text[0] = 0;
  }
saved:
  Save(0);
  return action;
}
