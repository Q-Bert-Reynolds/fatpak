// Command dispatch after TERMINAL has returned and its page is restored.
#include "browse.h"
#include "terminal.h"
#include "../modules/runtime.h"
#include "../ui/text.h"
#include "../editor/state.h"
#include "../fatfs/fatfs.h"

extern unsigned char tile_buffer[];
extern unsigned char FileStat(const char* path, FileEntry* entry);
// This orchestration runs only after the prompt returns, so page 13 is restored.
static unsigned char Dispatch(TerminalCommandContext* request) {
  unsigned char result;
  BrowseContext* c = request->browser;
  c->terminal |= TERMINAL_WRITES | TERMINAL_COPY_HOST;
  request->document_dir = file_dir;
  for (;;) {
    module_context = request;
    result = RunModule(Str(S_TERMINAL_SHELL_PATH), MODULE_TERMCMD);
    if (result) { ShowModuleError(result); return 0; }
    result = module_status;
    if ((unsigned char)(result - TERMINAL_MKDIR) > 2) return result;
    request->command = result;
    if (result == TERMINAL_COPY) result = FileCopy(c->path, request->destination);
    else if (result == TERMINAL_MKDIR) result = f_mkdir(c->path);
    else result = f_unlink(c->path);
    request->error = result;
  }
}
// TERMCMD writes only PSRAM output and never draws rows or runs a pager. Borrow
// the console's first 128 text-cache bytes for the destination; the UI redraws
// all rows on return. This keeps FatFs's deepest allocation path off the stack.
// One-page helpers leave this WRAMX cache alone while loading/restoring pages.
static unsigned char Shell(TerminalCommandContext* request) {
  request->destination = (char*)tile_buffer;
  return Dispatch(request);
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
