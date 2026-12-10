#include <assert.h>
#include <stdio.h>
#include <string.h>
#define HOST_TEST
#include "../modules/terminal/termedit.c"

unsigned char ModStream(unsigned char op, void* request) { static unsigned char scratch[512]; if(op==STREAM_SCRATCH) { *(ModuleStream**)request=(ModuleStream*)scratch; return 0; } return 4; }

static unsigned char memory[3][512];
unsigned char* psram_window;
static BrowseContext context;
static FileEntry entry;
static unsigned int counts[2], pages;
static const char** names;
static const unsigned char* dirs;
static char listed[PATH_SIZE];
static unsigned char list_error, entry_error;
static unsigned int event;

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
unsigned char ModFrame(void) { ++pages; return 0; }
unsigned int ModEvent(void) { return event ? event : KEY_ENTER; }
char* ModString(char* dest, unsigned int id) {
  const char* text = id == S_TERMINAL_COMPLETE_LONG ? "too long" : id == S_TERMINAL_NO_MATCH ? "no match" :
    id == S_TERMINAL_COMPLETE_POSITION ? "position" : id == S_TERMINAL_COMPLETE_SYNTAX ? "syntax" :
    id == S_TERMINAL_DIRECTORY_ERROR ? "directory error" : id == S_TERMINAL_ENTRY_ERROR ? "entry error" : "more";
  strcpy(dest,text);return dest+strlen(text);
}
unsigned char ModList(const char* path, const char* find) { (void)find; strcpy(listed,path);return list_error; }
unsigned char ModEntry(unsigned int index, void* dest) {
  FileEntry* e = dest; if(entry_error)return 1;strcpy(e->name,names[index]);e->dir=dirs ? dirs[index] : 0;return 0;
}
static void Reset(const char* text) {
  memset(&state,0,sizeof(state));memset(&context,0,sizeof(context));
  c=&context;c->entry=&entry;c->counts=counts;c->stride=40;
  strcpy(lines.input.text,text);lines.input.length=lines.input.caret=lines.input.anchor=strlen(text);
  rows=8;remaining=7;cancelled=offset=pages=0;counts[0]=0;
  names=0;dirs=0;list_error=entry_error=0;event=0;listed[0]=0;
}
static const char* Last(void) { return Slot((state.next + LINES - 1) & (LINES - 1)); }
int main(void) {
  static const char* files[]={"space name.txt","space nest.txt","Other.txt","Sub Dir","semi;name.txt","dollar$.txt"};
  static const unsigned char folders[]={0,0,0,1,0,0};
  Reset("pw");Complete();assert(!strcmp(lines.input.text,"pwd ") && !state.count);
  Reset("he");Complete();assert(!strcmp(lines.input.text,"he") && state.count==3); // help/head/hexdump, no common extension
  Reset("h");Complete();assert(!strcmp(lines.input.text,"h") && state.count==4); // also history
  Reset("");Complete();assert(state.count==16 && pages==4 && !*lines.input.text); // 29 commands, 7 rows a page
  Reset("as");Complete();assert(!strcmp(lines.input.text,"asm "));
  Reset("asm oth");names=files;dirs=folders;counts[0]=6;Complete();assert(!strcmp(lines.input.text,"asm Other.txt "));
  Reset("asm main.asm -o oth");names=files;dirs=folders;counts[0]=6;Complete();assert(!strcmp(lines.input.text,"asm main.asm -o Other.txt "));
  Reset("modules ");Complete();assert(!strcmp(Last(),"no match") && !*listed);
  Reset("cat spa");names=files;dirs=folders;counts[0]=6;Complete();
  assert(!strcmp(lines.input.text,"cat space\\ n") && !*listed && !state.count);
  Complete();assert(state.count==2 && !strcmp(lines.input.text,"cat space\\ n"));
  Reset("cat \"space na");names=files;dirs=folders;counts[0]=6;Complete();
  assert(!strcmp(lines.input.text,"cat space\\ name.txt ") && lines.input.caret==lines.input.length && lines.input.anchor==lines.input.length);
  Reset("cat 'space na");names=files;dirs=folders;counts[0]=6;Complete();assert(!strcmp(lines.input.text,"cat space\\ name.txt "));
  Reset("cd ");names=files;dirs=folders;counts[0]=6;Complete();assert(!strcmp(lines.input.text,"cd Sub\\ Dir/"));
  Reset("mkd");Complete();assert(!strcmp(lines.input.text,"mkdir "));
  Reset("cp oth");names=files;dirs=folders;counts[0]=6;Complete();assert(!strcmp(lines.input.text,"cp Other.txt "));
  Reset("cp Other.txt su");names=files;dirs=folders;counts[0]=6;Complete();assert(!strcmp(lines.input.text,"cp Other.txt Sub\\ Dir/"));
  Reset("cp -- Other.txt spa");names=files;dirs=folders;counts[0]=6;Complete();assert(!strcmp(lines.input.text,"cp -- Other.txt space\\ n"));
  Reset("mv oth");names=files;dirs=folders;counts[0]=6;Complete();assert(!strcmp(lines.input.text,"mv Other.txt "));
  Reset("mv Other.txt su");names=files;dirs=folders;counts[0]=6;Complete();assert(!strcmp(lines.input.text,"mv Other.txt Sub\\ Dir/"));
  Reset("rm oth");names=files;dirs=folders;counts[0]=6;Complete();assert(!strcmp(lines.input.text,"rm Other.txt "));
  Reset("touch oth");names=files;dirs=folders;counts[0]=6;Complete();assert(!strcmp(lines.input.text,"touch Other.txt "));
  Reset("touch a b");Complete();assert(!strcmp(Last(),"syntax") && !*listed);
  Reset("ed");Complete();assert(!strcmp(lines.input.text,"edit "));
  Reset("op");Complete();assert(!strcmp(lines.input.text,"open "));
  Reset("ru");Complete();assert(!strcmp(lines.input.text,"run "));
  Reset("edit oth");names=files;dirs=folders;counts[0]=6;Complete();assert(!strcmp(lines.input.text,"edit Other.txt "));
  Reset("open su");names=files;dirs=folders;counts[0]=6;Complete();assert(!strcmp(lines.input.text,"open Sub\\ Dir/"));
  Reset("grep oth");Complete();assert(!strcmp(lines.input.text,"grep oth") && !*listed);
  Reset("find su");Complete();assert(!strcmp(lines.input.text,"find su") && !*listed);
  Reset("cp a b extra");Complete();assert(!strcmp(Last(),"syntax") && !*listed);
  Reset("cp -r su");names=files;dirs=folders;counts[0]=6;Complete();assert(!strcmp(lines.input.text,"cp -r Sub\\ Dir/"));
  Reset("cp -r Other.txt su");names=files;dirs=folders;counts[0]=6;Complete();assert(!strcmp(lines.input.text,"cp -r Other.txt Sub\\ Dir/"));
  Reset("cp -f su");Complete();assert(!strcmp(Last(),"syntax") && !*listed);
  Reset("cp Other.txt -r su");Complete();assert(!strcmp(Last(),"syntax") && !*listed);
  Reset("rmdir su");names=files;dirs=folders;counts[0]=6;Complete();assert(!strcmp(lines.input.text,"rmdir Sub\\ Dir/"));
  Reset("mkdir -- su");names=files;dirs=folders;counts[0]=6;Complete();assert(!strcmp(lines.input.text,"mkdir -- Sub\\ Dir/"));
  Reset("rmdir su extra");Complete();assert(!strcmp(Last(),"syntax") && !*listed);
  Reset("ls su");names=files;dirs=folders;counts[0]=6;Complete();assert(!strcmp(lines.input.text,"ls Sub\\ Dir/"));
  Reset("ls -a -l -- su");names=files;dirs=folders;counts[0]=6;Complete();assert(!strcmp(lines.input.text,"ls -a -l -- Sub\\ Dir/"));
  Reset("ls -al su");names=files;dirs=folders;counts[0]=6;Complete();assert(!strcmp(lines.input.text,"ls -al Sub\\ Dir/"));
  Reset("cat /Folder/oth");names=files;counts[0]=6;Complete();assert(!strcmp(listed,"/Folder") && !strcmp(lines.input.text,"cat /Folder/Other.txt "));
  Reset("cat ../oth");strcpy(state.cwd,"/Folder/Child");names=files;counts[0]=6;Complete();assert(!strcmp(listed,"/Folder") && !strcmp(lines.input.text,"cat ../Other.txt "));
  Reset("cd ..");strcpy(state.cwd,"/Folder");Complete();assert(!strcmp(lines.input.text,"cd ../"));
  Reset("cd ..");Complete();assert(!strcmp(lines.input.text,"cd ..") && !strcmp(Last(),"no match"));
  Reset("cat semi");names=files;counts[0]=6;Complete();assert(!strcmp(lines.input.text,"cat semi\\;name.txt "));
  Reset("cat doll");names=files;counts[0]=6;Complete();assert(!strcmp(lines.input.text,"cat dollar\\$.txt "));
  // After ; && ||, the line's last command completes as a first one.
  Reset("cat x;cle");Complete();assert(!strcmp(lines.input.text,"cat x;clear ") && !*listed);
  Reset("cd x && pw");Complete();assert(!strcmp(lines.input.text,"cd x && pwd "));
  Reset("pwd||cat oth");names=files;dirs=folders;counts[0]=6;Complete();assert(!strcmp(lines.input.text,"pwd||cat Other.txt "));
  Reset("cat a ; cp a b extra");Complete();assert(!strcmp(Last(),"syntax") && !*listed); // still the last command's rules
  Reset("pwd ';' pw");Complete();assert(!strcmp(Last(),"syntax")); // quoted: one command, pwd's operand
  Reset("pwd & pw");Complete();assert(!strcmp(Last(),"syntax") && !*listed);
  Reset("pwd > o; pw");Complete();assert(!strcmp(Last(),"syntax")); // redirections stay unsupported
  Reset("cat x\\");Complete();assert(!strcmp(Last(),"syntax"));
  Reset("ls x y");Complete();assert(!strcmp(Last(),"syntax"));
  Reset("pw");lines.input.caret=1;Complete();assert(!strcmp(lines.input.text,"pw") && !strcmp(Last(),"position"));
  Reset("pw");lines.input.anchor=0;Complete();assert(!strcmp(lines.input.text,"pw") && !strcmp(Last(),"position"));
  Reset("cat other");list_error=1;Complete();assert(!strcmp(lines.input.text,"cat other") && !strcmp(Last(),"directory error"));
  Reset("cat other");counts[0]=1;entry_error=1;Complete();assert(!strcmp(Last(),"entry error"));
  { // a line of FIELD_MAX: "pwd;" commands, "cat " and a 60-byte name (FAT's names are shorter than the line)
    static char long_name[62], exact_name[61], typed[FIELD_MAX + 1], whole[FIELD_MAX + 1];
    static const char* long_names[]={long_name}; static const char* exact[]={exact_name};
    typedef char Fits[(FIELD_MAX - 64) % 4 == 0 ? 1 : -1];
    memset(long_name,'a',61);memset(exact_name,'a',60);
    for (int i = 0; i < (FIELD_MAX - 64) / 4; ++i) strcat(typed,"pwd;");
    strcat(typed,"cat a");strcpy(whole,typed);strcpy(whole+strlen(whole)-1,exact_name);
    Reset(typed);names=long_names;counts[0]=1;
    Complete();assert(!strcmp(lines.input.text,typed) && !strcmp(Last(),"too long"));
    Reset(typed);names=exact;counts[0]=1;
    Complete();assert(lines.input.length==FIELD_MAX && !strcmp(lines.input.text,whole));
    Reset(typed);names=exact;dirs=folders+3;counts[0]=1;Complete();
    assert(!strcmp(lines.input.text,typed) && !strcmp(Last(),"too long")); } // a directory's slash must also fit
  { static const char* utf8[]={"caf\xC3\xA9.txt","caf\xC3\xAA.txt"};Reset("cat ca");names=utf8;counts[0]=2;
    Complete();assert(!strcmp(lines.input.text,"cat caf"));
    Reset("ls -al ca");names=utf8;dirs=(const unsigned char[]){1,1};counts[0]=2;Complete();
    assert(!strcmp(lines.input.text,"ls -al caf")); }
  assert(sizeof(state)<=512);
  puts("Terminal command/path completion, quoting, common prefixes, bounds, UTF-8 boundaries and errors passed");
}
