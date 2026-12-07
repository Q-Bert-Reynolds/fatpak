#ifndef FATPAK_TERMINAL_H
#define FATPAK_TERMINAL_H
#define TERMINAL_RESUME 2 // BrowseContext.terminal bit: keep the saved browser path on command return
#define TERMINAL_SETTINGS 1 // console saved its session; host opens Settings
#define TERMINAL_LIST 2
#define TERMINAL_STAT 3
#define TERMINAL_CAT 4
#define TERMINAL_HEAD 5
#define TERMINAL_HEX 6
#define TERMINAL_COMPLETE 7
#define TERMINAL_MODULES 8
#define TERMINAL_EXECUTE 14
#define TERMINAL_ALL 1
#define TERMINAL_LONG 2

// Host-owned, live only while a terminal helper runs; no module pointers survive a return.
typedef struct {
  void* browser; // BrowseContext, host-owned path/entry/list counters
  unsigned long size;
  unsigned char command, error;
} TerminalCommandContext;

void TerminalCommand(void* browser, unsigned char command);
#endif
