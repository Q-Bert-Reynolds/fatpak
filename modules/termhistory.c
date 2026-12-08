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
#include "lib/terminal_console.h"
#include "lib/terminal_history.h"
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

#include "lib/command_output.h"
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
