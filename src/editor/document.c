// Text document names, syntax mode, open, save and discard prompts.
#include "document.h"
#include "../app/dialogs.h"
#include "../ui/text.h"
#include "../browser/browser.h"
#include "../browser/paths.h"
#include "editor.h"
#include "osk.h"
#include "settings.h"
#include "state.h"
#include "text_buffer.h"
#include "undo.h"
#include "view.h"
#include "../fatfs/file_api.h"
#include "../keyboard/keyboard.h"
#include "../ui/dialogs.h"
#include "../ui/render.h"
#include "../ui/screen.h"
#include "../ui/text.h"

char file_name[FS_NAME_SIZE]; // current file (UTF-8), empty for new text
char file_dir[PATH_SIZE]; // its folder, "" = root, new text is saved here too

#define NAME_CHARS     (FS_NAME_SIZE - 1)

// returns 1 if there are no unsaved changes or the user wants to lose them
unsigned char CanDiscard(void) {
  return !modified || Choose(Str(S_DISCARD_CHANGES), S_NO, 2, 0) == 1;
}

// Last extension, ASCII case insensitive. Each candidate ends in its LANG_*
// byte (below 32), which cannot match a filename character folded with OR 32.
unsigned char FileLanguage(const char* name) __naked {
  (void)name;
  __asm
    ld bc, 0
.scan:
    ld a, [de]
    inc de
    or a, a
    jr z, .extension
    cp a, '.'
    jr nz, .scan
    ld b, d
    ld c, e
    jr .scan
.extension:
    ld a, b
    or a, c
    ret z
    ld hl, .extensions
.next:
    ld d, b
    ld e, c
.compare:
    ld a, [de]
    inc de
    or a, a
    jr z, .end                ;// only the name's end (not a space) can meet the LANG byte
    or a, 32
    cp a, [hl]
    inc hl
    jr z, .compare
    dec hl
    jr .skip
.end:
    ld a, [hl]
    cp a, 32
    ret c
.skip:
    ld a, [hl+]
    cp a, 32
    jr nc, .skip
    ld a, [hl]
    or a, a
    jr nz, .next
    ret
.extensions:
    db "md", LANG_MD, "c", LANG_C, "h", LANG_C, "asm", LANG_ASM
    db "inc", LANG_ASM, "s", LANG_ASM, "gbp", LANG_PROJECT, 0
  __endasm;
}

extern unsigned char fs_LoadSyntax(const char* name); // src/fatfs/fatfs.c

void SetLang(void) {
  unsigned char i, lang = FileLanguage(file_name), syntax = 0;
  if (lang != LANG_MD) syntax = fs_LoadSyntax(file_name); // any other extension with a definition is code
  if (syntax && lang == LANG_PLAIN) lang = LANG_CODE;
  font = TEXT_FONT(lang >= LANG_C ? FONT_FIXED : FONT_VWF); // code, asm and project.gbp
  if (lang == tb_lang && syntax != 2) return;
  tb_lang = lang;
  tb_ResetChecks();
  for (i = 0; i <= screen_rows; ++i) tb_row_states[i] = 0; // no markdown headings left in them
  SetFont(font);
  for (i = bars; i < bars + tb_rows; ++i) render_row_fonts[i] = font;
  EditorRedraw();
  dirty = 1;
}

static void ResetCursor(void) {
  SetLang();
  cursor = 0;
  counted_pos = 0;
  counted_lines = 0;
  selecting = 0;
  top = 0;
  tb_left = 0;
  want_x = 0;
  modified = 0;
  dirty = 1;
  UndoClear(0);
}

void NewFile(void) {
  if (!CanDiscard()) return;
  FileCloseLarge();
  tb_Clear();
  file_name[0] = 0;
  fs_crlf = 0;
  ResetCursor();
  SettingsSave();
  FileSaveSwap();
  FileSession(file_dir, 1);
}

void OpenFile(void) {
  if (!CanDiscard()) return;
  if (Browse()) {
    ResetCursor();
    SettingsSave();
  }
  FileSession(file_dir, 1);
}

void CloseFile(void) {
  NewFile();
  if (!modified) OpenFile();
}

// Called by the browser after choosing a text file. The path is restored to its folder.
void LoadDocument(char* path, unsigned char folder_length, const FileEntry* entry) {
  unsigned char result;
  if (entry->size > TB_SIZE) result = FileLoadLarge(path);
  else {
    FileCloseLarge();
    result = FileLoad(path);
  }
  HideBox();
  path[folder_length] = 0;
  if (result) {
    file_name[0] = 0; // the text buffer only has part of it, don't save over the file
    ShowError(result, S_TOO_BIG);
  }
  else {
    CopyName(file_dir, path);
    CopyName(file_name, entry->name);
  }
}

void SaveFile(unsigned char ask) {
  char path[PATH_SIZE + FS_NAME_SIZE];
  unsigned char result;
  if (ask || !file_name[0]) {
    Render();
    if (!AskName(file_name, S_SAVE_AS)) return;
    SetLang();
  }
  JoinPath(path, file_dir, file_name, (unsigned char)(PATH_SIZE + FS_NAME_SIZE));
  ShowBusy(Str(S_SAVING));
  result = FileMount();
  if (!result) result = doc_large ? FileSaveLarge(path) : FileSave(path);
  HideBox();
  FileSession(file_dir, 1);
  SettingsSave(); // save as may have changed the name
  if (result) {
    ShowError(result, S_DISK_FULL);
    return;
  }
  modified = 0;
  UndoSaved();
  ShowMessage(Str(S_SAVED));
}
