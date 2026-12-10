// Command entry protocol v1. Byte fields give the same layout on host and SM83.
// The host owns this record across module returns. Arguments/cwd use PSRAM
// descriptors; no borrowed module pointer or C stack survives a yield.
#ifndef FATPAK_MODULE_COMMAND_H
#define FATPAK_MODULE_COMMAND_H
#define COMMAND_VERSION 1
#define COMMAND_SIZE 32
#define COMMAND_BUILD 1
#define COMMAND_ASM 2
#define COMMAND_CC 3
#define COMMAND_SHELL 4 // a builtin run by TERMTOOL: help, or one with a redirection
#define COMMAND_READY 0
#define COMMAND_SERVICE 1
#define COMMAND_DONE 2
#define COMMAND_SUCCESS 0
#define COMMAND_FAILURE 1
#define COMMAND_USAGE 2
#define COMMAND_IO 126
#define COMMAND_UNAVAILABLE 127
#define COMMAND_CANCELLED 130
#define COMMAND_STOPPED 255 // TERMINAL: held B, Escape or Ctrl+C before a sequence's next command (TERMTOOL makes it 130)
#define COMMAND_NULL 0
#define COMMAND_CONSOLE 1
#define COMMAND_FILE 2
#define COMMAND_MUTATING 1
#define COMMAND_INTERACTIVE 2
#define COMMAND_RESUMABLE 4
#define COMMAND_ARG_MAX 5
#define COMMAND_ARENA_MAX 121 // the terminal's line (TERMINAL_LINE and its NUL): build's words are in its last command
#define COMMAND_STDOUT 1
#define COMMAND_STDERR 2
#define COMMAND_OUTPUT_END 1

typedef struct {
  unsigned char version, size, id, phase;
  unsigned char argc, status, loader_error, io_error;
  unsigned char arena_block[2], arena_offset[2], arena_bytes;
  unsigned char argv[COMMAND_ARG_MAX];
  unsigned char cwd_block[2], cwd_offset[2];
  unsigned char invocation[2], continuation[2];
  unsigned char input, output, diagnostic, cancel, capabilities, reserved;
} ModuleCommand;
// Optional output entry mode: a bounded chunk, acknowledged by clearing count.
typedef struct {
  unsigned char block[2], offset[2], count[2], channel, flags;
} ModuleCommandOutput;
typedef char ModuleCommandOutputSize[sizeof(ModuleCommandOutput) == 8 ? 1 : -1];
typedef char ModuleCommandSize[sizeof(ModuleCommand) == COMMAND_SIZE ? 1 : -1];

#endif
