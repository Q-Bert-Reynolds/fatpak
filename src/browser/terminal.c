// Read-only command dispatch after TERMINAL has returned and its page is restored.
#include "browse.h"
#include "terminal.h"
#include "../modules/runtime.h"
#include "../ui/text.h"

extern unsigned char FileStat(const char* path, FileEntry* entry);
void TerminalCommand(void* browser, unsigned char command) {
  BrowseContext* c = browser;
  TerminalCommandContext request;
  unsigned char result, opened = 0;
  request.browser = c;
  request.command = command;
  request.error = 0;
  request.size = 0;
  if (command == TERMINAL_STAT) request.error = FileStat(c->path, c->entry);
  else if (command != TERMINAL_LIST) {
    request.error = FileViewOpen(c->path);
    if (!request.error) { opened = 1; request.size = view_size; }
  }
  c->result = 0;
  module_context = &request;
  result = RunModule(Str(S_TERMINAL_READ_PATH), MODULE_TERMREAD);
  if (opened) FileViewClose();
  if (result) ShowModuleError(result);
}
