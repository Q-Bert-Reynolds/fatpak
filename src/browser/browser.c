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
#include "../editor/find.h"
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
#include "terminal.h"

#define LIST_ROWS      ((unsigned char)(screen_rows - 2)) // file browser rows between the bars
#define FR_DENIED      7 // FRESULTs for DELETE's messages (fatfs/lib/ff.h)
#define FR_LOCKED      16

static FileEntry entry; // the selection's (BROWSER.MOD reads it here through its context)
static unsigned char RunBrowser(BrowseContext* c);
static void ListLayout(void);

// Settings may load modules; the console saves and returns before opening them.
static unsigned char RunTerminal(BrowseContext* c) {
  unsigned char result;
  c->result = 0;
  while (1) {
    ListLayout();
    c->rows = screen_rows - (bars_on << 1);
    c->stride = screen_stride;
    module_context = c;
    result = RunModule(Str(S_TERMINAL_PATH), MODULE_TERMINAL);
    if (result) { ShowModuleError(result); break; }
    if (module_status >= TERMINAL_LIST) {
      result = TerminalCommand(c, module_status);
      if (result) return result;
      c->terminal |= TERMINAL_RESUME; // resume: c->path is the command path; console kept the browser folder
      continue;
    }
    if (module_status != TERMINAL_SETTINGS) break;
    c->result = PreferencesMenu(1) == BACK;
    SettingsSaveSwap();
  }
  c->sorted &= SORTED_FILTER; // terminal listings changed FatFs directory marks
  return BROWSE_TERMINAL;
}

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
// What Start's menu (BROWSER.MOD's, modules/browser.c) chose that needs the host (path the file it acts on):
// returns 0, an ACTION_* (INFO's), or MENU_SETTINGS for its B (the menu again, on SETTINGS). The caller lists the
// folder again after, transfers borrow its marks
static unsigned char MenuAction(BrowseContext* c, unsigned char result) {
  if (result == MENU_SETTINGS) {
    if (PreferencesMenu(c->mode == MENU_MAP ? 2 : 1) == BACK) return MENU_SETTINGS;
    // the swap file keeps the settings over a power cycle (the editor writes it when idle, the browser
    // never did); the browser lists its folder again after, its reads used the FatFs buffer
    if (c->mode < MENU_VIEWER) SettingsSaveSwap();
    result = 0;
  }
  else if (result == MENU_HELP) {
    ModuleAPIBackground(0, 0);
    ShowBrowserHelp();
    result = 0;
  }
  else if (result == MENU_RESTART) {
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
    result = 0;
  }
  else if (result == MENU_INFO_PAGE) result = ShowFileInfo(c->path, c->entry, c);
  else if (result == MENU_DELETE) {
    DeleteSelected(c->path);
    result = 0;
  }
  else if (result == MENU_PASTE) {
    ShowBusy(Str(c->cut ? S_MOVING : S_COPYING));
    result = c->cut ? FileRename(c->clipboard, c->path) : FileCopy(c->clipboard, c->path);
    if (!result && c->cut) c->clipboard[0] = 0;
    BrowserError(result);
    result = 0;
  }
  c->path[c->length] = 0;
  return result;
}

// A viewer's or the info page's Start: returns 0 (a viewer's: go on), or an ACTION_*. A viewer's map stays under
// its boxes (GBC, SGB fullscreen; DMG has no tiles for them) until a whole screen of text: HELP, INFO, a setting's
unsigned char BrowserMenu(BrowseContext* c, unsigned char mode) {
  unsigned char result;
  if (!render_gbc && !(sys_info & SYS_INFO_SGBFS)) ModuleAPIBackground(0, 0);
  c->mode = mode;
  c->menu = 0;
  while (1) {
    c->start = BROWSE_START_MENU;
    c->result = 0;
    RunBrowser(c);
    if ((result = MenuAction(c, c->result)) != MENU_SETTINGS) break;
    c->menu = 2; // SETTINGS' B: the menu again on it
  }
  c->start = BROWSE_LIST;
  return result;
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
  c->dir = file_name[0] ? 0 : file_dir;
  c->sort = sort_mode;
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
  unsigned char result, request = BROWSE_CLOSE, old_bars, opened = 0, editor_font = font, editor_osk = osk_shown;
  clipboard[0] = 0;
  c.clipboard = clipboard;
  c.menu = c.terminal = 0;
  CopyName(c.path, file_dir);
  c.find[0] = 0;
  c.entry = &entry;
  c.counts = &fs_count;
  c.selected = c.first = c.sorted = 0;
  c.start = BROWSE_LIST;
  ListLayout();
  if ((result = FileMount())) ShowError(result, S_SD_FAILED);
  else if (!FileSession(c.path, 0)) while (1) { // (no file open from now on: before the module's own, a load later)
    ListLayout();
    if ((c.terminal & TERMINAL_RETURN) && c.start != BROWSE_ACT) {
      c.terminal &= ~TERMINAL_RETURN;
      request = BROWSE_TERMINAL;
    }
    else request = RunBrowser(&c);
    c.start = BROWSE_LIST;
    if (request == BROWSE_TERMINAL) request = RunTerminal(&c);
    if (request == BROWSE_OPEN) {
      if (!c.view && IsGame(entry.name)) LaunchGame(c.path); // returns if it doesn't launch
      else if ((result = ShowFileView(c.path, &entry, c.view, &c))) { // a viewer: back to the list after
        if (result >= ACTION_OPEN) { // its OPEN AS or INFO's: open it again
          c.start = BROWSE_ACT;
          c.view = result - ACTION_OPEN;
        }
      }
      else {
        // The terminal can retain edits after the browser's initial discard prompt.
        if (!(c.terminal & TERMINAL_TOOLS_HOST) || CanDiscard()) {
          LoadDocument(c.path, c.length, &entry);
          opened = 1;
          break;
        }
      }
    }
    else if (request == BROWSE_TERMINAL) {}
    else if (request == BROWSE_HELP) ShowBrowserHelp();
    else if (request == BROWSE_FIND) { // the find bar over the list: its filter, then the list again
      module_context = &c;
      if ((result = RunModule(Str(S_SEARCH_PATH), MODULE_SEARCH))) ShowModuleError(result);
    }
    else if (request == BROWSE_MENU) {
      result = MenuAction(&c, c.result);
      if (result == MENU_SETTINGS) { // its B: the menu again, on SETTINGS
        c.start = BROWSE_START_MENU;
        c.menu = 2;
      }
      else if (result == ACTION_RENAME) { // the list again above the keyboard, then the name edited on its row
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
  if (request == BROWSE_GREP) Find(c.view);
  return opened;
}
