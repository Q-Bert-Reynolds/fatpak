// Completion runs between terminal invocations, keeping parsing and directory
// work out of the prompt module. No input/history changes occur until it fits.
#define TERMINAL_READER
#include "terminal_console.h"
#include "terminal_path.h"
#include "terminal_commands.h"

static char command_word[TERMINAL_WORD + 1], token[TERMINAL_WORD + 1];
static char common[FS_NAME_SIZE];
#define edited path // the completed line (TERMINAL_LINE fits): path is free once the folder's listed
static unsigned char start, word, stem, only_dirs, directory, common_length;
static unsigned int matches;

static void Message(unsigned int id) { ModString(line, id); Print(line); }
static unsigned char Fold(unsigned char ch) { return ch >= 'a' && ch <= 'z' ? ch - 32 : ch; }
static unsigned char Starts(const char* name, const char* prefix) {
  while (*prefix) {
    if (word == 1 ? *name != *prefix : Fold(*name) != Fold(*prefix)) return 0;
    ++name; ++prefix;
  }
  return 1;
}

// Same words/quotes/escapes as Execute, accepting an unfinished quote at EOF;
// the words are the last command's of a ; && || line.
// Replacing the whole active word lets completion safely escape its spelling.
// Operands completion may fill: asm src -o out; cc -S src -o out; cp/mv's two paths.
static unsigned char ArgLimit(void) {
  return Equal(command_word, "asm") ? 3 : Equal(command_word, "cc") ? 4 : PairCommand(command_word) ? 2 : 1;
}
static unsigned char Lex(void) {
  unsigned char i, n = 0, active = 0, quote = 0, ch, have_arg = 0, options = 1;
  word = 0;
  command_word[0] = token[0] = 0;
  for (i = 0; i < lines.input.length; ++i) {
    ch = lines.input.text[i];
    if (!quote && (ch == ' ' || ch == '\t')) {
      if (active) {
        token[n] = 0;
        if (word == 1) Copy(command_word, token);
        else if ((Equal(command_word, "ls") || PathOptions(command_word)) && options && Equal(token, "--")) options = 0;
        else if (!(Equal(command_word, "ls") && options && ListOption(token)) &&
            !(Equal(command_word, "cp") && options && !have_arg && (Equal(token, "-r") || Equal(token, "-R")))) {
          if (PathOptions(command_word) && options && token[0] == '-') return 0;
          ++have_arg;
        }
        active = 0;
      }
      continue;
    }
    if (!quote && (ch == ';' || ch == '&' || ch == '|')) {
      // ; && ||: the next command's words start again (completion is for the line's
      // last one). A single & or | refuses the line, as Parse does.
      if (ch != ';' && lines.input.text[++i] != ch) return 0;
      word = have_arg = active = 0; options = 1;
      continue;
    }
    if (!active) {
      if (have_arg >= ArgLimit() || ++word > 5) return 0;
      start = i;
      n = 0;
      active = 1;
    }
    if (ch == '\\' && quote != '\'') {
      if (++i == lines.input.length) return 0;
      ch = lines.input.text[i];
    }
    else if (ch == '\'' || ch == '"') {
      if (!quote) { quote = ch; continue; }
      if (quote == ch) { quote = 0; continue; }
    }
    else if (!quote && (ch == '<' || ch == '>' || ch == '$')) return 0;
    if (n == TERMINAL_WORD) return 0;
    token[n++] = ch;
  }
  if (!active) { if (have_arg >= ArgLimit() || ++word > 5) return 0; start = lines.input.length; n = 0; }
  token[n] = 0;
  return 1;
}

static void Candidate(const char* name, unsigned char dir) {
  unsigned char i;
  if (!Starts(name, token + stem)) return;
  if (!matches++) {
    Copy(common, name);
    common_length = Length(common);
    directory = dir;
  }
  else {
    for (i = 0; i < common_length && name[i]; ++i)
      if (word == 1 ? common[i] != name[i] : Fold(common[i]) != Fold(name[i])) break;
    common_length = i;
  }
}

static unsigned char Escaped(unsigned char n, unsigned char ch) {
  if (ch < 32 || ch == 127) return 0xFF;
  if (ch == ' ' || ch == '\t' || ch == '\\' || ch == '\'' || ch == '"' ||
      ch == ';' || ch == '|' || ch == '&' || ch == '<' || ch == '>' || ch == '$' || ch == '#') {
    if (n == TERMINAL_LINE) return 0xFF;
    edited[n++] = '\\';
  }
  if (n == TERMINAL_LINE) return 0xFF;
  edited[n++] = ch;
  return n;
}

