// Prepare existing browser/editor actions. Return before the host invokes any
// viewer, application, info or search module. No editor document is loaded here.
#define TERMINAL_STATE_OWNER
#define TERMINAL_LINES_ALL
#include "terminal_console.h"
#include "terminal_path.h"
#include "terminal_commands.h"
#include "terminal_parse.h"
#include "../../src/browser/viewer.h"
#include "../../src/editor/find.h"
#include <stddef.h>
#include "../lib/command_validate.h"
typedef char ArenaIsTheLine[COMMAND_ARENA_MAX == TERMINAL_LINE + 1 ? 1 : -1]; // build's words fill the last command

extern unsigned char TerminalRedirectStart(TerminalCommandContext* request, const char* manifest, const char* output);
extern unsigned char TerminalRedirectFinish(TerminalCommandContext* request, const char* summary);
extern unsigned char TerminalAsmStart(TerminalCommandContext* request, unsigned char cc);
extern unsigned char TerminalAsmStep(TerminalCommandContext* request);
extern unsigned char TerminalShell(TerminalCommandContext* request, unsigned char action, const char* input);
// The shell page's stat: this page's lookup, which fills c->entry.
unsigned char TerminalLookup(const char* name) { return Spelled(name, 2); }
static unsigned char Prepare(TerminalCommandContext* request) {
  char *command, *arg;
  unsigned char action, i, slash = 0;
  if (!state.histories) return 0;
  Copy(lines.input.text, lines.history);
  i = Parse(&command, &arg);
  state.last_status = COMMAND_USAGE; // the tool's handoff below reports success
  // TERMCMD sends help, source and every redirected command here unchecked. Arguments
  // are checked before the redirection's file is created; the shell page runs it.
  if (request->command == TERMINAL_BUILD && (!i || Command(command) != TERMINAL_BUILD)) {
    if (!i) { Say(S_TERMINAL_SYNTAX); return 0; }
    action = Command(command);
    path[0] = 0;
    if (action == TERMINAL_INFO || action == TERMINAL_CAT || action == TERMINAL_HEAD || action == TERMINAL_HEX || action == COMMAND_SOURCE) {
      if (!arg) { Say(S_TERMINAL_PATH_REQUIRED); return 0; }
    }
    else if (action == TERMINAL_LIST) { if (!arg) arg = (char*)"."; }
    else if (action == COMMAND_ECHO) arg = 0; // its words aren't paths: the shell page reads the line
    else if (action != COMMAND_HELP && action != COMMAND_PWD && action != COMMAND_HISTORY && action != TERMINAL_MODULES) {
      if (action) { Say(S_TERMINAL_REDIRECT_UNSUPPORTED); }
      else { Say(S_TERMINAL_UNKNOWN); state.last_status = COMMAND_UNAVAILABLE; }
      return 0;
    }
    else if (arg) { Say(S_TERMINAL_UNEXPECTED); return 0; }
    if (arg && !Resolve(arg)) { Say(S_TERMINAL_BAD_PATH); return 0; }
    Save(0); action = TerminalShell(request, action, path); Save(1); return action;
  }
  if (!i) return 0; // TERMCMD already checked syntax.
  i = Equal(command, "cc");
  if (i || Equal(command, "asm")) {
    // Only BuildRequest's full record has room for the invocation AsmInit writes.
    if (request->command != TERMINAL_BUILD) return 0;
    Save(0); action = TerminalAsmStart(request, i); Save(1); return action;
  }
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
    state.last_status = 0;
    return BROWSE_GREP;
  }
  if (action == TERMINAL_EDIT && !arg) {
    Copy(c->path, state.browser);
    c->length = Length(c->path);
    state.last_status = 0;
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
    state.last_status = 0;
    return BROWSE_TERMINAL;
  }
  if (action == TERMINAL_BUILD && !arg) arg = (char*)"project.gbp";
  if (!arg || !*arg) { Say(S_TERMINAL_PATH_REQUIRED); return 0; }
  if (!Resolve(arg)) { Say(S_TERMINAL_BAD_PATH); return 0; }
  if (*path) {
    if (!Spelled(path, 2)) { ModString(line, S_TERMINAL_FILE_ERROR); goto failed; }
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
      ModString(line, S_TERMINAL_TOOL_APPLICATION); goto failed;
    }
  }
  if (c->entry->dir && action != TERMINAL_OPEN && action != TERMINAL_INFO) {
    ModString(line, S_TERMINAL_TOOL_DIRECTORY); goto failed;
  }
  if (action == TERMINAL_BUILD) {
    ModuleCommand* cmd = &request->invocation;
    unsigned char n;
    if (request->command != TERMINAL_BUILD) return 0;
    for (n = 0; n < 12 && PathFold(c->entry->name[n]) == PathFold("project.gbp"[n]); ++n);
    if (n != 12) { Say(S_TERMINAL_USE_PROJECT); return 0; }
    for (n = offsetof(TerminalCommandContext, invocation); n < sizeof(*request); ++n)
      ((unsigned char*)request)[n] = 0;
    cmd->version = COMMAND_VERSION; cmd->size = COMMAND_SIZE;
    cmd->id = COMMAND_BUILD; cmd->phase = COMMAND_SERVICE;
    cmd->argc = 2; cmd->argv[1] = 6;
    Copy(lines.history, "build");
    Copy(lines.history + 6, arg);
    cmd->arena_bytes = 7 + Length(arg);
    cmd->cwd_block[0] = TERMINAL_BLOCK & 255;
    cmd->cwd_block[1] = TERMINAL_BLOCK >> 8;
    cmd->arena_block[0] = TERMINAL_LINE_BLOCK & 255; // the words, in the last command's place
    cmd->arena_block[1] = TERMINAL_LINE_BLOCK >> 8;
    cmd->arena_offset[0] = LINE_HISTORY & 255;
    cmd->arena_offset[1] = LINE_HISTORY >> 8;
    ++state.invocation;
    cmd->invocation[0] = state.invocation; cmd->invocation[1] = state.invocation >> 8;
    cmd->continuation[0] = 1;
    cmd->output = cmd->diagnostic = COMMAND_CONSOLE;
    cmd->capabilities = COMMAND_MUTATING | COMMAND_INTERACTIVE | COMMAND_RESUMABLE;
    Save(0);
    if (!TerminalRedirectStart(request, path, 0)) {
      Save(1);
      Copy(line, "build: failed\n");
      n = TerminalRedirectFinish(request, line);
      Save(1);
      return n;
    }
    Save(1);
    for (i = 0; path[i]; ++i) if (path[i] == '/') slash = i;
    path[slash] = 0;
    Copy(c->path, path);
    return TERMINAL_BUILD;
  }
  state.last_status = 0;
  Copy(c->path, path);
  if (c->entry->dir && action == TERMINAL_OPEN) {
    c->length = Length(c->path);
    c->find[0] = 0;
    c->selected = c->first = c->sorted = 0;
    return BROWSE_TERMINAL;
  }
  for (i = 0; path[i]; ++i) if (path[i] == '/') slash = i;
  c->length = slash;
  // A viewer's OPEN AS lists this folder: the browser's order and filter belong to another.
  c->sorted = 0;
  Copy(c->find, c->entry->name);
  c->view = action == TERMINAL_EDIT ? VIEW_TEXT : VIEW_AUTO;
  c->terminal |= TERMINAL_RETURN | TERMINAL_RESUME;
  return action == TERMINAL_INFO ? BROWSE_INFO : BROWSE_OPEN;
