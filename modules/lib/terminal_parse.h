#ifndef FATPAK_TERMINAL_PARSE_H
#define FATPAK_TERMINAL_PARSE_H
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
#endif
