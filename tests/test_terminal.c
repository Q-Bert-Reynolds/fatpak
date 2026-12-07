// Bounded shell/path regressions, independent of hardware and the renderer.
#include <assert.h>
#include <string.h>
#include <stdio.h>
#define HOST_TEST
#include "../modules/terminal.c"
#include "../modules/lib/terminal_path.h"
#include "../modules/lib/terminal_commands.h"
#include "../modules/lib/terminal_shell.h"
#define ModuleMain CommandMain
#include "../modules/termcmd.c"
#undef ModuleMain

static unsigned char memory[3][512];
static char screen[20][WIDTH + 1];
static unsigned char caret_row, caret_column, selections[20][2];
static char clipboard[128];
static unsigned char clipboard_length;
unsigned char* psram_window;
unsigned char ModPanel(unsigned char flags) { (void)flags; return 0; }
void ModCaret(unsigned char row, unsigned char column) { caret_row = row; caret_column = column; }
void ModSelect(unsigned char row, unsigned char first, unsigned char end) {
  if (row == 0xFF) { memset(selections, 0, sizeof(selections)); return; }
  row &= ~MOD_KEEP;
  assert(row < 20); selections[row][0] = first; selections[row][1] = end;
}
unsigned char ModClipboard(unsigned char write, char* text, unsigned char capacity) {
  if (write) { memcpy(clipboard, text, capacity); clipboard_length = capacity; return capacity; }
  if (clipboard_length > capacity) return 0xFF;
  memcpy(text, clipboard, clipboard_length); return clipboard_length;
}
char* ModString(char* dest, unsigned int id) { (void)id; *dest = 0; return dest; }
unsigned char ModWidth(const char* text) { return strlen(text) * 4; }
void ModText(unsigned char row, unsigned char col, const char* text) {
  (void)col;
  if (row == MOD_HEADER) row = 18;
  if (row == MOD_STATUS) row = 19;
  assert(row < 20);
  strcpy(screen[row], text);
}
void psram_select(unsigned int block) {
  assert(block >= TERMINAL_BLOCK && block < TERMINAL_BLOCK + 3);
  psram_window = memory[block - TERMINAL_BLOCK];
}
unsigned char ModList(const char* path, const char* find) {
  (void)find;
  return strcmp(path, "") && strcmp(path, "/Folder") && strcmp(path, "/Folder/Space name");
}
unsigned char ModEntry(unsigned int index, void* entry) {
  (void)index; (void)entry;
  return 1;
}
static unsigned char Run(const char* text) {
  strcpy(state.input.text, text);
  return Execute();
}
int main(void) {
  char *command, *arg;
  BrowseContext context = {0};
  unsigned int counts[2] = {0};
  c = &context;
  c->stride = 40;
  c->counts = counts;
  assert(sizeof(state) <= 512);
  strcpy(state.input.text, "cd 'Space name'");
  assert(Parse(&command, &arg) && !strcmp(command, "cd") && !strcmp(arg, "Space name"));
  strcpy(state.input.text, "cd \"\"");
  assert(Parse(&command, &arg) && arg && !*arg);
  strcpy(state.input.text, "cd broken\\"); assert(!Parse(&command, &arg));
  strcpy(state.input.text, "cd 'broken"); assert(!Parse(&command, &arg));
  strcpy(state.input.text, "ls a b"); assert(!Parse(&command, &arg));
  strcpy(state.input.text, "clear;pwd"); assert(!Parse(&command, &arg));
  strcpy(state.cwd, "/Folder");
  assert(Resolve("./Space name/../.") && !strcmp(path, "/Folder"));
  assert(Resolve("../") && !*path);
  assert(!Resolve("../../"));
  memset(words, 'a', FIELD_MAX); words[FIELD_MAX] = 0;
  strcpy(state.cwd, "/Folder");
  assert(Resolve(words));
  memset(state.cwd, 'a', PATH_SIZE - 1); state.cwd[0] = '/'; state.cwd[PATH_SIZE - 1] = 0;
  assert(!Resolve("long"));
  assert(Resolve(".") && !strcmp(path, state.cwd));
  assert(Resolve("..") && !*path);
  strcpy(state.cwd, "/Folder");
  Run("cd missing"); assert(!strcmp(state.cwd, "/Folder"));
  Run("cd 'Space name'"); assert(!strcmp(state.cwd, "/Folder/Space name"));
  Run("cd /"); assert(!*state.cwd);
  Run("cd .."); assert(!*state.cwd);
  Run("clear;pwd"); assert(state.count); // failed syntax must not execute clear
  Run("clear"); assert(!state.count);
  assert(Run("ls") == TERMINAL_LIST && !*c->path);
  assert(Run("cat /missing") == TERMINAL_CAT && !strcmp(c->path, "/missing"));
  assert(Run("stat /Folder") == TERMINAL_STAT && !strcmp(c->path, "/Folder"));
  assert(Run("ls -a -l -- /Folder") == TERMINAL_LIST && state.options == 3 && !strcmp(c->path,"/Folder"));
  assert(Run("ls -la /Folder") == TERMINAL_LIST && state.options == 3);
  assert(!Run("ls -z /Folder"));
  assert(!Run("ls /Folder /Other"));
  assert(!Run("ls -a -l -- /Folder extra"));
  assert(Run("ls -- -a") == TERMINAL_LIST && !state.options && !strcmp(c->path,"/-a"));
  assert(Run("ls") == TERMINAL_LIST && !state.options);
  Print("bad\001name\x7f");
  assert(!strcmp(Slot((state.next + LINES - 1) & (LINES - 1)), "bad?name?"));
  for (int i = 0; i < 30; ++i) Print("output");
  assert(state.count == LINES);
  strcpy(state.input.text, "pending");
  strcpy(state.browser, "/Folder/\xC3\xBC");
  Save(0); memset(&state, 0, sizeof(state)); Save(1);
  assert(state.count == LINES && !strcmp(state.input.text, "pending") && !strcmp(state.browser, "/Folder/\xC3\xBC"));
  memset(&state, 0, sizeof(state)); rows = 16;
  Draw(); assert(!strcmp(screen[0], "> ") && !*screen[1] && caret_row == 0 && caret_column == 1);
  strcpy(state.input.text, "abc"); state.input.length = 3; state.input.caret = 1;
  Draw(); assert(!strcmp(screen[0], ">abc ") && caret_row == 0 && caret_column == 2);
  memset(state.input.text, 'w', FIELD_MAX); state.input.text[FIELD_MAX] = 0;
  state.input.length = state.input.caret = FIELD_MAX;
  state.input.anchor = 27;
  Draw(); assert(strlen(screen[0]) == 30 && strlen(screen[1]) == 12 && screen[1][11] == ' ');
  assert(caret_row == 1 && caret_column == 11);
  assert(selections[0][0] == 28 && selections[0][1] == 30 && selections[1][0] == 0 && selections[1][1] == 11);
  memset(&state.input, 0, sizeof(state.input));
  Print("first"); Draw();
  assert(!strcmp(screen[0], "first") && !strcmp(screen[1], "> ") && !*screen[2]);
  for (int i = 0; i < LINES; ++i) Print("output");
  Draw(); assert(visible == 15 && !strcmp(screen[15], "> "));
  FieldSet(&state.input, "abcdef", 6); state.input.anchor = 2; state.input.caret = 4;
  Edit(1); assert(clipboard_length == 2 && !memcmp(clipboard, "cd", 2));
  Edit(0); assert(!strcmp(state.input.text, "abef") && state.input.anchor == 2 && state.input.caret == 2);
  Edit(2); assert(!strcmp(state.input.text, "abcdef"));
  Edit(3); Edit(2); assert(!strcmp(state.input.text, "cd"));
  FieldKey(&state.input, 'd', KB_MOD_CTRL); assert(state.input.caret == 2 && state.input.anchor == 2);
  clipboard_length = 41; Edit(2); assert(!strcmp(state.input.text, "cd"));
  memcpy(clipboard, "a\nb", 3); clipboard_length = 3; Edit(2); assert(!strcmp(state.input.text, "cd"));
  memset(&state,0,sizeof(state));FieldSet(&state.input,"pwd",3);Save(0);
  { TerminalCommandContext request;request.browser=c;
    assert(CommandMain(&request)==0);Save(1);
    assert(!state.input.length && state.histories==1 && !strcmp(state.history[0],"pwd") && state.count==2);
    FieldSet(&state.input,"ls -al /Folder",14);Save(0);
    assert(CommandMain(&request)==TERMINAL_LIST);Save(1);
    assert(!state.input.length && state.options==3 && state.histories==2 && !strcmp(c->path,"/Folder"));
  }
  puts("Terminal parser, paths, output bounds, inline prompt and PSRAM state passed");
}
