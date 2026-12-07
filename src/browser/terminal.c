// Command dispatch after TERMINAL has returned and its page is restored.
#include "browse.h"
#include "terminal.h"
#include "../modules/runtime.h"
#include "../ui/text.h"
#include "../editor/state.h"
#include "../fatfs/fatfs.h"

extern unsigned char FileStat(const char* path, FileEntry* entry);
// This orchestration runs only after the prompt returns, so page 13 is restored.
static unsigned char Shell(TerminalCommandContext* request) {
  unsigned char result;
  BrowseContext* c = request->browser;
  c->terminal |= TERMINAL_WRITES;
  request->document_dir = file_dir;
  for (;;) {
    module_context = request;
    result = RunModule(Str(S_TERMINAL_SHELL_PATH), MODULE_TERMCMD);
    if (result) { ShowModuleError(result); return 0; }
    if ((unsigned char)(module_status - TERMINAL_MKDIR) > 1) return module_status;
    request->command = module_status;
    request->error = module_status == TERMINAL_MKDIR ? f_mkdir(c->path) : f_unlink(c->path);
  }
}
void TerminalCommand(void* browser, unsigned char command) {
  BrowseContext* c = browser;
  TerminalCommandContext request;
  unsigned char result, opened = 0;
  request.browser = c;
  request.command = command;
  request.error = 0;
  if (command == TERMINAL_EXECUTE) {
    command = request.command = Shell(&request);
    if (!command) return;
  }
  if (command == TERMINAL_STAT) request.error = FileStat(c->path, c->entry);
  else if (command >= TERMINAL_CAT && command <= TERMINAL_HEX) {
    request.error = FileViewOpen(c->path);
    if (!request.error) { opened = 1; request.size = view_size; }
  }
  c->result = 0;
  module_context = &request;
  result = RunModule(Str(command == TERMINAL_COMPLETE ? S_TERMINAL_EDIT_PATH : S_TERMINAL_READ_PATH),
    command == TERMINAL_COMPLETE ? MODULE_TERMEDIT : MODULE_TERMREAD);
  if (opened) FileViewClose();
  if (command == TERMINAL_LIST) FileDirectory(FS_DIR_CLOSE, 0, 0);
  if (result) ShowModuleError(result);
}
