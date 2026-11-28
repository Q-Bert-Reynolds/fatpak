// SD file browser. Opening text and games uses their feature APIs.
#include "browser.h"
#include "viewer.h"
#include "info.h"
#include "../app/dialogs.h"
#include "../app/menu.h"
#include "paths.h"
#include "../editor/editor.h"
#include "../editor/document.h"
#include "../editor/help.h"
#include "../editor/osk.h"
#include "../editor/state.h"
#include "../editor/settings.h"
#include "../editor/text_buffer.h"
#include "../editor/view.h"
#include "../fatfs/file_api.h"
#include "../game/loader.h"
#include "../input.h"
#include "../ui/dialogs.h"
#include "../ui/render.h"
#include "../ui/screen.h"
#include "../ui/scrollbar.h"
#include "../ui/text.h"
#include "../ui/icons.h"
#include "../modules/runtime.h"
#include "../sgb/client.h"

#include "browse.h"

#define LIST_ROWS      ((unsigned char)(screen_rows - 2)) // file browser rows between the bars
#define FR_DENIED      7 // FRESULTs for DELETE's messages (fatfs/lib/ff.h)
#define FR_LOCKED      16

static FileEntry entry; // the selection's (BROWSER.MOD reads it here through its context)
static unsigned char clipboard_cut;

// shows a string in the status bar until a key is pressed
static void ListMessage(unsigned int text) {
  HideBox();
  DrawRow(STATUS_LINE, 1, Str(text));
  EditorDraw();
  WaitDismiss();
}

static void BrowserError(unsigned char result) {
  if (!result) return;
  if (result == 8) ListMessage(S_NAME_EXISTS);
  else if (result == 7) ListMessage(S_CANT_PASTE);
  else if (result == 6) ListMessage(S_INVALID_NAME);
  else ListMessage(S_SD_FAILED);
}

// FILE > DELETE: asks first, path is the selection's
static void DeleteSelected(const char* path) {
  char title[FS_NAME_SIZE + LANG_MAX];
  unsigned char result;
  PutStr(ToLatin1(PutStr(title, S_PART(S_DELETE_TITLE, 0)), entry.name, FS_NAME_SIZE - 1), S_PART(S_DELETE_TITLE, 1));
  if (Choose(title, S_NO, 2, 0) != 1) return;
  ShowBusy(Str(S_DELETING));
  result = FileDelete(path);
  if (result == FR_DENIED) ListMessage(entry.dir ? S_FOLDER_NOT_EMPTY : S_READ_ONLY);
  else if (result == FR_LOCKED) ListMessage(S_FILE_IS_OPEN);
  else BrowserError(result);
}

// Paths in the file clipboard are independent of the editor's text clipboard.
// The caller reloads the directory after this, because transfers borrow its marks.
// Returns 0, ACTION_RENAME, or ACTION_OPEN + a VIEW_* mode for the selection; a viewer's (mode, viewer.h)
// 0 to go on, ACTION_CLOSE, ACTION_REBUILD or ACTION_OPEN + a mode. A viewer's map stays under its boxes
// (GBC, SGB fullscreen; DMG has no tiles for them) until a whole screen of text: HELP, INFO, a setting's
unsigned char BrowserMenu(char* path, char* clipboard, unsigned char mode) {
  unsigned char menu = 0, item = 2, view = 0, length = 0, result, viewer = mode >= MENU_VIEWER, first, count, off;
  const char* name;
  while (path[length]) ++length;
  if (viewer && !render_gbc && !(sys_info & SYS_INFO_SGBFS)) ModuleAPIBackground(0, 0);
  if (mode != MENU_INFO_KEY) while (1) {
    menu = Choose(0, viewer ? S_MENU_FILE : S_BMENU_FILE, 5, menu);
    if (menu >= BACK) return 0;
    if (menu == 4) {
      if (viewer) return ACTION_CLOSE;
      if (doc_large) {
        FileCloseLarge();
        tb_Clear();
        file_name[0] = 0;
        modified = 0;
      }
      SettingsSave();
      ShowBusy(Str(S_RESTARTING));
      result = FileSaveSwap();
      if (!result) RestartDevice();
      BrowserError(result);
      return 0;
    }
    if (menu == 3) {
      ModuleAPIBackground(0, 0);
      ShowBrowserHelp();
      return 0;
    }
    if (menu == 2) {
      if (PreferencesMenu(mode == MENU_MAP ? 2 : 1) == BACK) continue;
      // the swap file keeps the settings over a power cycle (the editor writes it when idle, the browser
      // never did); the browser lists its folder again after, its reads used the FatFs buffer
      if (!viewer) SettingsSaveSwap();
      return 0;
    }
    // FILE: OPEN, OPEN AS, INFO, RENAME, DELETE; a viewer's OPEN AS, INFO (the map's REBUILD first, at
    // OPEN's index). EDIT: CUT, COPY, PASTE; a viewer's COPY
    first = menu ? S_BEDIT_CUT : S_FILE_OPEN;
    count = menu ? 3 : 5;
    off = 0;
    if (viewer) {
      off = 1;
      first = menu ? S_BEDIT_COPY : S_VFILE_OPEN_AS;
      count = menu ? 1 : 2;
      if (!menu && mode == MENU_MAP) {
        off = 0;
        first = S_VFILE_REBUILD;
        count = 3;
      }
    }
    item = 0;
    while (((item = Choose(0, first, count, item)) < BACK ? (item += off) : item) == 1 && !menu &&
           (view = Choose(0, S_VIEW_TEXT, 3, 0)) == BACK) item -= off; // OPEN AS's B goes back to FILE
    if (item == BACK) continue;
    if (item == CANCEL || view == CANCEL) return 0;
    break;
  }
  if (menu && item == 2) {
    if (!clipboard[0]) { ListMessage(S_CLIPBOARD_EMPTY); return 0; }
    name = clipboard;
    for (item = 0; clipboard[item]; ++item) if (clipboard[item] == '/') name = clipboard + item + 1;
    if (!JoinPath(path + length, "", name, FS_NAME_SIZE + 1)) return 0;
    ShowBusy(Str(clipboard_cut ? S_MOVING : S_COPYING));
    result = clipboard_cut ? FileRename(clipboard, path) : FileCopy(clipboard, path);
    if (!result && clipboard_cut) clipboard[0] = 0;
  }
  else {
    if (!entry.name[0]) { ListMessage(S_SELECT_FILE); return 0; }
    if (!menu) {
      if (mode == MENU_MAP && !item) return ACTION_REBUILD;
      if (item < 2) return ACTION_OPEN + (item ? view + 1 : VIEW_AUTO);
      if (item == 3) return ACTION_RENAME;
      if (mode == MENU_INFO) return 0; // (its own page)
      result = JoinPath(path + length, "", entry.name, FS_NAME_SIZE + 1);
      if (item == 2) {
        if (result) result = ShowFileInfo(path, &entry, clipboard);
        path[length] = 0;
        return result;
      }
      if (result) DeleteSelected(path);
      path[length] = 0;
      return 0;
    }
    JoinPath(path + length, "", entry.name, FS_NAME_SIZE + 1);
    CopyName(clipboard, path);
    clipboard_cut = !item;
    path[length] = 0;
    return 0;
  }
  path[length] = 0;
  BrowserError(result);
  return 0;
}

