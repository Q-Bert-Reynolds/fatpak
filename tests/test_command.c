// Public command records have a byte-defined ABI and bounded argument data.
#include <assert.h>
#include <string.h>
#include <stdio.h>
#define COMMAND_ARGUMENTS
#include "../modules/lib/command_validate.h"
int main(void) {
  ModuleCommand c = {0};
  c.version = COMMAND_VERSION; c.size = COMMAND_SIZE;
  assert(sizeof(c) == 32 && CommandValid(&c));
  c.argc = 3; c.argv[1] = 6; c.argv[2] = 7; c.arena_bytes = 13;
  const char arena[] = "build\0\0a b c";
  assert(CommandWords(&c, arena)); // an empty quoted argument remains a word
  c.argv[2] = 13; assert(!CommandValid(&c)); c.argv[2] = 7;
  c.arena_bytes = 12; assert(!CommandWords(&c, arena)); c.arena_bytes = 13;
  c.argc = COMMAND_ARG_MAX + 1; assert(!CommandValid(&c)); c.argc = 3;
  c.arena_bytes = COMMAND_ARENA_MAX + 1; assert(!CommandValid(&c)); c.arena_bytes = 13;
  c.version++; assert(!CommandValid(&c)); c.version--;
  c.size--; assert(!CommandValid(&c)); c.size++;
  c.reserved = 1; assert(!CommandValid(&c)); c.reserved = 0;
  c.phase = COMMAND_DONE + 1; assert(!CommandValid(&c));
  c.phase = COMMAND_READY;
  c.arena_offset[1] = 1; c.arena_offset[0] = 250; assert(!CommandValid(&c));
  c.arena_offset[1] = c.arena_offset[0] = 0;
  c.cwd_offset[1] = 2; assert(!CommandValid(&c)); c.cwd_offset[1] = 0;
  c.output = c.diagnostic = COMMAND_FILE; assert(CommandValid(&c));
  c.input = COMMAND_FILE; assert(!CommandValid(&c)); c.input = COMMAND_NULL;
  c.output = COMMAND_FILE + 1; assert(!CommandValid(&c)); c.output = COMMAND_CONSOLE;
  c.cancel = 2; assert(!CommandValid(&c)); c.cancel = 1;
  assert(CommandWords(&c, arena)); c.cancel = 0;
  c.phase = COMMAND_SERVICE; c.continuation[0] = 1;
  assert(CommandWords(&c, arena));
  c.phase = COMMAND_DONE; c.status = COMMAND_UNAVAILABLE; c.loader_error = 4;
  assert(CommandWords(&c, arena) && c.status != c.loader_error);
  puts("Versioned command layout, argument bounds, empty words and result channels passed");
}
