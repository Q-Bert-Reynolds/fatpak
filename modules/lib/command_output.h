// Console chunks are copied from host-owned PSRAM between module phases.
// A partial logical line survives BSS resets in the terminal session block.
#ifndef FATPAK_COMMAND_OUTPUT_H
#define FATPAK_COMMAND_OUTPUT_H
#include "command_validate.h"
typedef struct {
  char output_text[32];
  unsigned char output_length, output_channel, output_cr;
} TerminalOutputState;
static TerminalOutputState output_state;
typedef char OutputStateSize[sizeof(TerminalOutputState) == TERMINAL_OUTPUT_BYTES ? 1 : -1];
static void OutputSave(unsigned char load) {
  unsigned char i;
  unsigned char* p = (unsigned char*)&output_state;
  Window(TERMINAL_BLOCK);
  for (i = 0; i < sizeof(output_state); ++i)
    if (load) p[i] = WINDOW[TERMINAL_OUTPUT_OFFSET + i];
    else WINDOW[TERMINAL_OUTPUT_OFFSET + i] = p[i];
}

static void OutputFlush(void) {
  output_state.output_text[output_state.output_length] = 0;
  Print(output_state.output_text);
  output_state.output_length = 0;
}
static void OutputChar(unsigned char ch) {
  unsigned char n;
  if (ch == '\n' && output_state.output_cr) { output_state.output_cr = 0; return; }
  output_state.output_cr = ch == '\r';
  if (ch == '\r' || ch == '\n') { OutputFlush(); return; }
  if (ch == '\t') {
    n = 4 - (output_state.output_length & 3);
    while (n--) OutputChar(' ');
    return;
  }
  if (ch < 32 || ch >= 127) ch = '?';
  output_state.output_text[output_state.output_length] = ch;
  output_state.output_text[output_state.output_length + 1] = 0;
  if (Segment(output_state.output_text) < output_state.output_length + 1) {
    output_state.output_text[output_state.output_length] = 0;
    OutputFlush();
  }
  output_state.output_text[output_state.output_length++] = ch;
}
static unsigned char OutputChunk(TerminalCommandContext* request) {
  ModuleCommand* cmd = &request->invocation;
  ModuleCommandOutput* out = &request->output;
  unsigned int count = out->count[0] | ((unsigned int)out->count[1] << 8);
  unsigned int at = out->offset[0] | ((unsigned int)out->offset[1] << 8);
  unsigned int i;
  unsigned char ch, handle;
  // This first host allocation is the upper half of SORT_META. Future arenas
  // need their own ownership check; descriptor bounds alone grant no access.
  if (!CommandValid(cmd) || out->block[0] != (SORT_META & 255) ||
      out->block[1] != (SORT_META >> 8) || at < 256 || at > 512 ||
      count > 256 || count > 512 - at ||
      (out->channel != COMMAND_STDOUT && out->channel != COMMAND_STDERR) ||
      out->flags & ~COMMAND_OUTPUT_END) return 1;
  handle = out->channel == COMMAND_STDOUT ? cmd->output : cmd->diagnostic;
  if (handle == COMMAND_FILE) return 1; // the file consumer owns this sink
  if (handle == COMMAND_CONSOLE) {
    if (output_state.output_channel != out->channel) {
      if (output_state.output_length) OutputFlush();
      output_state.output_cr = 0;
    }
    output_state.output_channel = out->channel;
    for (i = 0; i < count; ++i) {
      Window(SORT_META); // Print/Flush may select other windows.
      ch = WINDOW[at + i];
      OutputChar(ch);
    }
    if (out->flags & COMMAND_OUTPUT_END) {
      if (output_state.output_length) OutputFlush();
      output_state.output_cr = 0;
      output_state.output_channel = 0;
    }
  }
  out->count[0] = out->count[1] = 0; // acknowledge only a validated chunk
  return 0;
}
#endif
