// Parse/execute only after the prompt yields; substantial shell work stays off
// the prompt page. Return before the host dispatches any reader or tool module.
#include "lib/terminal_console.h"
#include "lib/terminal_path.h"
#include "lib/terminal_commands.h"
#include "lib/terminal_shell.h"

unsigned char ModuleMain(TerminalCommandContext* request) {
  unsigned char action, i;
  c = request->browser;
  shell_request = request;
  Save(1);
  rows = c->rows;
  ModPanel(1 | PANEL_INLINE | PANEL_VIEW);
  // The host returns write results through a second invocation. Do not execute
  // the cleared input or add another history entry while reporting the result.
  if ((unsigned char)(request->command - TERMINAL_MKDIR) <= 5) {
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
    if (state.input.length) {
      if (state.histories == HISTORY) {
        for (i = 1; i < HISTORY; ++i) Copy(state.history[i - 1], state.history[i]);
        --state.histories;
      }
      Copy(state.history[state.histories++], state.input.text);
    }
    state.input.text[0] = 0;
    state.input.length = state.input.caret = state.input.anchor = state.input.left = 0;
  }
  Save(0);
  ModPanel(0);
  return action;
}
