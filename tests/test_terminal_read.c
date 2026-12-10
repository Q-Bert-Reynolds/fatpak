#include <assert.h>
#include <stdio.h>
#include <string.h>
#define HOST_TEST
#include "../modules/terminal/termread.c"

unsigned char ModStream(unsigned char op, void* request) { static unsigned char scratch[512]; if(op==STREAM_SCRATCH) { *(ModuleStream**)request=(ModuleStream*)scratch; return 0; } return 4; }

static unsigned char memory[3][512];
unsigned char* psram_window;
static const char* source;
static unsigned long source_size, last_offset;
static unsigned int pages, entries, raw_at, opens, closes;
static unsigned char directory_error, next_error;
static unsigned int stop;
static unsigned char fail_read;
static const char** names;
static const unsigned char* directories;
static BrowseContext context;
static FileEntry entry;
static unsigned int counts[2];

void psram_select(unsigned int block) {
  static unsigned char line_block[512];
  if (block == TERMINAL_LINE_BLOCK) { psram_window = line_block; return; }
  assert(block >= TERMINAL_BLOCK && block < TERMINAL_BLOCK + 3);
  psram_window = memory[block - TERMINAL_BLOCK];
}
unsigned char ModWidth(const char* text) { return strlen(text) * 4; }
void ModText(unsigned char row, unsigned char col, const char* text) { (void)row; (void)col; (void)text; }
void ModSelect(unsigned char row, unsigned char first, unsigned char end) { (void)row; (void)first; (void)end; }
void ModCaret(unsigned char row, unsigned char col) { (void)row; (void)col; }
unsigned char ModPanel(unsigned char flags) { (void)flags; return 0; }
char* ModString(char* dest, unsigned int id) {
  const char* text = id == S_TERMINAL_MORE ? "-- more --" : id == S_TERMINAL_SIZE ? "Bytes: " :
    id == S_TERMINAL_MODIFIED ? "Modified: " : id == S_TERMINAL_FILE ? "File" :
    id == S_TERMINAL_DIRECTORY ? "Directory" : id == S_TERMINAL_EMPTY ? "(empty)" :
    id == S_TERMINAL_READ_ERROR ? "Read error" : "message";
  strcpy(dest, text); return dest + strlen(text);
}
unsigned char ModKey(void) { return 0; }
unsigned char ModFrame(void) { ++pages; return 0; }
unsigned int ModEvent(void) { return stop ? stop : KEY_ENTER; }
unsigned char ModRead(unsigned long offset, char* dest, unsigned char length) {
  last_offset = offset;
  if (fail_read || offset >= source_size) return 0;
  if (length > source_size - offset) length = source_size - offset;
  memcpy(dest, source + offset, length); return length;
}
unsigned char ModList(const char* path, const char* find) { (void)path; (void)find; counts[0] = entries; return 0; }
unsigned char ModEntry(unsigned int index, void* dest) {
  FileEntry* e = dest; if(names)strcpy(e->name,names[index]);else snprintf(e->name, sizeof(e->name), "item%u", index); e->dir = directories ? directories[index] : 0; return 0;
}
unsigned char ModDirectory(unsigned char mode, const char* path, void* dest) {
  FileEntry* e = dest; (void)path;
  if (!mode) { ++opens; raw_at = 0; return directory_error; }
  if (mode == 2) { ++closes; return 0; }
  if (next_error) return next_error;
  while (raw_at < entries) {
    ModEntry(raw_at++, e);
    if (mode == 3 && e->name[0] == '.') continue;
    return 0;
  }
  e->name[0] = 0; return 0;
}
static void Reset(const char* text) {
  memset(&state, 0, sizeof(state)); memset(&context, 0, sizeof(context));
  context.entry = &entry; context.counts = counts; context.stride = 40;
  c = &context; rows = 8; remaining = 7; cancelled = offset = status = 0; pages = stop = fail_read = 0; opens = closes = directory_error = next_error = 0;
  source = text; source_size = strlen(text); last_offset = 0; names = 0; directories = 0;
}
static const char* Row(unsigned char index) { return Slot((state.next + LINES - state.count + index) & (LINES - 1)); }
static void Read(unsigned char command) {
  TerminalCommandContext request; request.command = command; request.size = source_size; Text(&request);
}
int main(void) {
  char longline[302], lines[512];
  Reset("one\ttwo\r\nthree\rfour\n"); Read(TERMINAL_CAT);
  assert(state.count == 3 && !strcmp(Row(0), "one two") && !strcmp(Row(1), "three") && !strcmp(Row(2), "four"));
  Reset("a\001b\x7f\n"); Read(TERMINAL_CAT); assert(!strcmp(Row(0), "a?b?"));
  memset(longline, 'w', 300); longline[300] = '\n'; longline[301] = 0;
  Reset(longline); Read(TERMINAL_CAT);
  assert(state.count == 10 && pages == 1);
  for (unsigned i=0;i<10;++i) assert(strlen(Row(i)) == 30);
  strcpy(lines, ""); for(unsigned i=0;i<30;++i) { char s[12]; snprintf(s,sizeof(s),"line%u\n",i); strcat(lines,s); }
  Reset(lines); Read(TERMINAL_HEAD); assert(state.count == 10 && !strcmp(Row(9), "line9") && pages == 1);
  Reset(lines); stop = KEY_BACKSPACE; Read(TERMINAL_CAT); assert(cancelled && state.count == 7 && pages == 1 && last_offset <= 64);
  Reset(lines); stop = (KB_MOD_CTRL << 8) | 'c'; Read(TERMINAL_CAT); assert(cancelled && !c->result);
  Reset(lines); stop = KEY_MENU; Read(TERMINAL_CAT); assert(cancelled && c->result == 2);
  Reset(lines); fail_read = 1; Read(TERMINAL_CAT); assert(state.count == 1 && !strcmp(Row(0), "Read error") && status == COMMAND_IO);
  { char address[9]; *HexOffset(address, 0x1234ABCDUL) = 0; assert(!strcmp(address, "1234ABCD")); }
  Reset("abcde"); { TerminalCommandContext request; request.size = 5; Hex(&request); }
  assert(state.count == 2 && !strcmp(Row(0), "00000000  61 62 63 64  abcd") && !strcmp(Row(1), "00000004  65           e"));
  Reset(""); entries = 40; Listing(); assert(state.count == 16 && pages == 5 && !strcmp(Row(15), "item39"));
  Reset(""); entry.dir = 0; entry.size = 1234567890UL; entry.date = ((2026-1980)<<9) | (12<<5) | 6; entry.time = (13<<11) | (42<<5);
  Stat(); assert(state.count == 3 && !strcmp(Row(1), "Bytes: 1234567890") && !strcmp(Row(2), "Modified: 2026-12-06 13:42"));
  Reset(""); Read(TERMINAL_CAT); assert(!state.count && !pages);
  { static char large[65541]; memset(large, 'x', 65540); large[65536] = 'Z'; large[65540] = 0;
    Reset(large); Read(TERMINAL_CAT); assert(last_offset >= 65536 && state.count == 16 && pages > 100);
    assert(strchr(Row(15), 'Z'));
  }
  { static const char* files[]={"terminal.mod","ROGUE.MOD","TERMEDIT.MOD","TermRead.Mod","CLOCK.MOD"};
    static const unsigned char dirs[]={0,0,0,0,1}; Reset(""); names=files; directories=dirs; entries=5;
    Modules(); assert(state.count==3 && !strcmp(Row(0),"24 TERMINAL.MOD") && !strcmp(Row(1),"26 TERMEDIT.MOD") && !strcmp(Row(2),"25 TERMREAD.MOD"));
  }
  { static const char* files[]={"visible.txt",".gitignore",".git"};
    static const unsigned char dirs[]={0,0,1};Reset("");names=files;directories=dirs;entries=3;
    Listing();assert(state.count==1 && !strcmp(Row(0),"visible.txt") && opens==1 && closes==1);
    Reset("");names=files;directories=dirs;entries=3;state.options=TERMINAL_ALL;Listing();
    assert(state.count==3 && !strcmp(Row(1),".gitignore") && !strcmp(Row(2),".git/") && closes==1);
    Reset("");names=files;entries=1;state.options=TERMINAL_LONG;
    entry.size=123;entry.date=((2026-1980)<<9)|(12<<5)|6;entry.time=(13<<11)|(42<<5);Listing();
    assert(state.count==2 && !strcmp(Row(0),"- 123 2026-12-06 13:42") && !strcmp(Row(1),"visible.txt"));
    Reset("");directory_error=1;Listing();assert(opens==1 && closes==0 && state.count==1);
    Reset("");next_error=1;Listing();assert(opens==1 && closes==1 && state.count==1);
    Reset("");entries=40;stop=KEY_BACKSPACE;Listing();assert(cancelled && closes==1 && raw_at==8);
  }
  puts("Terminal streaming text, wrapping, head, hex, paged listing, metadata, errors and cancellation passed");
}
