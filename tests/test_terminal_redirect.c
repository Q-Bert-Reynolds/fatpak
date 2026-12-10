#include <stdlib.h>
// The real redirection page against a byte-addressed filesystem and injected
// failures. The mock rename refuses occupied destinations like FatFs.
#define main TerminalBaseMain
#define TERMINAL_STORAGE_TEST
#define TERMINAL_REDIRECT_TEST
#include "test_terminal.c"
#undef main

typedef struct { char name[128]; unsigned char bytes[2048]; unsigned int size; } RedirectDisk;
static RedirectDisk disk[16];
static int open_handles, open_disk[4], directory_cursor;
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
// Several handles may be open at once (the shell page reads one file into
// another); each keeps its disk index and position in its opaque bytes.
unsigned char ModStream(unsigned char op,void* request) {
  static unsigned char scratch[512];
  if(op==STREAM_SCRATCH){*(ModuleStream**)request=(ModuleStream*)scratch;return 0;}
  ModuleStream* io=request;
  unsigned int* at=(unsigned int*)(io->handle+2);
  if(op==redirect_fail_op){if(op==STREAM_CLOSE)--open_handles;return 1;}
  if(op<=STREAM_REPLACE_OPEN) {
    ++stream_opens;
    if(op!=STREAM_READ_OPEN)++write_opens;
    int n=Lookup(io->data);
    if(n<0 && alias_name && !strcmp(io->data,alias_name))n=alias_disk;
    if(n<0 && op==STREAM_READ_OPEN) return 4;
    if(n<0) n=Make(io->data,"");
    for(int h=0;h<open_handles;++h) assert(open_disk[h]!=n); // FatFs refuses a file open twice
    open_disk[open_handles++]=n;io->handle[0]=n;*at=0;
    if(op==STREAM_REPLACE_OPEN) disk[n].size=0;
    return 0;
  }
  assert(open_handles>0);
  int n=io->handle[0];
  if(op==STREAM_CLOSE){
    int h=0;while(open_disk[h]!=n)++h;open_disk[h]=open_disk[--open_handles];return 0;
  }
  if(op==STREAM_SEEK){*at=io->position;return 0;}
  if(op==STREAM_READ){
    unsigned k=*at<disk[n].size?disk[n].size-*at:0;if(k>io->count)k=io->count;
    memcpy((char*)io->data,disk[n].bytes+*at,k);*at+=k;io->done=k;return 0;
  }
  assert(op==STREAM_WRITE);
  unsigned k=redirect_short?io->count/2:io->count;
  assert(disk[n].size+k<=sizeof(disk[0].bytes));
  memcpy(disk[n].bytes+disk[n].size,io->data,k);
  disk[n].size+=k;io->done=k;return 0;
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
  open_handles=0;redirect_fail_op=255;redirect_short=0;stream_opens=write_opens=host_steps=fail_steps=0;alias_name=0;
  Make("/project.gbp","manifest");Save(0);
}
static void ParseRedirect(const char* command) {
  Copy(lines.input.text,command);lines.input.length=strlen(command);Save(0);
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
  assert(!open_handles);
}
static void Chunk(unsigned int count) {
  ModuleCommandOutput* o=&request.output;
  o->block[0]=SORT_META&255;o->block[1]=SORT_META>>8;
  o->offset[0]=0;o->offset[1]=1;o->count[0]=count;o->count[1]=count>>8;
  o->channel=COMMAND_STDERR;o->flags=COMMAND_OUTPUT_END;
  Window(SORT_META);for(unsigned i=0;i<count && i<256;++i)WINDOW[256+i]='a'+i%26;
  TerminalRedirectOutput(&request);
}
// A builtin as TERMCMD hands it over (TERMINAL_BUILD), then the host's renames.
static unsigned char Shell(const char* command) {
  request.command=TERMINAL_BUILD;
  ParseRedirect(command);
  Save(1);Copy(lines.history,lines.input.text);state.histories=1;Save(0);
  unsigned char action=ToolMain(&request);
  for(unsigned n=0;action;++n){assert(n<6);assert(action==TERMINAL_COMMAND_FILE);action=Host();}
  assert(!open_handles);Save(1);
  if(getenv("SHELL_DEBUG")){fprintf(stderr,"%s -> %u stage %u err %u\n",command,state.last_status,redirect.stage,redirect.error);for(unsigned long r=0;r<state.total&&r<16;++r)fprintf(stderr,"  [%s]\n",Slot(r));}
  return state.last_status;
}
// A typed line as the host runs it: the history page, TERMCMD, TERMTOOL for
// what TERMCMD hands over, again while TERMINAL continues it (a sequence or a
// script). stop: the step after which a command reports a cancel (0: none).
// ModStat(MODULE_STAT_STOP) is TERMINAL's check before each later step.
static unsigned long Typed(const char* text, unsigned stop) {
  unsigned long rows=state.total;
  browser.terminal=TERMINAL_COMMANDS_HOST;
  FieldSet(&lines.input,text,strlen(text));state.options=0;Save(0);
  for(unsigned step=1;;++step){
    assert(step<40);
    request.command=TERMINAL_EXECUTE;ToolMain(&request);
    unsigned char action=CommandMain(&request);Save(1);
    if(action==TERMINAL_BUILD){
      request.command=TERMINAL_BUILD;action=ToolMain(&request);
      for(unsigned n=0;action;++n){assert(n<6);assert(action==TERMINAL_COMMAND_FILE);action=Host();}
      Save(1);
    }
    else assert(!action);
    if(step==stop){state.last_status=COMMAND_CANCELLED;Save(0);}
    if(!lines.sequence[0])break;
    if(ModStat(MODULE_STAT_STOP)){state.last_status=COMMAND_STOPPED;Save(0);} // TERMINAL's check before going on
  }
  assert(!open_handles);
  if(getenv("SHELL_DEBUG")){fprintf(stderr,"%s -> %u\n",text,state.last_status);for(unsigned long r=rows;r<state.total;++r)fprintf(stderr,"  [%s]\n",Slot(r&(LINES-1)));}
  return state.total-rows;
}
static void TestScripts(void) {
  // Lines run as typed (echoed), past blank and # lines, CRLF and a last line
  // without its newline; the rest of the typed line runs after the script.
  Reset();Make("/s.sh","pwd\n# a comment\n\n  \t\nls > l\r\n  pwd && nosuch || pwd\npwd");
  assert(Typed("source s.sh ; pwd",0)==11);
  assert(!strcmp(Back(11),">source s.sh ; pwd") && !strcmp(Back(10),">pwd") && !strcmp(Back(9),"/") && !strcmp(Back(8),">ls > l"));
  assert(!strcmp(Back(7),">  pwd && nosuch || pwd") && !strcmp(Back(6),"/") && !strcmp(Back(4),"/") && !strcmp(Back(3),">pwd") && !strcmp(Back(1),"/"));
  assert(!state.last_status && !lines.sequence[0] && !ScriptRunning());
  Contents("/l","project.gbp\ns.sh\nGBCSYS/HISTORY.DAT\n"); // the typed line's history
  // A script's result is its last command's; && and || after it see that.
  Reset();Make("/f.sh","pwd\ncd missing\n");
  assert(Typed("source f.sh && pwd",0)==5 && state.last_status==COMMAND_FAILURE && !ScriptRunning());
  assert(Typed("source f.sh || pwd",0)==6 && !strcmp(Back(1),"/") && !state.last_status);
  Make("/e.sh","");assert(Typed("source e.sh",0)==1 && !state.last_status && !ScriptRunning());
  // Refusals: a missing file, a directory-less root, a redirection, nesting.
  Reset();assert(Typed("source nope.sh && pwd",0)==2 && state.last_status==COMMAND_FAILURE);
  assert(Typed("source",0)==2 && state.last_status==COMMAND_USAGE);
  assert(Typed("source /",0)==2 && state.last_status==COMMAND_FAILURE);
  Make("/s.sh","pwd\n");assert(Typed("source s.sh > x",0)==2 && state.last_status==COMMAND_USAGE && Lookup("/x")<0);
  Make("/n.sh","source n.sh && pwd\n");
  assert(Typed("source n.sh",0)==3 && state.last_status==COMMAND_USAGE && !ScriptRunning());
  // A stale record (a session that ended inside a script) doesn't refuse source.
  Window(FIND_BLOCK);WINDOW[SCRIPT_OFFSET]=1;assert(Typed("source s.sh",0)==3 && !state.last_status);
  // A line over TERMINAL_LINE characters stops the script with its number (ModString
  // is empty here); a comment may be longer than a chunk. Then the typed line goes on.
  { static char script[64 + 4 * TERMINAL_LINE] = "pwd\n#";
    memset(script+strlen(script),'-',2*TERMINAL_LINE);strcat(script,"\ncat ");
    memset(script+strlen(script),'0',TERMINAL_LINE-3);strcat(script,"\npwd\n");
    Reset();Make("/l.sh",script); }
  assert(Typed("source l.sh ; pwd",0)==5 && !strcmp(Back(2),"3") && !strcmp(Back(1),"/") && !state.last_status && !ScriptRunning());
  assert(Typed("source l.sh && pwd",0)==4 && state.last_status==COMMAND_USAGE);
  // An empty command ends a script like a long line.
  Make("/x.sh","pwd &&\npwd\n");assert(Typed("source x.sh",0)==3 && state.last_status==COMMAND_USAGE && !ScriptRunning());
  // A cancelled command ends the script and the line.
  Make("/c.sh","pwd\npwd\n");
  assert(Typed("source c.sh ; pwd",2)==3 && state.last_status==COMMAND_CANCELLED && !ScriptRunning() && !lines.sequence[0]);
  // A stop request (held B, Escape, Ctrl+C) before a later command ends the line
  // with "Stopped" (empty here); a single command never polls.
  Reset();stop_polls=0;stop_poll=1;assert(Typed("pwd",0)==2 && !stop_polls && !state.last_status);
  stop_poll=2;assert(Typed("pwd ; pwd ; pwd",0)==4 && !strcmp(Back(2),"/") && !*Back(1));
  assert(state.last_status==COMMAND_CANCELLED && stop_polls==2 && !lines.sequence[0]);
  Make("/c.sh","pwd\npwd\n");stop_polls=0;assert(Typed("source c.sh ; pwd",0)==4 && !strcmp(Back(2),"/") && !*Back(1));
  assert(state.last_status==COMMAND_CANCELLED && stop_polls==2 && !ScriptRunning() && !lines.sequence[0]);
  stop_poll=0;
  // echo: words unquoted, one space between; any number of them; redirected or not.
  Reset();assert(!Shell("echo hello   world > out"));Contents("/out","hello world\n");
  Reset();assert(!Shell("echo 'a  b' \"c\" d\\ e '' f >> out"));Contents("/out","a  b c d e  f\n");
  Reset();assert(!Shell("echo > out"));Contents("/out","\n");
  Reset();assert(!Shell("echo a b c d e f g h > out"));Contents("/out","a b c d e f g h\n");
  Reset();assert(Typed("echo hi there ",0)==2 && !strcmp(Back(1),"hi there") && !state.last_status);
  // $?: the previous command's result, outside single quotes and escapes; the
  // prompt line and history keep it as typed.
  Reset();assert(Typed("cd missing ; echo $? \"[$?]\" '$?' \\$?",0)==4 && !strcmp(Back(1),"1 [1] $? $?"));
  assert(!strncmp(Back(4),">cd missing ; echo $? ",21)); // as typed (it wraps)
  state.last_status=COMMAND_UNAVAILABLE;Save(0);
  assert(Typed("echo $?",0)==2 && !strcmp(Back(2),">echo $?") && !strcmp(Back(1),"127"));
  assert(Typed("echo $? > s",0)==1 && !strcmp(Back(1),">echo $? > s"));Contents("/s","0\n");
  assert(Typed("echo $x",0)==2 && state.last_status==COMMAND_USAGE); // other $ stay errors
  // A line the number would lengthen past TERMINAL_LINE keeps its $?: a syntax error.
  { char typed[TERMINAL_LINE + 1] = "echo "; int k = (TERMINAL_LINE - 5) / 2; // "127" for each "$?"
    while (k--) strcat(typed, "$?");
    state.last_status=COMMAND_UNAVAILABLE;Save(0);
    assert(Typed(typed,0)>2 && !*Back(1) && state.last_status==COMMAND_USAGE); } // the echo wraps; the error (empty here)
  // Scripts see each command's own result.
  Reset();Make("/r.sh","cd missing\necho $? > code\n");assert(Typed("source r.sh",0)==4);Contents("/code","1\n");
  puts("Terminal echo and $?: words, quoting, redirection, results, literals and limits passed");
  puts("Terminal scripts: lines, comments, CRLF, results, the line's rest, refusals, nesting, long lines and cancellation passed");
}
#ifndef TERMINAL_ASM_TEST
int main(void) {
  const char* valid[]={"build > out"," build 1>>'out file'","build 2> out","build 2>>out","build > \"out file\"","build > out\\ file","cat > out","ls>out"};
  for(unsigned i=0;i<sizeof(valid)/sizeof(*valid);++i){Reset();ParseRedirect(valid[i]);assert(redirect.mode);assert(!write_opens);assert(!strcmp(lines.history,valid[i]));assert(state.options==128);}
  const char* invalid[]={"build >","build > ''","build > out extra","build > out > other","build > 'out","build > out\\","build > out | cat","build > out;pwd","build 'a>b'","build a\\>b","pwd",""};
  for(unsigned i=0;i<sizeof(invalid)/sizeof(*invalid);++i){Reset();ParseRedirect(invalid[i]);assert(!redirect.mode);assert(!strcmp(lines.input.text,invalid[i]));assert(!write_opens);}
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
  Reset();ParseRedirect("ccx main.c > out");assert(redirect.mode); // the shell page refuses it
  Reset();request.invocation.id=COMMAND_ASM;ParseRedirect("asm main.asm > out");assert(!TerminalRedirectStart(&request,"/main.asm","/~t0007.tmp"));assert(!write_opens);
  Reset();request.invocation.id=COMMAND_ASM;ParseRedirect("asm main.asm 2> out");assert(TerminalRedirectStart(&request,"/main.asm","/main.gb"));Chunk(12);assert(!request.error);Finish("asm: failed\n");assert(disk[Lookup("/out")].size==24);
  Reset();Start("build > out");Finish("");ParseRedirect("pwd");assert(!redirect.mode);
  // Builtins: raw bytes, replacement and append, errors on either stream.
  Reset();Make("/a.txt","hello\r\nworld\tx\n");assert(!Shell("cat a.txt > out"));Contents("/out","hello\r\nworld\tx\n");assert(Lookup("/~t0001.tmp")<0);
  Reset();Make("/a.txt","new");Make("/out","old;");assert(!Shell("more a.txt >> out"));Contents("/out","old;new");
  Reset();Make("/a.txt","1\n2\r\n3\r4\n5\n6\n7\n8\n9\n10\r\n11\n12\n");assert(!Shell("head a.txt > out"));Contents("/out","1\n2\r\n3\r4\n5\n6\n7\n8\n9\n10\r\n");
  Reset();Make("/a.txt","hello");assert(!Shell("hexdump a.txt > out"));Contents("/out","00000000  68 65 6C 6C  hell\n00000004  6F           o\n");
  Reset();Make("/a.txt","hello");unsigned long rows=state.total;assert(!Shell("cat a.txt 2> err"));Contents("/err","");assert(state.total==rows+2 && !strcmp(Slot(rows+1),"hello")); // echo, then the text
  Reset();assert(Shell("cat missing > out")==COMMAND_FAILURE);Contents("/out","");
  Reset();assert(Shell("cat missing 2>> err")==COMMAND_FAILURE);Contents("/err","\n"); // ModString is empty here
  Reset();Make("/a.txt","x");assert(Shell("cat a.txt > a.txt")==COMMAND_USAGE);Contents("/a.txt","x");
  Reset();Make("/b.txt","xy");assert(!Shell("ls > list"));Contents("/list","project.gbp\nb.txt\n");
  Reset();Make("/b.txt","xy");assert(!Shell("ls -l >> list"));Contents("/list","- 8 project.gbp\n- 2 b.txt\n- 0 list\n");
  Reset();assert(!Shell("pwd 1> p"));Contents("/p","/\n");
  Reset();Make("/b.txt","xy");assert(!Shell("stat b.txt > s"));Contents("/s","\n2\n");
  Reset();assert(!Shell("history > h"));Contents("/h","");
  Reset();assert(Shell("cd > x")==COMMAND_USAGE && Lookup("/x")<0 && !write_opens);
  Reset();assert(Shell("ccx > x")==COMMAND_UNAVAILABLE && Lookup("/x")<0);
  Reset();assert(Shell("cat > x")==COMMAND_USAGE && Lookup("/x")<0);
  Reset();assert(Shell("pwd extra > x")==COMMAND_USAGE && Lookup("/x")<0);
  Reset();Make("/a.txt","hello");Make("/out","old");redirect_short=1;assert(Shell("cat a.txt > out")==COMMAND_IO);redirect_short=0;Contents("/out","old");assert(Lookup("/~t0001.tmp")<0);
  Reset();rows=state.total;assert(!Shell("help"));assert(state.total==rows+15); // TERMCMD echoed it
  TestScripts();
  puts("Terminal builtins: cat/more/head/hexdump/ls/stat/pwd/history redirection, append, aliases, refusals and write failures passed");
  puts("Terminal redirection: syntax, chunks, append, replacement, I/O failures, rollback and recovery passed");
}
#endif
