#ifndef FATPAK_TERMINAL_SHELL_H
#define FATPAK_TERMINAL_SHELL_H
static const char* document_dir;
static TerminalCommandContext* shell_request;
static char* second_argument;
static unsigned char spelling_error;
static char tokens[FIELD_MAX + 1];
// Bounded words, quotes and escapes. Validate all options before any I/O.
static unsigned char Parse(char** command, char** argument) {
  const char* s = state.input.text;
  char* d = tokens;
  unsigned char quote = 0, word = 0, active = 0, ch, i, flags, options = 1;
  char* args[5];
  state.options = 0;
  *command = tokens;
  *argument = second_argument = 0;
  while ((ch = *s++)) {
    if (!quote && (ch == ' ' || ch == '\t')) {
      if (active) { *d++ = 0; active = 0; }
      continue;
    }
    if (!active) {
      if (word == 5) return 0;
      args[word++] = d;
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
  if (quote) return 0;
  if (PathOptions(*command)) {
    i = word > 1 && Equal(args[1], "--") ? 2 : 1;
    if (word > i + (PairCommand(*command) ? 2 : 1)) return 0;
    if (word > i) {
      if (i == 1 && args[i][0] == '-') return 0;
      *argument = args[i];
      if (word > i + 1) {
        second_argument = args[i + 1];
        if (i == 1 && second_argument[0] == '-') return 0;
      }
    }
    return 1;
  }
  if (!Equal(*command, "ls")) {
    if (word > 2) return 0;
    if (word == 2) *argument = args[1];
    return 1;
  }
  for (i = 1; i < word; ++i) {
    if (options && Equal(args[i], "--")) { options = 0; continue; }
    flags = options ? ListOption(args[i]) : 0;
    if (flags) state.options |= flags;
    else {
      if ((options && args[i][0] == '-') || *argument) return 0;
      *argument = args[i];
    }
  }
  return 1;
}

static unsigned char PathFold(unsigned char ch) { return ch >= 'a' && ch <= 'z' ? ch - 32 : ch; }
// Require actual directory-entry spelling (ASCII case aside). FAT also accepts
// short-name aliases and strips trailing dots/spaces; those must not bypass
// the occupied-directory checks below. Scan raw names, including hidden entries.
// Return 1 for an existing entry, 2 for a permitted new leaf, or 0 on failure.
static unsigned char Spelled(const char* name, unsigned char create) {
  unsigned char i = 0, end, j, found = 1, error;
  c->path[0] = 0;
  while (name[i]) {
    end = i + 1;
    while (name[end] && name[end] != '/') ++end;
    if (name[end - 1] == '.' || name[end - 1] == ' ') return 0;
    if (ModDirectory(FS_DIR_OPEN, c->path, 0)) return 0;
    found = 0;
    for (;;) {
      error = ModDirectory(FS_DIR_NEXT, 0, c->entry);
      if (error || !c->entry->name[0]) break;
      j = 0;
      while (i + 1 + j < end && c->entry->name[j] &&
        (PathFold(name[i + 1 + j]) == PathFold(c->entry->name[j]))) ++j;
      if (i + 1 + j == end && !c->entry->name[j]) { found = 1; break; }
    }
    if (found && !create && !c->entry->dir) {
      spelling_error = 1;
      found = 0;
    }
    if (ModDirectory(FS_DIR_CLOSE, 0, 0)) return 0;
    if (error || (!found && !(create == 1 && !name[end]))) return 0;
    while (i < end) { c->path[i] = name[i]; ++i; }
    c->path[i] = 0;
  }
  return found ? 1 : 2;
}
// Match an occupied directory or its ancestor, respecting component boundaries.
// FAT lookup is case insensitive; follow the host's ASCII path comparisons.
static unsigned char Contains(const char* target, const char* dir) {
  while (*target && *dir && (PathFold(*target) == PathFold(*dir))) { ++target; ++dir; }
  return !*target && (!*dir || *dir == '/');
}
static unsigned char Occupied(const char* dir) { return Contains(path, dir); }
// Compare without constructing a second PATH_SIZE/FS_NAME_SIZE stack buffer.
static unsigned char DocumentFile(void) {
  const char* target = path;
  const char* part = document_dir;
  while (*part && PathFold(*target) == PathFold(*part)) { ++target; ++part; }
  if (*part || *target != '/') return 0;
  ++target;
  part = shell_request->document_name;
  while (*target && PathFold(*target) == PathFold(*part)) { ++target; ++part; }
  return !*target && !*part;
}
static unsigned char Execute(void) {
  char *command, *arg;
  unsigned char i, action;
  Copy(Copy(line, ">"), state.input.text);
  Print(line);
  if (!Parse(&command, &arg)) { Print("Syntax: command [word]"); return 0; }
  if (!*command) return 0;
  action = Command(command);
  if (action >= TERMINAL_COPY && action <= TERMINAL_TOUCH) {
    if (!(c->terminal & (action == TERMINAL_COPY ? TERMINAL_COPY_HOST : TERMINAL_FILES_HOST))) {
      ModString(line, S_TERMINAL_WRITE_HOST); Print(line); return 0;
    }
    if (!arg || !*arg || (action <= TERMINAL_MOVE && (!second_argument || !*second_argument))) {
      ModString(line, S_TERMINAL_PATH_REQUIRED); Print(line); return 0;
    }
    spelling_error = 0;
    if (!Resolve(arg) || !*path) goto file_path_error;
    i = Spelled(path, action == TERMINAL_TOUCH ? 1 : 2);
    if (!i) goto file_path_error;
    if (i == 1 && c->entry->dir && action != TERMINAL_MOVE) {
      ModString(line, action == TERMINAL_COPY ? S_TERMINAL_COPY_DIRECTORY :
        action == TERMINAL_TOUCH ? S_TERMINAL_TOUCH_DIRECTORY : S_TERMINAL_REMOVE_DIRECTORY);
      Print(line); return 0;
    }
    if (action != TERMINAL_COPY) {
      if (Occupied(state.cwd) || Occupied(state.browser) || Occupied(document_dir) || DocumentFile()) goto file_busy;
      if (!Spelled(state.cwd, 0) || !Spelled(state.browser, 0) || !Spelled(document_dir, 0)) goto file_path_error;
    }
    if (action >= TERMINAL_REMOVE) { Copy(c->path, path); return action; }
    // The host cache survives font/file page swaps and single-page loading.
    Copy(shell_request->destination, path);
    if (!Resolve(second_argument) || !*path) goto file_path_error;
    if (action == TERMINAL_MOVE && DocumentFile()) goto file_busy;
    if (action == TERMINAL_MOVE && Contains(shell_request->destination, path)) {
      ModString(line, S_TERMINAL_MOVE_INSIDE); Print(line); return 0;
    }
    if (!Spelled(path, 1)) goto file_path_error;
    Copy(c->path, shell_request->destination);
    Copy(shell_request->destination, path);
    return action;
file_busy:
    ModString(line, S_TERMINAL_FILE_BUSY); Print(line); return 0;
file_path_error:
    ModString(line, S_TERMINAL_WRITE_PATH); Print(line); return 0;
  }
  if (action == TERMINAL_MKDIR || action == TERMINAL_RMDIR) {
    if (!(c->terminal & TERMINAL_WRITES)) { ModString(line, S_TERMINAL_WRITE_HOST); Print(line); return 0; }
    if (!arg || !*arg) { ModString(line, S_TERMINAL_PATH_REQUIRED); Print(line); return 0; }
    if (!Resolve(arg)) { Print("Invalid/long path"); return 0; }
    if (action == TERMINAL_RMDIR && (!*path || Occupied(state.cwd) || Occupied(state.browser) || Occupied(document_dir))) {
      ModString(line, S_TERMINAL_DIRECTORY_BUSY); Print(line); return 0;
    }
    spelling_error = 0;
    if (!Spelled(path, action == TERMINAL_MKDIR) ||
        (action == TERMINAL_RMDIR && (!Spelled(state.cwd, 0) || !Spelled(state.browser, 0) || !Spelled(document_dir, 0)))) {
      ModString(line, spelling_error ? S_TERMINAL_NOT_DIRECTORY : S_TERMINAL_WRITE_PATH); Print(line); return 0;
    }
    Copy(c->path, path);
    return action;
  }
  if (action >= TERMINAL_LIST && action <= TERMINAL_HEX) {
    if (!arg && action != TERMINAL_LIST) { ModString(line, S_TERMINAL_PATH_REQUIRED); Print(line); return 0; }
    if (!Resolve(arg ? (const char*)arg : ".")) { Print("Invalid/long path"); return 0; }
    Copy(c->path, path);
    return action;
  }
  if (action == COMMAND_CD) {
    if (!Resolve(arg ? (const char*)arg : "/")) { Print("Invalid/long path"); return 0; }
    Copy(c->path, path);
    if (ModList(c->path, 0)) Print("Cannot read directory");
    else Copy(state.cwd, path);
    return 0;
  }
  if (arg) { Print("Unexpected argument"); return 0; }
  if (action == COMMAND_PWD) Print(state.cwd[0] ? (const char*)state.cwd : "/");
  else if (action == COMMAND_CLEAR) state.count = state.next = 0;
  else if (action == COMMAND_HELP) {
    Print("help pwd cd [dir]");
    Print("ls [-al] [--] [dir]");
    Print("stat cat more head hexdump");
    Print("clear history modules");
    Print("mkdir rmdir [--] dir");
    Print("touch [--] file");
    Print("cp mv [--] source destination");
    ModString(line, S_TERMINAL_REMOVE_HELP); Print(line);
    Print("Up/Down: history");
    Print("PgUp/PgDn: scroll output");
    Print("Select: keyboard");
    Print("Start: menu > Close");
  }
  else if (action == COMMAND_HISTORY) {
    for (i = 0; i < state.histories; ++i) Print(state.history[i]);
  }
  else if (action == TERMINAL_MODULES) return TERMINAL_MODULES;
  else Print("Unknown command. Try help.");
  return 0;
}


#endif
