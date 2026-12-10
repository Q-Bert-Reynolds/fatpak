#ifndef FATPAK_TERMINAL_H
#define FATPAK_TERMINAL_H
#include "../constants.h"
#include "../../modules/lib/command.h"
#define TERMINAL_RESUME 2 // BrowseContext.terminal bit: keep the saved browser path on command return
#define TERMINAL_WRITES 4 // host advertises the directory-write request protocol
#define TERMINAL_COPY_HOST 8 // host supplies the appended copy destination buffer
#define TERMINAL_FILES_HOST 16 // mv/rm/touch, destination buffer and appended document filename
#define TERMINAL_TOOLS_HOST 32 // host routes edit/open/run/stat/find/grep requests
#define TERMINAL_COMMANDS_HOST 128 // versioned command context and project builds
#define TERMINAL_RETURN 64 // a tool returns to this terminal session
#define TERMINAL_SETTINGS 1 // console saved its session; host opens Settings
#define TERMINAL_LIST 2
#define TERMINAL_STAT 3
#define TERMINAL_CAT 4
#define TERMINAL_HEAD 5
#define TERMINAL_HEX 6
#define TERMINAL_COMPLETE 7
#define TERMINAL_MODULES 8
#define TERMINAL_HISTORY 9
#define TERMINAL_HISTORY_INIT 10
#define TERMINAL_HISTORY_UP 11
#define TERMINAL_HISTORY_DOWN 12
#define TERMINAL_EXECUTE 14
#define TERMINAL_MKDIR 15
#define TERMINAL_RMDIR 16
#define TERMINAL_COPY 17
#define TERMINAL_MOVE 18
#define TERMINAL_REMOVE 19
#define TERMINAL_TOUCH 20
#define TERMINAL_OPEN 21
#define TERMINAL_EDIT 22
#define TERMINAL_RUN 23
#define TERMINAL_INFO 24
#define TERMINAL_FIND 25
#define TERMINAL_GREP 26
#define TERMINAL_BUILD 27
#define TERMINAL_BUILD_RESULT 28
#define TERMINAL_COMMAND_OUTPUT 29
#define TERMINAL_COMMAND_FILE 30 // host rename/unlink between output phases
#define TERMINAL_GIT 31 // GIT.MOD, run like TERMREAD (notes/GIT.md)
#define TERMINAL_NOT_DIRECTORY 0xFE
#define TERMINAL_ALL 1
#define TERMINAL_LONG 2

// Host-owned, live only while a terminal helper runs; no module pointers survive a return.
typedef struct {
  void* browser; // BrowseContext, host-owned path/entry/list counters
  unsigned long size; // valid only after a successful file-view open
  unsigned char command, error;
  const char* document_dir; // present only when TERMINAL_WRITES is advertised
  char* destination; // host-owned PATH_SIZE bytes, with COPY_HOST or FILES_HOST
  const char* document_name; // present only with TERMINAL_FILES_HOST
  ModuleCommand invocation; // BUILD/BUILD_RESULT/COMMAND_OUTPUT/COMMAND_FILE with COMMANDS_HOST
  ModuleCommandOutput output; // COMMAND_OUTPUT descriptor, host-owned
} TerminalCommandContext;

unsigned char TerminalCommand(void* browser, unsigned char command);
#endif
