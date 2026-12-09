#ifndef FATPAK_TERMINAL_PARSE_H
#define FATPAK_TERMINAL_PARSE_H
static char* second_argument;
static unsigned char spelling_error;
static char tokens[FIELD_MAX + 1];
// A localized row: one call instead of a literal and two calls at each use.
static void Say(unsigned int id) { ModString(line, id); Print(line); }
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
      if (word < 5) args[word] = d;
      ++word;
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
  if (Equal(*command, "echo")) return 1; // any words: TERMTOOL's shell page reads the line
  if (word > 5) return 0;
  if (PathOptions(*command)) {
    i = 1; // cp [-r|-R] [--] source destination
#if defined(TERMINAL_PARSE_COPY) || defined(HOST_TEST) // TERMCMD's: TERMTOOL never gets cp
    if (word > 1 && Equal(*command, "cp") && (Equal(args[1], "-r") || Equal(args[1], "-R"))) {
      state.options = TERMINAL_RECURSIVE;
      i = 2;
    }
#endif
    flags = word > i && Equal(args[i], "--"); // after --, a leading - is a name
    i += flags;
    if (word > i + (PairCommand(*command) ? 2 : 1)) return 0;
    if (word > i) {
      if (!flags && args[i][0] == '-') return 0;
      *argument = args[i];
      if (word > i + 1) {
        second_argument = args[i + 1];
        if (!flags && second_argument[0] == '-') return 0;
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

#include "terminal_spelling.h"
#endif
