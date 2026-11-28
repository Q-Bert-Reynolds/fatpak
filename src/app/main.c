// Startup services and initial screen selection.
#include "main.h"
#include "../keyboard/keyboard.h"
#include "../keyboard/test.h"
#include "dialogs.h"
#include "language.h"
#include "../editor/document.h"
#include "../editor/editor.h"
#include "../editor/state.h"
#include "../editor/view.h"
#include "../editor/text_buffer.h"
#include "../editor/undo.h"
#include "../fatfs/file_api.h"
#include "../modules/runtime.h"
#include "../sgb/client.h"
#include "../ui/dialogs.h"
#include "../ui/render.h"
#include "../ui/screen.h"
#include "../ui/text.h"
#include "../ui/theme.h"

static const char loading_text[] = "Loading..."; // before the strings are loaded
static const char no_data[] = "NO EDITOR.DAT"; // without it there are no strings
static const char startup_name[] = "FatPak";

void AppMain(void) {
  // A cold start's settings and theme from the swap file (one sector) before anything is drawn, so
  // the screen isn't the built-in theme until the rest loads. The VWF font is resident: then the
  // normal bars before the rest of the card IO.
  FileLoadSwap(1);
  EditorSetup();
  EditorInit();
  ThemeApply(); // PSRAM settings survive a reset; a cold start learns the theme from the swap below
  render_text = 0;
  BeginView(1);
  ClearScreen();
  DrawRow(HEADER_LINE, 1, startup_name);
  DrawRow(STATUS_LINE, 1, "");
  ShowBusy(loading_text);
  FileBackupSave(); // back up game RAM before loading recovery or font data
  if (!FileLoadData("/GBCSYS/EDITOR.DAT")) {
    data_loaded = 1;
    // SGBSetDefaultBorder();
  }
  FileLoadSwap(0); // before recovering the gap layout
  tb_Load();
  EditorInit();
  ThemeApply();
  if (LoadLanguage()) ShowMessage(Str(S_LANGUAGE_MISSING)); // the setting's, now that it's known
  if (kb_driver != 1 && !(sys_info & SYS_INFO_SGB)) KeyboardSetup(0); // (an SGB's below)
  if (!lang_count) ShowMessage(no_data);
  if (backup_skipped) ShowMessage(Str(S_SAVE_NOT_BACKED_UP));
  ShowModuleRestart();
  session_open = modified; // legacy swap without a session: keep recoverable edits
  FileSession(0, 255);
  if (!session_open) {
    tb_Clear();
    file_name[0] = 0;
    modified = 0;
  }
  SetLang();
  UndoClear(modified);
  HideBox();
  SGBBegin();
  // the SGB's drivers (the SNES mouse with the keyboard chosen, or none) once fullscreen has taken over: the
  // kernel reads the mouse there, no BIOS bridge to upload (at 160x144 it's uploaded now)
  if (sys_info & SYS_INFO_SGB) KeyboardSetup(2);
  if (session_open) Refresh();
  else { // replace the loading view with the browser (which draws it: no empty screen first, half a second on SGB)
    ClearScreen();
    dirty = 1;
    OpenFile();
  }

  Editor();
}