// the list's layout: the browser's font, its bars, no cursor or on-screen keyboard
static void ListLayout(void) {
  if (osk_shown) OSKShow(0);
  osk_shown = 0;
  font = TEXT_FONT(FONT_VWF);
  SetFont(font);
  render_text = 0;
  EditorShowCursor(0);
  bars = 1;
  tb_rows = LIST_ROWS;
  Layout();
  NoHighlight();
}

// BROWSER.MOD once (its path a string: Str's buffer is resident, FIXED has no room), returns its request
static unsigned char RunBrowser(BrowseContext* c) {
  unsigned char result;
  c->rows = tb_rows;
  c->stride = screen_stride;
  module_context = c;
  if ((result = RunModule(Str(S_BROWSER_PATH), MODULE_BROWSER))) {
    ShowModuleError(result);
    return BROWSE_CLOSE;
  }
  return module_status;
}

// the file browser (BROWSER.MOD, src/browser/browse.h) until a file is opened into the text buffer: returns
// 1 if one was. Its requests are carried out here, then it runs again in the same place
unsigned char Browse(void) {
  BrowseContext c;
  char clipboard[PATH_SIZE + FS_NAME_SIZE];
  unsigned char result, request, old_bars, opened = 0, editor_font = font, editor_osk = osk_shown;
  clipboard[0] = 0;
  CopyName(c.path, file_dir);
  c.find[0] = 0;
  c.entry = &entry;
  c.counts = &fs_count;
  c.selected = c.first = 0;
  c.start = BROWSE_LIST;
  ListLayout();
  if ((result = FileMount())) ShowError(result, S_SD_FAILED);
  else while (1) {
    ListLayout();
    request = RunBrowser(&c);
    result = c.path[c.length];
    c.path[c.length] = 0; // the folder: the session's, and a new text's (Save As)
    if (!file_name[0]) CopyName(file_dir, c.path);
    FileSession(c.path, 0);
    c.path[c.length] = result;
    c.start = BROWSE_LIST;
    if (request == BROWSE_OPEN) {
      if (!c.view && IsGame(entry.name)) LaunchGame(c.path); // returns if it doesn't launch
      else if ((result = ShowFileView(c.path, &entry, c.view, clipboard))) { // a viewer: back to the list after
        if (result >= ACTION_OPEN) { // its OPEN AS or INFO's: open it again
          c.start = BROWSE_ACT;
          c.view = result - ACTION_OPEN;
        }
      }
      else {
        LoadDocument(c.path, c.length, &entry);
        opened = 1;
        break;
      }
    }
    else if (request == BROWSE_HELP) ShowBrowserHelp();
    else if (request == BROWSE_MENU || request == BROWSE_INFO) {
      name_row = c.row;
      result = BrowserMenu(c.path, clipboard, request == BROWSE_INFO ? MENU_INFO_KEY : MENU_BROWSER);
      if (result == ACTION_RENAME) { // the list again above the keyboard, then the name edited on its row
        old_bars = bars_on;
        bars_on = 1;
        OpenKeyboard();
        c.start = BROWSE_RENAME;
        if (RunBrowser(&c) == BROWSE_RENAME) {
          name_row = c.row;
          if (AskName(entry.name, NO_PROMPT) == 1) {
            ShowBusy(Str(S_RENAMING));
            BrowserError(FileRenameName(c.path, entry.name));
          }
        }
        bars_on = old_bars;
        c.start = BROWSE_LIST;
      }
      else if (result >= ACTION_OPEN) {
        c.start = BROWSE_ACT;
        c.view = result - ACTION_OPEN;
      }
    }
    else {
      if (request == BROWSE_ERROR) ShowError(c.result, S_SD_FAILED);
      break;
    }
    c.path[c.length] = 0;
  }
  font = editor_font;
  SetFont(font);
  if (!opened) SetLang();
  render_text = 1;
  osk_shown = editor_osk;
  SetRows();
  return opened;
}