static void Apply(void) {
  unsigned char i, n;
  for (n = 0; n < start; ++n) edited[n] = lines.input.text[n];
  for (i = 0; i < stem; ++i) {
    n = Escaped(n, token[i]); if (n == 0xFF) goto long_input;
  }
  for (i = 0; i < common_length; ++i) {
    n = Escaped(n, common[i]); if (n == 0xFF) goto long_input;
  }
  if (matches == 1) {
    if (word > 1 && directory) {
      if (n == TERMINAL_LINE) goto long_input;
      edited[n++] = '/';
    }
    else if (n < TERMINAL_LINE) edited[n++] = ' ';
  }
  edited[n] = 0;
  Copy(lines.input.text, edited);
  lines.input.length = lines.input.caret = lines.input.anchor = n;
  lines.input.left = 0;
  return;
long_input:
  Message(S_TERMINAL_COMPLETE_LONG);
}

static void Complete(void) {
  unsigned int at, total = 0;
  unsigned char i, action, n;
  if (lines.input.caret != lines.input.length || lines.input.anchor != lines.input.caret) {
    Message(S_TERMINAL_COMPLETE_POSITION); return;
  }
  if (!Lex()) { Message(S_TERMINAL_COMPLETE_SYNTAX); return; }
  matches = stem = 0;
  if (word == 1) {
    for (i = 0; i < sizeof(commands) / sizeof(commands[0]); ++i) Candidate(commands[i].name, 0);
  }
  else {
    action = Command(command_word);
    if (action == TERMINAL_FIND || action == TERMINAL_GREP) return; // query text, not a path
    if (!PathOptions(command_word) && action != TERMINAL_BUILD && action != COMMAND_CD && (action < TERMINAL_LIST || action > TERMINAL_HEX)) {
      Message(S_TERMINAL_NO_MATCH); return;
    }
    only_dirs = DirectoryWrite(command_word) || action == COMMAND_CD || action == TERMINAL_LIST;
    for (i = 0; token[i]; ++i) if (token[i] == '/') stem = i + 1;
    if (!stem && (Equal(token, ".") || Equal(token, ".."))) {
      if (!Resolve(token)) { Message(S_TERMINAL_NO_MATCH); return; }
      Copy(common, token); common_length = Length(common); matches = directory = 1;
      Apply(); return;
    }
    for (i = 0; i < stem; ++i) line[i] = token[i]; // not in path: Resolve writes there
    line[stem] = 0;
    if (!Resolve(stem ? (const char*)line : ".")) { Message(S_TERMINAL_NO_MATCH); return; }
    Copy(c->path, path); // FatFs needs the host's memory while its pages are mapped.
    if (ModList(c->path, 0)) { Message(S_TERMINAL_DIRECTORY_ERROR); return; }
    total = c->counts[0];
    for (at = 0; at < total; ++at) {
      if (ModEntry(at, c->entry)) { Message(S_TERMINAL_ENTRY_ERROR); return; }
      if (!only_dirs || c->entry->dir) Candidate(c->entry->name, c->entry->dir);
    }
  }
  if (!matches) { Message(S_TERMINAL_NO_MATCH); return; }
  // A shared UTF-8 prefix must not end halfway through a character.
  if (word > 1 && matches > 1)
    while (common_length && ((unsigned char)common[common_length] & 0xC0) == 0x80) --common_length;
  if (matches == 1 || common_length > Length(token + stem)) { Apply(); return; }
  // No additional shared spelling: show candidates using the console's pager.
  if (word == 1) {
    for (i = 0; i < sizeof(commands) / sizeof(commands[0]); ++i)
      if (Starts(commands[i].name, token) && !Print(commands[i].name)) return;
  }
  else for (at = 0; at < total; ++at) {
    if (ModEntry(at, c->entry)) { Message(S_TERMINAL_ENTRY_ERROR); return; }
    if ((only_dirs && !c->entry->dir) || !Starts(c->entry->name, token + stem)) continue;
    Copy(line, c->entry->name);
    n = Length(line);
    if (c->entry->dir && n < WIDTH - 1) line[n++] = '/';
    line[n] = 0;
    if (!Print(line)) return;
  }
}

unsigned char ModuleMain(TerminalCommandContext* request) {
  c = request->browser;
  Save(1);
  rows = c->rows;
  remaining = rows > LINES ? LINES : rows - 1;
  ModPanel(1 | PANEL_INLINE | PANEL_VIEW);
  Complete();
  Save(0);
  ModCaret(0xFF, 0);
  ModPanel(0);
  return 0;
}
