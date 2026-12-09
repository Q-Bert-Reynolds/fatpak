// The real redirection page against a byte-addressed filesystem and injected
// failures. The mock rename refuses occupied destinations like FatFs.
#define main TerminalBaseMain
#define TERMINAL_STORAGE_TEST
#define TERMINAL_REDIRECT_TEST
#include "test_terminal.c"
#undef main

typedef struct { char name[128]; unsigned char bytes[2048]; unsigned int size; } RedirectDisk;
static RedirectDisk disk[16];
static int active_disk = -1, directory_cursor;
static unsigned char redirect_fail_op = 255, redirect_short;
static unsigned int stream_opens, write_opens, host_steps, fail_steps;
static const char* alias_name;
static int alias_disk;
static int Lookup(const char* name) {
  for (int i=0;i<16;++i) if (*disk[i].name && !strcmp(disk[i].name,name)) return i;
  return -1;
}
static int Make(const char* name, const char* text) {
  int n=Lookup(name);
  if(n<0) for(n=0;n<16 && *disk[n].name;++n);
  assert(n<16);strcpy(disk[n].name,name);disk[n].size=strlen(text);
  memcpy(disk[n].bytes,text,disk[n].size);return n;
}
unsigned char ModDirectory(unsigned char mode,const char* name,void* entry) {
  if(mode==FS_DIR_OPEN) { if(*name) return 4;directory_cursor=0;return 0; }
  if(mode==FS_DIR_CLOSE) return 0;
  FileEntry* e=entry;
  while(directory_cursor<16 && !*disk[directory_cursor].name) ++directory_cursor;
  e->dir=0;
  e->size=directory_cursor<16?disk[directory_cursor].size:0;
  if(directory_cursor==16) e->name[0]=0;
  else strcpy(e->name,disk[directory_cursor++].name+1);
  return 0;
}
unsigned char ModStream(unsigned char op,void* request) {
  static unsigned char scratch[512];
  if(op==STREAM_SCRATCH){*(ModuleStream**)request=(ModuleStream*)scratch;return 0;}
  ModuleStream* io=request;
  if(op==redirect_fail_op){if(op==STREAM_CLOSE)active_disk=-1;return 1;}
  if(op<=STREAM_REPLACE_OPEN) {
    assert(active_disk<0);++stream_opens;
    if(op!=STREAM_READ_OPEN)++write_opens;
    int n=Lookup(io->data);
    if(n<0 && alias_name && !strcmp(io->data,alias_name))n=alias_disk;
    if(n<0 && op==STREAM_READ_OPEN) return 4;
    if(n<0) n=Make(io->data,"");
    active_disk=n;
    if(op==STREAM_REPLACE_OPEN) disk[n].size=0;
    return 0;
  }
  assert(active_disk>=0);
  if(op==STREAM_CLOSE){active_disk=-1;return 0;}
  assert(op==STREAM_WRITE);
  unsigned n=redirect_short?io->count/2:io->count;
  assert(disk[active_disk].size+n<=sizeof(disk[0].bytes));
  memcpy(disk[active_disk].bytes+disk[active_disk].size,io->data,n);
  disk[active_disk].size+=n;io->done=n;return 0;
}
static BrowseContext browser;
static FileEntry entry;
static TerminalCommandContext request;
static void Reset(void) {
  memset(memory,0,sizeof(memory));memset(&state,0,sizeof(state));memset(&browser,0,sizeof(browser));
  memset(disk,0,sizeof(disk));memset(&request,0,sizeof(request));
  memset(&redirect,0,sizeof(redirect));
  browser.entry=&entry;browser.stride=40;c=&browser;request.browser=c;
  request.document_dir="";request.document_name="";
  ModuleCommand* cmd=&request.invocation;
  cmd->version=COMMAND_VERSION;cmd->size=COMMAND_SIZE;cmd->id=COMMAND_BUILD;cmd->phase=COMMAND_DONE;
  cmd->output=cmd->diagnostic=COMMAND_CONSOLE;cmd->invocation[0]=7;
  active_disk=-1;redirect_fail_op=255;redirect_short=0;stream_opens=write_opens=host_steps=fail_steps=0;alias_name=0;
  Make("/project.gbp","manifest");Save(0);
}
static void ParseRedirect(const char* command) {
  Copy(state.input.text,command);state.input.length=strlen(command);Save(0);
  TerminalRedirectParse(&request);Save(1);RedirectSave(1);
}
static void Start(const char* command) {
  ParseRedirect(command);
  assert(redirect.mode);
  assert(TerminalRedirectStart(&request,"/project.gbp",0));
}
static void Contents(const char* name,const char* text) {
  int n=Lookup(name);assert(n>=0);assert(disk[n].size==strlen(text));assert(!memcmp(disk[n].bytes,text,strlen(text)));
}
static unsigned char Host(void) {
  unsigned char error=0;char destination[128];
  Window(SORT_META);if(request.invocation.continuation[0]==2)strcpy(destination,(char*)WINDOW+256);
  ++host_steps;
  int source=Lookup(browser.path);
  if(fail_steps & (1u<<host_steps)) error=1;
  else if(source<0) error=4;
  else if(request.invocation.continuation[0]==2) {
    if(Lookup(destination)>=0) error=8;
    else strcpy(disk[source].name,destination);
  }
  else disk[source].name[0]=0;
  request.error=error;return TerminalRedirectFinish(&request,0);
}
static void Finish(const char* summary) {
  unsigned char action=TerminalRedirectFinish(&request,summary);
  for(unsigned n=0;action;++n){assert(n<6);assert(action==TERMINAL_COMMAND_FILE);action=Host();}
  assert(active_disk<0);
}
static void Chunk(unsigned int count) {
  ModuleCommandOutput* o=&request.output;
  o->block[0]=SORT_META&255;o->block[1]=SORT_META>>8;
  o->offset[0]=0;o->offset[1]=1;o->count[0]=count;o->count[1]=count>>8;
  o->channel=COMMAND_STDERR;o->flags=COMMAND_OUTPUT_END;
  Window(SORT_META);for(unsigned i=0;i<count && i<256;++i)WINDOW[256+i]='a'+i%26;
  TerminalRedirectOutput(&request);
}
#ifndef TERMINAL_ASM_TEST
int main(void) {
  const char* valid[]={"build > out"," build 1>>'out file'","build 2> out","build 2>>out","build > \"out file\"","build > out\\ file"};
  for(unsigned i=0;i<sizeof(valid)/sizeof(*valid);++i){Reset();ParseRedirect(valid[i]);assert(redirect.mode);assert(!write_opens);assert(!strcmp(state.history[0],valid[i]));assert(state.options==128);}
  const char* invalid[]={"build >","build > ''","build > out extra","build > out > other","build > 'out","build > out\\","build > out | cat","build > out;pwd","cat > out","build 'a>b'","build a\\>b","pwd",""};
  for(unsigned i=0;i<sizeof(invalid)/sizeof(*invalid);++i){Reset();ParseRedirect(invalid[i]);assert(!redirect.mode);assert(!strcmp(state.input.text,invalid[i]));assert(!write_opens);}
  Reset();ParseRedirect("build > out");browser.terminal=TERMINAL_COMMANDS_HOST;unsigned long echoed=state.total;assert(Execute()==TERMINAL_BUILD && state.total==echoed);
  Reset();Make("/out","old");Start("build > out");Contents("/out","old");Finish("build: OK\n");Contents("/out","build: OK\n");assert(host_steps==3);
  Reset();Start("build > out");Finish("build: OK\n");Contents("/out","build: OK\n");assert(host_steps==1);
  Reset();Make("/out","old\n");Start("build >> out");Finish("build: OK\n");Contents("/out","old\nbuild: OK\n");assert(!host_steps);
  Reset();Make("/out","old");Start("build 2> out");Chunk(256);assert(!request.error && !request.output.count[1]);Contents("/out","old");Finish("build: failed\n");int n=Lookup("/out");assert(disk[n].size==270);for(unsigned i=0;i<256;++i)assert(disk[n].bytes[i]=='a'+i%26);
  for(unsigned op=STREAM_WRITE;op<=STREAM_CLOSE;op+=3){Reset();Make("/out","old");Start("build 2> out");redirect_fail_op=op;Chunk(12);assert(request.error && request.output.count[0]==12);redirect_fail_op=255;Finish("");Contents("/out","old");assert(request.invocation.status==COMMAND_IO);assert(Lookup("/~t0007.tmp")<0);}
  Reset();Make("/out","old");Start("build 2> out");redirect_short=1;Chunk(12);assert(request.error);redirect_short=0;Finish("");Contents("/out","old");
  // Refuse malformed chunks before opening a sink.
  Reset();Start("build 2> out");unsigned opens=stream_opens;Chunk(257);assert(request.error && stream_opens==opens);Finish("");
  for(unsigned step=1;step<=3;++step){Reset();Make("/out","old");Start("build > out");fail_steps=1u<<step;Finish("new");assert(request.invocation.status==COMMAND_IO);Contents("/out",step==3?"new":"old");}
  Reset();Make("/out","old");Start("build > out");fail_steps=(1u<<2)|(1u<<3);Finish("new");Contents("/~t0007.bak","old");Contents("/~t0007.tmp","new");assert(Lookup("/out")<0);
  // Existing recovery files, the project input and active editor are protected.
  Reset();Make("/~t0007.tmp","recover");ParseRedirect("build > out");assert(!TerminalRedirectStart(&request,"/project.gbp",0));Contents("/~t0007.tmp","recover");assert(!write_opens);
  Reset();ParseRedirect("build > project.gbp");assert(!TerminalRedirectStart(&request,"/project.gbp",0));Contents("/project.gbp","manifest");assert(!write_opens);
  Reset();Make("/out","edits");request.document_name="out";ParseRedirect("build > out");assert(!TerminalRedirectStart(&request,"/project.gbp",0));Contents("/out","edits");assert(!write_opens);
  Reset();ParseRedirect("build > /GBCSYS/TERM.TMP");assert(!TerminalRedirectStart(&request,"/project.gbp",0));assert(!write_opens);
  Reset();ParseRedirect("build > /gbcsys/history.dat");assert(!TerminalRedirectStart(&request,"/project.gbp",0));assert(!write_opens);
  // The build writes these after the sink opens: ROMs anywhere, build files beside project.gbp.
  { static const char* const outputs[]={"build > game.gb","build > OUT.GBC","build 2>> build.log","build > BUILD.CACHE","build > build.obj"};
    unsigned i;for(i=0;i<sizeof(outputs)/sizeof(outputs[0]);++i){Reset();ParseRedirect(outputs[i]);assert(redirect.mode);assert(!TerminalRedirectStart(&request,"/project.gbp",0));assert(!write_opens);} }
  Reset();ParseRedirect("build > build.log");assert(TerminalRedirectStart(&request,"/game/project.gbp",0)); // another folder's build.log
  Reset();ParseRedirect("build > game.gbx");assert(TerminalRedirectStart(&request,"/project.gbp",0));
  Reset();alias_disk=Make("/long filename.txt","untouched");alias_name="/LONGFI~1.TXT";request.document_name="long filename.txt";ParseRedirect("build >> LONGFI~1.TXT");assert(!TerminalRedirectStart(&request,"/project.gbp",0));Contents("/long filename.txt","untouched");assert(!write_opens);
  Reset();alias_disk=Make("/long temp file.tmp","recover");alias_name="/~t0007.tmp";ParseRedirect("build > out");assert(!TerminalRedirectStart(&request,"/project.gbp",0));Contents("/long temp file.tmp","recover");assert(!write_opens);
  Reset();Make("/~t0007.bak","backup");ParseRedirect("build > out");assert(!TerminalRedirectStart(&request,"/project.gbp",0));Contents("/~t0007.bak","backup");assert(!write_opens);
  Reset();ParseRedirect("build > ~t0007.tmp");assert(!TerminalRedirectStart(&request,"/project.gbp",0));assert(!write_opens);
  Reset();ParseRedirect("build > out");redirect_fail_op=STREAM_REPLACE_OPEN;assert(!TerminalRedirectStart(&request,"/project.gbp",0));assert(request.invocation.status==COMMAND_IO);assert(Lookup("/out")<0);
  Reset();Make("/out","old");ParseRedirect("build > out");redirect_fail_op=STREAM_CLOSE;assert(!TerminalRedirectStart(&request,"/project.gbp",0));redirect_fail_op=255;Finish("");Contents("/out","old");assert(Lookup("/~t0007.tmp")<0);
  Reset();request.invocation.id=COMMAND_ASM;ParseRedirect("asm main.asm > out");assert(redirect.mode);assert(!TerminalRedirectStart(&request,"/main.asm","/out"));assert(!write_opens);
  Reset();request.invocation.id=COMMAND_CC;ParseRedirect("cc -S main.c 2> out");assert(redirect.mode);
  Reset();ParseRedirect("ccx main.c > out");assert(!redirect.mode);
  Reset();request.invocation.id=COMMAND_ASM;ParseRedirect("asm main.asm > out");assert(!TerminalRedirectStart(&request,"/main.asm","/~t0007.tmp"));assert(!write_opens);
  Reset();request.invocation.id=COMMAND_ASM;ParseRedirect("asm main.asm 2> out");assert(TerminalRedirectStart(&request,"/main.asm","/main.gb"));Chunk(12);assert(!request.error);Finish("asm: failed\n");assert(disk[Lookup("/out")].size==24);
  Reset();Start("build > out");Finish("");ParseRedirect("pwd");assert(!redirect.mode);
  puts("Terminal redirection: syntax, chunks, append, replacement, I/O failures, rollback and recovery passed");
}
#endif