failed:
  state.last_status = COMMAND_FAILURE;
  Print(line);
  return 0;
}

extern unsigned char TerminalOutput(TerminalCommandContext* request);
extern unsigned char TerminalHistory(TerminalCommandContext* request);

unsigned char ModuleMain(TerminalCommandContext* request) {
  unsigned char action = 0;
  if (request->command == TERMINAL_COMMAND_FILE) {
    if ((request->invocation.id == COMMAND_ASM || request->invocation.id == COMMAND_CC) && request->invocation.phase == COMMAND_SERVICE)
      return TerminalAsmStep(request);
    return TerminalRedirectFinish(request, 0);
  }
  if (request->command == TERMINAL_COMMAND_OUTPUT) return TerminalOutput(request);
  if (request->command >= TERMINAL_HISTORY && request->command <= TERMINAL_EXECUTE)
    return TerminalHistory(request);
  c = request->browser;
  Save(1);
  if (request->command == TERMINAL_BUILD_RESULT) {
    ModuleCommand* cmd = &request->invocation;
    if (CommandValid(cmd) && cmd->phase == COMMAND_DONE && cmd->id >= COMMAND_BUILD && cmd->id <= COMMAND_CC) {
      state.last_status = cmd->status;
      Copy(line, cmd->id == COMMAND_ASM ? "asm" : cmd->id == COMMAND_CC ? "cc" : "build");
      Copy(line + Length(line), !cmd->status ? ": OK" : cmd->status == COMMAND_UNAVAILABLE ? ": unavailable" :
        cmd->status == COMMAND_CANCELLED ? ": cancelled" : ": failed");
      if ((cmd->status ? cmd->diagnostic : cmd->output) == COMMAND_CONSOLE) Print(line);
      if ((cmd->status ? cmd->diagnostic : cmd->output) != COMMAND_FILE) line[0] = 0;
      else Copy(line + Length(line), "\n");
      Save(0);
      action = TerminalRedirectFinish(request, line);
      Save(1);
    }
  }
  else {
    action = Prepare(request);
    lines.input.text[0] = 0;
  }
  Save(0);
  return action;
}
