// Bounded shell/path regressions, independent of hardware and the renderer.
#include <assert.h>
#include <string.h>
#include <stdio.h>
#define HOST_TEST
#include "../modules/terminal/terminal.c"
#include "../modules/terminal/terminal_path.h"
#include "../modules/terminal/terminal_commands.h"
#include "../modules/terminal/terminal_shell.h"
#define ModuleMain CommandMain
#include "../modules/terminal/termcmd.c"
#undef ModuleMain
#include "../modules/terminal/termhistory.c"
#define ModuleMain ToolMain
#include "../modules/terminal/termtool.c"
#undef ModuleMain
#include "../modules/terminal/termredirect.c"
#include "../modules/terminal/termasm.c"
#include "../modules/terminal/termshell.c"

#ifndef TERMINAL_STORAGE_TEST
unsigned char ModStream(unsigned char op, void* request) { static unsigned char scratch[512]; if(op==STREAM_SCRATCH) { *(ModuleStream**)request=(ModuleStream*)scratch; return 0; } return 4; }
#endif

static unsigned char memory[9][512];
#ifndef TERMINAL_ASM_TEST
unsigned char ModLoad(const char* path, ModuleLoad* load) { (void)path; (void)load; return 1; }
#endif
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
static unsigned stop_poll, stop_polls; // ModStat(MODULE_STAT_STOP): a stop on poll number stop_poll (0: never); polls so far
unsigned long ModStat(unsigned char which) { return which == MODULE_STAT_STOP && ++stop_polls == stop_poll; }
void ModText(unsigned char row, unsigned char col, const char* text) {
  (void)col;
  if (row == MOD_HEADER) row = 18;
  if (row == MOD_STATUS) row = 19;
  assert(row < 20);
  strcpy(screen[row], text);
}
void psram_select(unsigned int block) {
  static unsigned char line_block[512];
  if (block == TERMINAL_LINE_BLOCK) { psram_window = line_block; return; }
  if (block == ASM_COMMAND_BLOCK) { psram_window=memory[5]; return; }
  if (block == ASM_IMAGE_BLOCK) { psram_window=memory[6]; return; }
  if (block == CC_OUT_BLOCK) { psram_window=memory[7]; return; } // ASM_COMMAND_SOURCE too
  if (block == CC_FILENAME_BLOCK) { psram_window=memory[8]; return; } // CC_STATE_BLOCK is ASM_IMAGE_BLOCK
  if (block == FIND_BLOCK) { psram_window=memory[3]; return; }
  if (block == SORT_META) { psram_window=memory[4]; return; }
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
static unsigned char directory_index, directory_error, directory_closes;
static const char* directory_names[] = {"Folder", "Browser", "Document", "Documentary", "Child", "Nested", "Space name", "regular", "game.gb", "project.gbp", ""};
#ifndef TERMINAL_REDIRECT_TEST
unsigned char ModDirectory(unsigned char mode, const char* path, void* entry) {
  (void)path;
  if (mode == FS_DIR_CLOSE) ++directory_closes;
  if (mode + 1 == directory_error) return 1;
  if (mode == FS_DIR_OPEN) directory_index = 0;
  if (mode == FS_DIR_NEXT) { FileEntry* e = entry; strcpy(e->name,directory_names[directory_index++]); e->dir=strcmp(e->name,"regular") && strcmp(e->name,"game.gb") && strcmp(e->name,"project.gbp"); }
  return 0;
}
#endif
static unsigned char Run(const char* text) {
  strcpy(lines.input.text, text);
  return Execute();
}
static unsigned char ToolRun(TerminalCommandContext* request, const char* text) {
  request->command=TERMINAL_EXECUTE;
  c->terminal &= ~(TERMINAL_RETURN | TERMINAL_RESUME); // the prompt clears transient handoff bits
  FieldSet(&lines.input,text,strlen(text));Save(0);
  unsigned char action=CommandMain(request);
  assert(action>=TERMINAL_OPEN && action<=TERMINAL_BUILD);
  Save(1);unsigned char histories=state.histories;
  request->command=action;action=ToolMain(request);Save(1);
  assert(state.histories==histories);
  assert(!lines.input.length && !lines.input.text[0]);
  return action;
}

// A whole line as the host runs it: TERMTOOL's history page, then TERMCMD,
// again for every later command of a ; && || line (TERMINAL asks without a key).
static unsigned long Line(TerminalCommandContext* request, const char* text) {
  unsigned long rows = state.total;
  FieldSet(&lines.input, text, strlen(text)); state.options = 0; Save(0);
  do { request->command = TERMINAL_EXECUTE; ToolMain(request); CommandMain(request); Save(1); } while (lines.sequence[0]);
  return state.total - rows;
}
static const char* Back(unsigned char n) { return Slot((state.next + LINES - n) & (LINES - 1)); }
static void TestOutput(TerminalCommandContext* request) {
  memset(&state, 0, sizeof(state));
  memset(&output_state, 0, sizeof(output_state)); OutputSave(0);
  memset(&request->invocation, 0, sizeof(request->invocation));
  request->invocation.version = COMMAND_VERSION;
  request->invocation.size = COMMAND_SIZE;
  request->invocation.output = request->invocation.diagnostic = COMMAND_CONSOLE;
  ModuleCommandOutput* out = &request->output;
  memset(out, 0, sizeof(*out));
  out->block[0] = SORT_META & 255; out->block[1] = SORT_META >> 8;
  out->offset[1] = 1; out->channel = COMMAND_STDOUT;
  request->command = TERMINAL_COMMAND_OUTPUT;
  const char* chunks[] = {"hel", "lo\r", "\nworld\n\n", "ab\tcd\1"};
  for (unsigned i = 0; i < 4; ++i) {
    Window(SORT_META); strcpy((char*)WINDOW + 256, chunks[i]);
    out->count[0] = strlen(chunks[i]);
    out->flags = i == 3 ? COMMAND_OUTPUT_END : 0;
    Save(0); ToolMain(request); Save(1);
    assert(!request->error && !out->count[0] && !out->count[1]);
    if (!i) assert(!state.total && output_state.output_length == 3);
  }
  assert(state.total == 4 && !output_state.output_length);
  assert(!strcmp(Slot(0), "hello") && !strcmp(Slot(1), "world"));
  assert(!strcmp(Slot(2), "") && !strcmp(Slot(3), "ab  cd?"));
  // Consecutive chunks form one wrapped line, regardless of their boundaries.
  memset(&state, 0, sizeof(state));
  memset(&output_state, 0, sizeof(output_state)); OutputSave(0);
  for (unsigned i = 0; i < 73; ++i) {
    Window(SORT_META); WINDOW[256] = 'x'; out->count[0] = 1;
    out->flags = i == 72 ? COMMAND_OUTPUT_END : 0;
    Save(0); ToolMain(request); Save(1); assert(!request->error);
  }
  assert(state.total == 3 && strlen(Slot(0)) == 30 && strlen(Slot(1)) == 30 && strlen(Slot(2)) == 13);
  // Channel changes flush an accepted partial line; null output is discarded.
  OutputChar('o'); output_state.output_channel = COMMAND_STDOUT; OutputSave(0);
  Window(SORT_META); WINDOW[256] = 'e'; out->channel = COMMAND_STDERR;
  out->count[0] = 1; Save(0); ToolMain(request); Save(1);
  assert(state.total == 5 && !strcmp(Slot(3), "o") && !strcmp(Slot(4), "e"));
  request->invocation.diagnostic = COMMAND_NULL;
  out->count[0] = 1; Save(0); ToolMain(request); Save(1);
  assert(state.total == 5 && !request->error && !out->count[0]);
  // Invalid or unowned descriptors are never read or acknowledged.
  out->count[0] = 1; out->count[1] = 1;
  Save(0); ToolMain(request); Save(1);
  assert(request->error && out->count[1] == 1 && state.total == 5);
  out->count[1] = 0; out->offset[1] = 0;
  Save(0); ToolMain(request); Save(1); assert(request->error && out->count[0] == 1);
  out->offset[1] = 1; ++out->block[0];
  Save(0); ToolMain(request); Save(1); assert(request->error);
  --out->block[0]; out->flags = 2;
  Save(0); ToolMain(request); Save(1); assert(request->error);
  out->flags = 0; request->invocation.version = 0;
  Save(0); ToolMain(request); Save(1); assert(request->error);
  request->invocation.version = COMMAND_VERSION; out->channel = 3;
  Save(0); ToolMain(request); Save(1); assert(request->error);
  // A full 256-byte chunk and the exact end of the owned arena are valid.
  memset(&state, 0, sizeof(state));
  memset(&output_state, 0, sizeof(output_state)); OutputSave(0);
  out->channel = COMMAND_STDOUT; out->flags = COMMAND_OUTPUT_END;
  out->count[0] = 0; out->count[1] = 1;
  Window(SORT_META); memset((char*)WINDOW + 256, 'z', 256);
  Save(0); ToolMain(request); Save(1);
  assert(!request->error && !out->count[1] && state.total == 9 && !output_state.output_length);
  assert(strlen(Slot(8)) == 16);
  out->count[0] = 1; out->offset[0] = 255; out->offset[1] = 1;
  out->count[1] = 0; // last owned byte is readable
  Window(SORT_META); WINDOW[511] = 'a';
  Save(0); ToolMain(request); Save(1); assert(!request->error);
  out->count[0] = 2;
  Save(0); ToolMain(request); Save(1); assert(request->error && out->count[0] == 2);
  memset(&state, 0, sizeof(state));
  memset(&output_state, 0, sizeof(output_state)); OutputSave(0);
}

int main(void) {
  char *command, *arg;
  BrowseContext context = {0};
  unsigned int counts[2] = {0};
  c = &context;
  c->stride = 40;
  c->counts = counts;
  FileEntry entry; c->entry = &entry;
  TerminalCommandContext copy_request = {0};char destination[PATH_SIZE];
  copy_request.document_name = "regular";
  copy_request.destination = destination;shell_request = &copy_request;
  copy_request.browser = c;
  TestOutput(&copy_request);
  // Versioned build adapter: guarded host context, parsed argument arena,
  // exact manifest validation, and completion without touching the document.
  copy_request.browser = c;
  // git: any words (GIT.MOD splits the line), to the host when it can write.
  c->terminal = TERMINAL_WRITES;
  assert(Run("git config user.name 'A B' x y z") == TERMINAL_GIT && state.last_status == COMMAND_USAGE);
  c->terminal = 0;
  assert(!Run("git init") && state.last_status == COMMAND_UNAVAILABLE);
  c->terminal = TERMINAL_TOOLS_HOST;
  assert(!Run("build"));
  c->terminal |= TERMINAL_COMMANDS_HOST;
  assert(ToolRun(&copy_request, "build") == TERMINAL_BUILD);
  assert(!strcmp(c->path, ""));
  ModuleCommand* invocation = &copy_request.invocation;
  assert(CommandValid(invocation) && invocation->argc == 2);
  assert(invocation->phase == COMMAND_SERVICE && invocation->id == COMMAND_BUILD);
  assert(!strcmp(lines.history, "build"));
  assert(!strcmp(lines.history + invocation->argv[1], "project.gbp"));
  assert(invocation->output == COMMAND_CONSOLE && invocation->input == COMMAND_NULL);
  unsigned int id = state.invocation;
  assert(ToolRun(&copy_request, "build /Folder/project.gbp") == TERMINAL_BUILD);
  assert(!strcmp(c->path, "/Folder") && state.invocation == id + 1);
  assert(!ToolRun(&copy_request, "build /regular"));
  assert(!ToolRun(&copy_request, "build /Folder"));
  invocation->phase = COMMAND_DONE; invocation->status = COMMAND_UNAVAILABLE;
  invocation->loader_error = 4; copy_request.command = TERMINAL_BUILD_RESULT;
  ToolMain(&copy_request); Save(1); assert(state.last_status == COMMAND_UNAVAILABLE);
  unsigned long output_count = state.total;
  invocation->status = COMMAND_SUCCESS; invocation->output = COMMAND_NULL;
  ToolMain(&copy_request); Save(1);
  assert(!state.last_status && state.total == output_count);
  invocation->status = COMMAND_FAILURE; invocation->diagnostic = COMMAND_NULL;
  ToolMain(&copy_request); Save(1);
  assert(state.last_status == COMMAND_FAILURE && state.total == output_count);
  memset(&state, 0, sizeof(state));
  c->terminal = 0;
  assert(sizeof(state) <= 512);
  strcpy(lines.input.text, "cd 'Space name'");
  assert(Parse(&command, &arg) && !strcmp(command, "cd") && !strcmp(arg, "Space name"));
  strcpy(lines.input.text, "cd \"\"");
  assert(Parse(&command, &arg) && arg && !*arg);
  strcpy(lines.input.text, "cd broken\\"); assert(!Parse(&command, &arg));
  strcpy(lines.input.text, "cd 'broken"); assert(!Parse(&command, &arg));
  strcpy(lines.input.text, "ls a b"); assert(!Parse(&command, &arg));
  strcpy(lines.input.text, "clear;pwd"); assert(!Parse(&command, &arg));
  strcpy(state.cwd, "/Folder");
  assert(Resolve("./Space name/../.") && !strcmp(path, "/Folder"));
  assert(Resolve("../") && !*path);
  assert(!Resolve("../../"));
  { char word[FS_NAME_SIZE + 1]; // the longest name, then one too long
    memset(word, 'a', FS_NAME_SIZE - 1); word[FS_NAME_SIZE - 1] = 0;
    strcpy(state.cwd, "/Folder");
    assert(Resolve(word) && strlen(path) == strlen("/Folder/") + FS_NAME_SIZE - 1);
    strcat(word, "a");
    assert(!Resolve(word)); }
  memset(state.cwd, 'a', PATH_SIZE - 1); state.cwd[0] = '/'; state.cwd[PATH_SIZE - 1] = 0;
  assert(!Resolve("long"));
  assert(Resolve(".") && !strcmp(path, state.cwd));
  assert(Resolve("..") && !*path);
  strcpy(state.cwd, "/Folder");
  Run("cd missing"); assert(!strcmp(state.cwd, "/Folder") && state.last_status == COMMAND_FAILURE);
  // Results: usage 2, unknown 127, success 0; help is TERMTOOL's.
  Run("pwd extra"); assert(state.last_status == COMMAND_USAGE);
  Run("nosuch"); assert(state.last_status == COMMAND_UNAVAILABLE);
  Run("nosuch arg"); assert(state.last_status == COMMAND_UNAVAILABLE);
  Run("pwd"); assert(!state.last_status);
  Run("ls a b"); assert(state.last_status == COMMAND_USAGE);
  { unsigned char t = c->terminal; c->terminal = 0; assert(!Run("help") && state.last_status == COMMAND_UNAVAILABLE);
    c->terminal = TERMINAL_COMMANDS_HOST; assert(Run("help") == TERMINAL_BUILD); c->terminal = t; }
  // Sequences: echoed once, && and || on the last result, skips keep it.
  assert(Line(&copy_request, "pwd && pwd") == 3 && !strcmp(Back(3), ">pwd && pwd") && !strcmp(Back(1), "/Folder") && !state.last_status);
  assert(Line(&copy_request, "cd missing && pwd") == 2 && state.last_status == COMMAND_FAILURE);
  assert(Line(&copy_request, "cd missing || pwd") == 3 && !strcmp(Back(1), "/Folder") && !state.last_status);
  assert(Line(&copy_request, "cd missing && pwd || pwd") == 3 && !strcmp(Back(1), "/Folder") && !state.last_status);
  assert(Line(&copy_request, "pwd && cd missing && pwd") == 3 && state.last_status == COMMAND_FAILURE);
  assert(Line(&copy_request, "pwd;nosuch ; pwd") == 4 && !strcmp(Back(1), "/Folder") && !state.last_status);
  assert(Line(&copy_request, "pwd ;") == 2 && !state.last_status);
  assert(Line(&copy_request, "cd .. ; pwd") == 2 && !strcmp(Back(1), "/") && !*state.cwd);
  Run("cd /Folder");
  assert(Line(&copy_request, "pwd 'a;b'") == 2 && !*Back(1) && state.last_status == COMMAND_USAGE); // a localized row (empty here)
  const char* broken[] = {"pwd &&", "&& pwd", "pwd ;; pwd", "pwd && || pwd", " ; pwd", "pwd || "};
  for (unsigned i = 0; i < sizeof(broken) / sizeof(*broken); ++i) {
    state.last_status = 0; Save(0);
    assert(Line(&copy_request, broken[i]) == 2 && state.last_status == COMMAND_USAGE && !lines.sequence[0]);
  }
  assert(Line(&copy_request, "pwd & pwd") == 2 && !*Back(1) && state.last_status == COMMAND_USAGE);
  // A cancelled command ends its line.
  FieldSet(&lines.input, "pwd ; pwd", 9); state.options = 0; Save(0);
  copy_request.command = TERMINAL_EXECUTE; ToolMain(&copy_request); CommandMain(&copy_request); Save(1);
  assert(lines.sequence[0]); state.last_status = COMMAND_CANCELLED; Save(0);
  { unsigned long rows = state.total; copy_request.command = TERMINAL_EXECUTE; ToolMain(&copy_request); CommandMain(&copy_request); Save(1);
    assert(state.total == rows && !lines.sequence[0] && state.last_status == COMMAND_CANCELLED); }
  Run("cd 'Space name'"); assert(!strcmp(state.cwd, "/Folder/Space name"));
  Run("cd /"); assert(!*state.cwd);
  Run("cd .."); assert(!*state.cwd);
  Run("clear;pwd"); assert(state.count); // failed syntax must not execute clear
  Run("clear"); assert(!state.count);
  assert(Run("ls") == TERMINAL_LIST && !*c->path);
  assert(Run("cat /missing") == TERMINAL_CAT && !strcmp(c->path, "/missing"));
  assert(!Run("edit") && !Run("open /Folder") && !Run("run game.gb") && !Run("find needle") && !Run("grep needle"));
  assert(!Run("stat /Folder")); // UI adapters require the new host capability.
  c->terminal |= TERMINAL_TOOLS_HOST;
  assert(Run("stat /Folder") == TERMINAL_INFO);
  assert(Run("ls -a -l -- /Folder") == TERMINAL_LIST && state.options == 3 && !strcmp(c->path,"/Folder"));
  assert(Run("ls -la /Folder") == TERMINAL_LIST && state.options == 3);
  assert(!Run("ls -z /Folder"));
  assert(!Run("ls /Folder /Other"));
  assert(!Run("ls -a -l -- /Folder extra"));
  assert(Run("ls -- -a") == TERMINAL_LIST && !state.options && !strcmp(c->path,"/-a"));
  assert(Run("ls") == TERMINAL_LIST && !state.options);
  assert(!Run("mkdir /new")); // Older hosts must never receive write actions.
  c->terminal = TERMINAL_WRITES | 1;
  document_dir = "/Document/Nested";
  strcpy(state.browser, "/Browser/Child");
  strcpy(state.cwd, "/Folder");
  assert(Run("mkdir New") == TERMINAL_MKDIR && !strcmp(c->path,"/Folder/New"));
  assert(Run("mkdir 'Space name'") == TERMINAL_MKDIR && !strcmp(c->path,"/Folder/Space name"));
  assert(Run("mkdir -- -p") == TERMINAL_MKDIR && !strcmp(c->path,"/Folder/-p"));
  assert(!Run("mkdir -p") && !Run("mkdir -p New") && !Run("mkdir a b"));
  assert(!Run("mkdir") && !Run("mkdir ''") && !Run("rmdir ''"));
  assert(!Run("rmdir /") && !Run("rmdir .") && !Run("rmdir ../Folder"));
  assert(!Run("rmdir /browser") && !Run("rmdir /Browser/Child"));
  assert(!Run("rmdir /DOCUMENT") && !Run("rmdir /document/nested"));
  assert(Run("rmdir /Documentary") == TERMINAL_RMDIR);
  assert(Run("rmdir Child") == TERMINAL_RMDIR && !strcmp(c->path,"/Folder/Child"));
  assert(!Run("cp regular new")); // Directory-only hosts have no destination buffer.
  c->terminal |= TERMINAL_COPY_HOST;
  assert(Run("cp regular new") == TERMINAL_COPY && !strcmp(c->path,"/Folder/regular") && !strcmp(copy_request.destination,"/Folder/new"));
  assert(Run("cp ../regular /new") == TERMINAL_COPY && !strcmp(c->path,"/regular") && !strcmp(copy_request.destination,"/new"));
  assert(Run("cp -- regular -new") == TERMINAL_COPY && !strcmp(copy_request.destination,"/Folder/-new"));
  assert(Run("cp regular 'Space name/new'") == TERMINAL_COPY && !strcmp(copy_request.destination,"/Folder/Space name/new"));
  assert(!Run("cp Folder new") && !Run("cp missing new"));
  assert(!Run("cp regular /missing/new") && !Run("cp regular /Folder./new"));
  assert(!Run("cp regular new.") && !Run("cp FOLDER~1/new other"));
  assert(!Run("cp regular") && !Run("cp '' new") && !Run("cp regular ''"));
  assert(!Run("cp regular new extra") && !Run("cp regular -f") && !Run("cp -f regular new"));
  // -r (or -R), before -- and the paths, lets a folder through; the host copies its tree.
  assert(!Run("cp Folder new") && state.last_status == COMMAND_FAILURE);
  assert(Run("cp -r Folder new") == TERMINAL_COPY && (state.options & TERMINAL_RECURSIVE) && !strcmp(c->path,"/Folder/Folder") && !strcmp(copy_request.destination,"/Folder/new"));
  assert(Run("cp -R regular new") == TERMINAL_COPY && !strcmp(c->path,"/Folder/regular"));
  assert(Run("cp -r -- regular -new") == TERMINAL_COPY && !strcmp(copy_request.destination,"/Folder/-new"));
  assert(!Run("cp -r Folder Folder/inside") && state.last_status == COMMAND_FAILURE); // into itself
  assert(!Run("cp -r Folder ./Folder/a/b") && !Run("cp regular -r") && !Run("cp -r -r Folder new") && !Run("cp -r"));
  assert(Run("cp regular new") == TERMINAL_COPY && !(state.options & TERMINAL_RECURSIVE));
  assert(!Run("cp regular x;clear") && !Run("cp regular /../../x"));
  assert(!Run("mv regular new") && !Run("rm regular") && !Run("touch new"));
  c->terminal |= TERMINAL_FILES_HOST;
  assert(Run("mv regular new") == TERMINAL_MOVE && !strcmp(c->path,"/Folder/regular") && !strcmp(destination,"/Folder/new"));
  assert(Run("mv /Documentary /new") == TERMINAL_MOVE && !strcmp(c->path,"/Documentary"));
  assert(Run("rm regular") == TERMINAL_REMOVE && !strcmp(c->path,"/Folder/regular"));
  assert(Run("touch regular") == TERMINAL_TOUCH && !strcmp(c->path,"/Folder/regular"));
  assert(Run("touch new") == TERMINAL_TOUCH && !strcmp(c->path,"/Folder/new"));
  assert(Run("touch -- -new") == TERMINAL_TOUCH && !strcmp(c->path,"/Folder/-new"));
  assert(Run("touch 'Space name/new'") == TERMINAL_TOUCH && !strcmp(c->path,"/Folder/Space name/new"));
  assert(!Run("touch") && !Run("touch ''") && !Run("touch a b") && !Run("touch -c new"));
  assert(!Run("touch /missing/new") && !Run("touch new.") && !Run("touch /Folder"));
  assert(!Run("rm Folder") && !Run("rm missing") && !Run("rm -rf Folder"));
  assert(!Run("mv /Documentary /Documentary") && !Run("mv /Child /child/Nested"));
  assert(!Run("mv /Folder new") && !Run("mv /Browser new") && !Run("mv /Document new"));
  assert(!Run("mv regular") && !Run("mv regular new extra") && !Run("mv -f regular new"));
  assert(!Run("mv regular /missing/new") && !Run("mv regular new."));
  document_dir="/Folder";
  assert(!Run("rm regular") && !Run("touch REGULAR") && !Run("mv regular new"));
  copy_request.document_name="unsaved";
  assert(!Run("mv regular unsaved")); // The destination must not replace a named unsaved document.
  assert(!Run("touch unsaved")); // A named, unsaved document may not exist on disk yet.
  copy_request.document_name="regular";document_dir="/Document/Nested";
  assert(!Run("rmdir /regular"));
  strcpy(state.cwd,"/FOLDER~1");assert(!Run("rmdir /Child"));
  strcpy(state.cwd,"/Folder");
  document_dir="/DOCUME~1";assert(!Run("rmdir /Child"));
  document_dir="/Document/Nested";
  for (int mode=FS_DIR_OPEN; mode<=FS_DIR_CLOSE; ++mode) {
    directory_error=mode+1;directory_closes=0;
    assert(!Run("mkdir /new"));
    assert(directory_closes==(mode==FS_DIR_OPEN ? 0 : 1));
  }
  directory_error=0;
  assert(!Run("rmdir /Folder.") && !Run("rmdir '/Folder '") && !Run("rmdir /FOLDER~1"));
  assert(!Run("mkdir /Folder./new") && !Run("mkdir 'trailing.'"));
  assert(!Run("rmdir /../../oops") && !Run("rmdir x;clear"));
  Print("bad\001name\x7f");
  assert(!strcmp(Slot((state.next + LINES - 1) & (LINES - 1)), "bad?name?"));
  for (int i = 0; i < 30; ++i) Print("output");
  assert(state.count == LINES);
  strcpy(lines.input.text, "pending");
  strcpy(state.browser, "/Folder/\xC3\xBC");
  Save(0); memset(&state, 0, sizeof(state)); Save(1);
  assert(state.count == LINES && !strcmp(lines.input.text, "pending") && !strcmp(state.browser, "/Folder/\xC3\xBC"));
  memset(&state, 0, sizeof(state)); rows = 16;
  Draw(); assert(!strcmp(screen[0], "> ") && !*screen[1] && caret_row == 0 && caret_column == 1);
  strcpy(lines.input.text, "abc"); lines.input.length = 3; lines.input.caret = 1;
  Draw(); assert(!strcmp(screen[0], ">abc ") && caret_row == 0 && caret_column == 2);
  memset(lines.input.text, 'w', FIELD_MAX); lines.input.text[FIELD_MAX] = 0;
  lines.input.length = lines.input.caret = FIELD_MAX;
  lines.input.anchor = 27;
  Draw();
  { unsigned total = FIELD_MAX + 2, last = (total - 1) / 30, r; // ">", the text and the caret's space, in rows of 30
    for (r = 0; r < last; ++r) assert(strlen(screen[r]) == 30);
    assert(strlen(screen[last]) == total - 30 * last && screen[last][total - 30 * last - 1] == ' ');
    assert(caret_row == last && caret_column == total - 1 - 30 * last);
    assert(selections[0][0] == 28 && selections[0][1] == 30);
    for (r = 1; r < last; ++r) assert(selections[r][0] == 0 && selections[r][1] == 30);
    assert(selections[last][0] == 0 && selections[last][1] == total - 1 - 30 * last); }
  memset(&lines.input, 0, sizeof(lines.input));
  Print("first"); Draw();
  assert(!strcmp(screen[0], "first") && !strcmp(screen[1], "> ") && !*screen[2]);
  for (int i = 0; i < LINES; ++i) Print("output");
  Draw(); assert(visible == 15 && !strcmp(screen[15], "> "));
  FieldSet(&lines.input, "abcdef", 6); lines.input.anchor = 2; lines.input.caret = 4;
  Edit(1); assert(clipboard_length == 2 && !memcmp(clipboard, "cd", 2));
  Edit(0); assert(!strcmp(lines.input.text, "abef") && lines.input.anchor == 2 && lines.input.caret == 2);
  Edit(2); assert(!strcmp(lines.input.text, "abcdef"));
  Edit(3); Edit(2); assert(!strcmp(lines.input.text, "cd"));
  FieldKey(&lines.input, 'd', KB_MOD_CTRL); assert(lines.input.caret == 2 && lines.input.anchor == 2);
  clipboard_length = FIELD_MAX + 1; Edit(2); assert(!strcmp(lines.input.text, "cd"));
  memcpy(clipboard, "a\nb", 3); clipboard_length = 3; Edit(2); assert(!strcmp(lines.input.text, "cd"));
  memset(&state,0,sizeof(state));FieldSet(&lines.input,"pwd",3);Save(0);
  { TerminalCommandContext request = {0};request.browser=c;request.command=TERMINAL_EXECUTE;
    assert(CommandMain(&request)==0);Save(1);
    assert(!lines.input.length && state.histories==1 && !strcmp(lines.history,"pwd") && state.count==2);
    FieldSet(&lines.input,"ls -al /Folder",14);Save(0);
    assert(CommandMain(&request)==TERMINAL_LIST);Save(1);
    assert(!lines.input.length && state.options==3 && state.histories==1 && !strcmp(c->path,"/Folder"));
  }
  { TerminalCommandContext request = {0}; request.browser=c;request.command=TERMINAL_EXECUTE;
    request.document_dir="/Document";c->terminal=TERMINAL_WRITES|1;
    FieldSet(&lines.input,"mkdir /new",10);Save(0);
    assert(CommandMain(&request)==TERMINAL_MKDIR);Save(1);
    unsigned char histories=state.histories,count=state.count;
    request.command=TERMINAL_MKDIR;request.error=0;
    assert(CommandMain(&request)==0);Save(1);
    assert(!lines.input.length && state.histories==histories && state.count==count);
    request.error=TERMINAL_NOT_DIRECTORY;assert(CommandMain(&request)==0);Save(1);
    assert(state.histories==histories && state.count==count+1);
  }
  { TerminalCommandContext request = {0};request.browser=c;request.destination=destination;
    request.command=TERMINAL_EXECUTE;c->terminal=TERMINAL_WRITES|TERMINAL_COPY_HOST|1;
    FieldSet(&lines.input,"cp regular /new",15);Save(0);
    assert(CommandMain(&request)==TERMINAL_COPY);Save(1);
    assert(!strcmp(c->path,"/regular") && !strcmp(destination,"/new") && !lines.input.length);
    unsigned char histories=state.histories,count=state.count;
    request.command=TERMINAL_COPY;request.error=8;
    assert(CommandMain(&request)==0);Save(1);
    assert(state.histories==histories && state.count==count+1);
  }
  for (unsigned char action=TERMINAL_MOVE;action<=TERMINAL_TOUCH;++action) {
    TerminalCommandContext request = {0};request.browser=c;request.command=action;
    unsigned char histories=state.histories,count=state.count;
    assert(CommandMain(&request)==0);Save(1);
    assert(state.histories==histories && state.count==count);
    request.error=1;assert(CommandMain(&request)==0);Save(1);
    assert(state.histories==histories && state.count==(count<LINES ? count+1 : LINES));
  }
  { TerminalCommandContext request = {0};request.browser=c;
    c->terminal=TERMINAL_TOOLS_HOST|1;
    strcpy(state.cwd,"/Folder");strcpy(state.browser,"/Browser/Child");
    assert(ToolRun(&request,"edit")==BROWSE_EDITOR && !strcmp(c->path,"/Browser/Child"));
    assert(!ToolRun(&request,"edit ''"));
    assert(ToolRun(&request,"edit regular")==BROWSE_OPEN && c->view==VIEW_TEXT && !strcmp(c->path,"/Folder/regular"));
    assert(c->length==7 && !strcmp(c->entry->name,"regular") && !strcmp(c->find,"regular"));
    assert(ToolRun(&request,"open /Folder")==BROWSE_TERMINAL && !strcmp(c->path,"/Folder") && c->length==7);
    assert(!ToolRun(&request,"open missing"));
    c->sorted=SORTED_VALID|SORTED_FILTER|1; // the browser's order and filter belong to its own folder
    assert(ToolRun(&request,"open regular")==BROWSE_OPEN && c->view==VIEW_AUTO && !c->sorted);
    { unsigned char* raw=(unsigned char*)&request;unsigned n; // asm needs BuildRequest's full record
      for(n=offsetof(TerminalCommandContext,invocation);n<sizeof(request);++n)raw[n]=0xEE;
      Save(1);strcpy(lines.history,"asm a.asm");state.histories=1;Save(0);
      request.command=TERMINAL_OPEN;assert(!ToolMain(&request));
      for(n=offsetof(TerminalCommandContext,invocation);n<sizeof(request);++n)assert(raw[n]==0xEE);
      memset(raw+offsetof(TerminalCommandContext,invocation),0,sizeof(request)-offsetof(TerminalCommandContext,invocation)); }
    assert(ToolRun(&request,"stat regular")==BROWSE_INFO && !c->entry->dir);
    assert(ToolRun(&request,"stat /")==BROWSE_INFO && c->entry->dir && !strcmp(c->entry->name,"/"));
    assert(!ToolRun(&request,"stat missing"));
    assert(ToolRun(&request,"run game.gb")==BROWSE_OPEN && c->view==VIEW_AUTO);
    assert(ToolRun(&request,"run GAME.GB")==BROWSE_OPEN);
    assert(!ToolRun(&request,"run regular") && !ToolRun(&request,"edit Folder"));
    assert(ToolRun(&request,"grep needle")==BROWSE_GREP && c->view==FIND_SEEDED && !strcmp((char*)memory[3]+1,"needle"));
    assert(ToolRun(&request,"grep")==BROWSE_GREP && c->view==FIND_SEARCH && !strcmp((char*)memory[3]+1,"needle"));
    assert(ToolRun(&request,"find 'Space name'")==BROWSE_TERMINAL && c->start==BROWSE_SEARCH && c->view==SEARCH_SEEDED);
    assert(!strcmp(c->path,"/Folder") && !strcmp((char*)memory[4]+FILTER_TEXT,"Space name"));
  }
  puts("Terminal parser, paths, output bounds, inline prompt and PSRAM state passed");
}
