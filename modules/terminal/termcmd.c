// Parse/execute only after the prompt yields; substantial shell work stays off
// the prompt page. Return before the host dispatches any reader or tool module.
#define TERMINAL_PARSE_COPY
#include "terminal_console.h"
#include "terminal_path.h"
#include "terminal_commands.h"
#include "terminal_shell.h"

unsigned char ModuleMain(TerminalCommandContext* request) {
  unsigned char action;
  c = request->browser;
  shell_request = request;
  Save(1);
  // The host returns write results through a second invocation. Do not execute
  // the cleared input or add another history entry while reporting the result.
  if ((unsigned char)(request->command - TERMINAL_MKDIR) <= 5) {
    state.last_status = request->error ? COMMAND_FAILURE : COMMAND_SUCCESS;
    if (request->error) {
      ModString(line, request->error == TERMINAL_NOT_DIRECTORY ? S_TERMINAL_NOT_DIRECTORY :
        request->error == 8 /* FR_EXIST */ ? S_NAME_EXISTS :
        request->command == TERMINAL_COPY ? S_TERMINAL_COPY_ERROR :
        request->command == TERMINAL_MOVE ? S_TERMINAL_MOVE_ERROR :
        request->command == TERMINAL_REMOVE ? S_TERMINAL_REMOVE_ERROR :
        request->command == TERMINAL_TOUCH ? S_TERMINAL_TOUCH_ERROR : S_TERMINAL_WRITE_ERROR);
      Print(line);
    }
    action = 0;
  }
  else {
    document_dir = c->terminal & TERMINAL_WRITES ? request->document_dir : "";
    action = Execute();
    if (lines.input.length) {
      // TERMTOOL needs only the command that just ran; recall lives on disk.
      Copy(LineAt(LINE_HISTORY), lines.input.text);
#ifdef HOST_TEST
      Copy(lines.history, lines.input.text); // the native tests' lines hold the whole block, and Save writes it
#endif
      state.histories = 1;
    }
    lines.input.text[0] = 0;
    lines.input.length = lines.input.caret = lines.input.anchor = lines.input.left = 0;
  }
  Save(0);
  return action;
}
