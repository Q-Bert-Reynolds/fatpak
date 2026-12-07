#ifndef FATPAK_TERMINAL_SHELL_H
#define FATPAK_TERMINAL_SHELL_H
static char tokens[FIELD_MAX + 1];
// Bounded words, quotes and escapes. Validate all options before any I/O.
static unsigned char Parse(char** command, char** argument) {
  const char* s = state.input.text;
  char* d = tokens;
  unsigned char quote = 0, word = 0, active = 0, ch, i, flags, options = 1;
  char* args[5];
  state.options = 0;
  *command = tokens;
  *argument = 0;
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

static unsigned char Execute(void) {
  char *command, *arg;
  unsigned char i, action;
  Copy(Copy(line, ">"), state.input.text);
  Print(line);
  if (!Parse(&command, &arg)) { Print("Syntax: command [word]"); return 0; }
  if (!*command) return 0;
  action = Command(command);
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
