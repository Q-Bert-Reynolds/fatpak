// Modal filename editing: NAME.MOD (modules/name.c) edits it; here, the host's side.
#include "document.h"
#include "ask_name.h"
#include "editor.h"
#include "state.h"
#include "view.h"
#include "../browser/paths.h"
#include "../modules/runtime.h"
#include "../ui/render.h"
#include "../ui/screen.h"
#include "../ui/text.h"

unsigned char name_row;

// NO_PROMPT edits name_row in the browser; other callers use the header, after the prompt string, with the
// folder in the status bar. Returns 0 on cancel, 1 after editing, 2 when accepting an unchanged name.
// The path is a string (S_NAME_PATH): Str's buffer is resident, as RunModule's loader needs
unsigned char AskName(char* value, unsigned int prompt) {
  NameContext c;
  unsigned char result;
  *ToLatin1(c.name, value, FS_NAME_SIZE - 1) = 0;
  c.status[0] = 0;
  if (prompt != NO_PROMPT && bars && render_text) PutPath(PutStr(c.status, S_IN_FOLDER), file_dir, 28);
  c.prompt = prompt;
  c.row = name_row;
  c.bars = bars;
  c.stride = screen_stride;
  EditorShowCursor(0);
  NoHighlight();
  module_context = &c;
  if ((result = RunModule(Str(S_NAME_PATH), MODULE_NAME))) {
    ShowModuleError(result);
    return 0;
  }
  if ((result = module_status) == 1) {
    ToFileName(value, c.name);
    dirty = 1;
  }
  return result;
}
