#ifndef FATPAK_MODULE_COMMAND_VALIDATE_H
#define FATPAK_MODULE_COMMAND_VALIDATE_H
#include "command.h"
// Validate untrusted entry records before following descriptors. The caller
// also bounds each descriptor against its owned PSRAM allocation.
static unsigned char CommandValid(const ModuleCommand* c) {
  unsigned char i;
  if (c->version != COMMAND_VERSION || c->size != COMMAND_SIZE ||
      c->argc > COMMAND_ARG_MAX || c->arena_bytes > COMMAND_ARENA_MAX ||
      c->phase > COMMAND_DONE || c->reserved || c->cancel > 1 ||
      c->input > COMMAND_CONSOLE || c->output > COMMAND_CONSOLE ||
      c->diagnostic > COMMAND_CONSOLE || c->capabilities & ~7 ||
      c->arena_offset[1] > 1 || c->cwd_offset[1] > 1 ||
      ((unsigned int)c->arena_offset[1] << 8) + c->arena_offset[0] + c->arena_bytes > 512) return 0;
  for (i = 0; i < c->argc; ++i) if (c->argv[i] >= c->arena_bytes) return 0;
  return 1;
}
// Define COMMAND_ARGUMENTS to include the copied-arena walker in small modules.
#ifdef COMMAND_ARGUMENTS
// Check a copied argument arena before using words. Empty arguments survive.
static unsigned char CommandWords(const ModuleCommand* c, const char* arena) {
  unsigned char i, n;
  if (!CommandValid(c)) return 0;
  for (i = 0; i < c->argc; ++i) {
    n = c->argv[i];
    while (n < c->arena_bytes && arena[n]) ++n;
    if (n == c->arena_bytes) return 0;
  }
  return 1;
}
#endif
#endif
