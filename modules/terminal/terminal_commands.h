#ifndef FATPAK_TERMINAL_COMMANDS_H
#define FATPAK_TERMINAL_COMMANDS_H
#define COMMAND_HELP 9
#define COMMAND_PWD 10
#define COMMAND_CD 11
#define COMMAND_CLEAR 12
#define COMMAND_HISTORY 13

typedef struct { const char* name; unsigned char action; } TerminalCommandEntry;
static const TerminalCommandEntry commands[] = {
  {"help", COMMAND_HELP}, {"pwd", COMMAND_PWD}, {"cd", COMMAND_CD},
  {"ls", TERMINAL_LIST}, {"stat", TERMINAL_INFO}, {"cat", TERMINAL_CAT},
  {"more", TERMINAL_CAT}, {"head", TERMINAL_HEAD}, {"hexdump", TERMINAL_HEX},
  {"clear", COMMAND_CLEAR}, {"history", COMMAND_HISTORY}, {"modules", TERMINAL_MODULES},
  {"mkdir", TERMINAL_MKDIR}, {"rmdir", TERMINAL_RMDIR}, {"cp", TERMINAL_COPY},
  {"mv", TERMINAL_MOVE}, {"rm", TERMINAL_REMOVE}, {"touch", TERMINAL_TOUCH},
  {"edit", TERMINAL_EDIT}, {"open", TERMINAL_OPEN}, {"run", TERMINAL_RUN},
  {"find", TERMINAL_FIND}, {"grep", TERMINAL_GREP}, {"build", TERMINAL_BUILD}, {"asm", TERMINAL_BUILD}, {"cc", TERMINAL_BUILD}
};
static unsigned char DirectoryWrite(const char* name) {
  return Equal(name, "mkdir") || Equal(name, "rmdir");
}
static unsigned char PairCommand(const char* name) {
  return Equal(name, "cp") || Equal(name, "mv");
}
static unsigned char PathOptions(const char* name) {
  return DirectoryWrite(name) || PairCommand(name) || Equal(name, "rm") || Equal(name, "touch") ||
    Equal(name, "edit") || Equal(name, "open") || Equal(name, "run") ||
    Equal(name, "build") || Equal(name, "stat") || Equal(name, "find") || Equal(name, "grep");
}
// Option spelling shared by parsing and completion. Zero means not an option.
static unsigned char ListOption(const char* text) {
  if (Equal(text, "-a")) return TERMINAL_ALL;
  if (Equal(text, "-l")) return TERMINAL_LONG;
  if (Equal(text, "-al") || Equal(text, "-la")) return TERMINAL_ALL | TERMINAL_LONG;
  return 0;
}
static unsigned char Command(const char* name) {
  unsigned char i;
  for (i = 0; i < sizeof(commands) / sizeof(commands[0]); ++i)
    if (Equal(name, commands[i].name)) return commands[i].action;
  return 0;
}
#endif
