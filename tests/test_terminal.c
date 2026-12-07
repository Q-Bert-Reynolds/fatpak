// Bounded shell/path regressions, independent of hardware and the renderer.
#include <assert.h>
#include <string.h>
#include <stdio.h>
#define HOST_TEST
#include "../modules/terminal.c"

static unsigned char memory[3][512];
static char screen[20][WIDTH + 1];
unsigned char* psram_window;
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
static void Run(const char* text) {
  strcpy(state.input.text, text);
  Execute();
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
  Run("ls");
  assert(!strcmp(Slot((state.next + LINES - 1) & (LINES - 1)), "(empty)"));
  Print("bad\001name\x7f");
  assert(!strcmp(Slot((state.next + LINES - 1) & (LINES - 1)), "bad?name?"));
  for (int i = 0; i < 30; ++i) Print("output");
  assert(state.count == LINES);
  strcpy(state.input.text, "pending");
  Save(0); memset(&state, 0, sizeof(state)); Save(1);
  assert(state.count == LINES && !strcmp(state.input.text, "pending"));
  memset(&state, 0, sizeof(state)); rows = 16;
  Draw(); assert(!strcmp(screen[0], ">_") && !*screen[1]);
  strcpy(state.input.text, "abc"); state.input.length = 3; state.input.caret = 1;
  Draw(); assert(!strcmp(screen[0], ">a_bc"));
  memset(state.input.text, 'w', FIELD_MAX); state.input.text[FIELD_MAX] = 0;
  state.input.length = state.input.caret = FIELD_MAX;
  Draw(); assert(strlen(screen[0]) == 30 && strlen(screen[1]) == 12 && screen[1][11] == '_');
  memset(&state.input, 0, sizeof(state.input));
  Print("first"); Draw();
  assert(!strcmp(screen[0], "first") && !strcmp(screen[1], ">_") && !*screen[2]);
  for (int i = 0; i < LINES; ++i) Print("output");
  Draw(); assert(visible == 15 && !strcmp(screen[15], ">_"));
  puts("Terminal parser, paths, output bounds, inline prompt and PSRAM state passed");
}
