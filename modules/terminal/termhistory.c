// Independent console buffers on the history page; only PSRAM crosses phases.
#ifndef HOST_TEST
#define CommandValid history_CommandValid
#define Copy history_Copy
#define Equal history_Equal
#define Length history_Length
#define Slot history_Slot
#define Transfer history_Transfer
#define OpenStream history_OpenStream
#define SeekStream history_SeekStream
#define Flush history_Flush
#define Save history_Save
#define Segment history_Segment
#define Print history_Print
#define state history_state
#define c history_c
#define path history_path
#define line history_line
#define piece history_piece
#define rows history_rows
#define visible history_visible
#define offset history_offset
#define stream_buffer history_stream_buffer
#endif
// History is a separate phase of TERMTOOL; only PSRAM state crosses pages.
#define TERMINAL_HISTORY_WRITER
#define TERMINAL_HISTORY_READER
#include "terminal_console.h"
#include "terminal_history.h"
extern unsigned char TerminalAsmParse(TerminalCommandContext* request);
extern unsigned char TerminalRedirectParse(TerminalCommandContext* request);
extern unsigned char TerminalRedirectOutput(TerminalCommandContext* request);
unsigned char TerminalHistory(TerminalCommandContext* request) {
  unsigned int index;
  c = request->browser;
  Save(1);
  if (request->command == TERMINAL_EXECUTE) {
    HistoryAppend();
    state.recalled = state.history_count;
  }
  else if (request->command == TERMINAL_HISTORY) {
    for (index = 0; index < state.history_count; ++index)
      if (!HistoryRead(index, line) || !Print(line)) break;
  }
  else if (request->command >= TERMINAL_HISTORY_INIT && request->command <= TERMINAL_HISTORY_DOWN) {
    if (request->command == TERMINAL_HISTORY_INIT) {
      HistoryLoad();
      state.recalled = state.history_count;
    }
    else {
      if (!state.input.length) state.recalled = state.history_count;
      if (request->command == TERMINAL_HISTORY_UP && state.recalled) --state.recalled;
      if (request->command == TERMINAL_HISTORY_DOWN && state.recalled < state.history_count) ++state.recalled;
      if (state.recalled == state.history_count) line[0] = 0;
      else if (!HistoryRead(state.recalled, line)) goto saved;
      Copy(state.input.text, line);
      state.input.length = state.input.caret = state.input.anchor = Length(line);
      state.input.left = 0;
    }
  }
saved:
  Save(0);
  if (request->command == TERMINAL_EXECUTE) {
    TerminalRedirectParse(request);
    return TerminalAsmParse(request);
  }
  return 0;
}

// A project build writes its ROM and build.log/.cache/.obj after a redirection
// sink opens; installing the log over them would destroy the build. The ROM's
// name is in project.gbp, so every .gb/.gbc target is refused as well.
static unsigned char BuildFold(unsigned char ch) { return ch >= 'a' && ch <= 'z' ? ch - 32 : ch; }
static unsigned char BuildSame(const char* a, const char* b) {
  while (*a && BuildFold(*a) == *b) { ++a; ++b; }
  return !*a && !*b;
}
unsigned char TerminalBuildOutput(const char* target, const char* manifest) {
  unsigned char i, slash = 0, dot = 0, folder = 0;
  for (i = 0; target[i]; ++i) {
    if (target[i] == '/') slash = i;
    else if (target[i] == '.') dot = i;
  }
  if (dot > slash && (BuildSame(target + dot, ".GB") || BuildSame(target + dot, ".GBC"))) return 1;
  for (i = 0; manifest[i]; ++i) if (manifest[i] == '/') folder = i;
  if (folder != slash) return 0;
  for (i = 0; i < slash; ++i) if (BuildFold(target[i]) != BuildFold(manifest[i])) return 0;
  target += slash + 1;
  return BuildSame(target, "BUILD.LOG") || BuildSame(target, "BUILD.CACHE") || BuildSame(target, "BUILD.OBJ");
}

#include "../lib/command_output.h"
unsigned char TerminalOutput(TerminalCommandContext* request) {
  if ((request->output.channel == COMMAND_STDOUT ? request->invocation.output :
      request->invocation.diagnostic) == COMMAND_FILE) return TerminalRedirectOutput(request);
  c = request->browser;
  Save(1);
  OutputSave(1);
  request->error = OutputChunk(request);
  OutputSave(0);
  Save(0);
  return 0;
}
