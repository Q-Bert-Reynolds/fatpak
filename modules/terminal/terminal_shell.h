#ifndef FATPAK_TERMINAL_SHELL_H
#define FATPAK_TERMINAL_SHELL_H
static const char* document_dir;
static TerminalCommandContext* shell_request;
#include "terminal_parse.h"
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
  // TERMTOOL's shell page validates and runs a redirected command (it was echoed).
  if (state.options & 128) { state.last_status = COMMAND_USAGE; return TERMINAL_BUILD; }
  // A sequence's command was echoed with its whole line.
  if (!(state.options & TERMINAL_QUIET)) {
    Copy(Copy(line, ">"), state.input.text);
    Print(line);
  }
  // Failures below are usage errors unless marked; a returned action's module
  // reports its own result. An empty line keeps the last one.
  if (!Parse(&command, &arg)) { state.last_status = COMMAND_USAGE; Print("Syntax: command [word]"); return 0; }
  if (!*command) return 0;
  state.last_status = COMMAND_USAGE;
  action = Command(command);
  if (action == TERMINAL_BUILD || action == COMMAND_HELP || action == COMMAND_SOURCE) {
    if (c->terminal & TERMINAL_COMMANDS_HOST) return TERMINAL_BUILD;
    goto unavailable;
  }
  if (action >= TERMINAL_OPEN && action <= TERMINAL_GREP) {
    if (c->terminal & TERMINAL_TOOLS_HOST) return action;
    goto unavailable;
  }
  if (action >= TERMINAL_COPY && action <= TERMINAL_TOUCH) {
    if (!(c->terminal & (action == TERMINAL_COPY ? TERMINAL_COPY_HOST : TERMINAL_FILES_HOST))) goto unavailable;
    if (!arg || !*arg || (action <= TERMINAL_MOVE && (!second_argument || !*second_argument))) {
      ModString(line, S_TERMINAL_PATH_REQUIRED); Print(line); return 0;
    }
    spelling_error = 0;
    if (!Resolve(arg) || !*path) goto file_path_error;
    i = Spelled(path, action == TERMINAL_TOUCH ? 1 : 2);
    if (!i) goto file_path_error;
    if (i == 1 && c->entry->dir && action != TERMINAL_MOVE && !(state.options & TERMINAL_RECURSIVE)) {
      state.last_status = COMMAND_FAILURE;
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
    if (Contains(shell_request->destination, path)) { // a folder into itself or below
      state.last_status = COMMAND_FAILURE;
      ModString(line, action == TERMINAL_MOVE ? S_TERMINAL_MOVE_INSIDE : S_TERMINAL_COPY_INSIDE); Print(line); return 0;
    }
    if (!Spelled(path, 1)) goto file_path_error;
    Copy(c->path, shell_request->destination);
    Copy(shell_request->destination, path);
    return action;
file_busy:
    state.last_status = COMMAND_FAILURE;
    ModString(line, S_TERMINAL_FILE_BUSY); Print(line); return 0;
file_path_error:
    state.last_status = COMMAND_FAILURE;
    ModString(line, S_TERMINAL_WRITE_PATH); Print(line); return 0;
  }
  if (action == TERMINAL_MKDIR || action == TERMINAL_RMDIR) {
    if (!(c->terminal & TERMINAL_WRITES)) goto unavailable;
    if (!arg || !*arg) { ModString(line, S_TERMINAL_PATH_REQUIRED); Print(line); return 0; }
    if (!Resolve(arg)) { Print("Invalid/long path"); return 0; }
    state.last_status = COMMAND_FAILURE;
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
    if (ModList(c->path, 0)) { state.last_status = COMMAND_FAILURE; Print("Cannot read directory"); }
    else { state.last_status = 0; Copy(state.cwd, path); }
    return 0;
  }
  if (!action) {
    state.last_status = COMMAND_UNAVAILABLE;
    Print("Unknown command. Try help.");
    return 0;
  }
  if (arg) { Print("Unexpected argument"); return 0; }
  state.last_status = 0;
  if (action == COMMAND_PWD) Print(state.cwd[0] ? (const char*)state.cwd : "/");
  else if (action == COMMAND_CLEAR) {
    if (state.spool) { Flush(); state.cleared = state.total; }
    else state.count = state.next = 0;
  }
  else if (action == COMMAND_HISTORY) {
    return TERMINAL_HISTORY;
  }
  else if (action == TERMINAL_MODULES) return TERMINAL_MODULES;
  return 0;
unavailable:
  state.last_status = COMMAND_UNAVAILABLE;
  ModString(line, S_TERMINAL_WRITE_HOST); Print(line); return 0;
}


#endif
