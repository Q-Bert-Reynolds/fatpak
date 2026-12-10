// Standalone ASM adapter against the real command pages and byte-addressed I/O.
// ASM/LINK themselves run in the emulator fixture; here their yields are mocked.
#define TERMINAL_ASM_TEST
#include "test_terminal_redirect.c"
static char file_clipboard[193], saved_clipboard[193];
static unsigned char source_loads;
unsigned char ModLoad(const char* name, ModuleLoad* load) {
  ++source_loads;
  assert(load->block==ASM_COMMAND_SOURCE && load->blocks==128);
  int n=Lookup(name);
  if(n<0)return 1;
  load->size=disk[n].size;return load->size>65535?2:0;
}
static void AsmReset(void) {
  Reset();source_loads=0;
  browser.clipboard=file_clipboard;browser.terminal=TERMINAL_COMMANDS_HOST;
  for(unsigned i=0;i<sizeof(file_clipboard);++i)saved_clipboard[i]=file_clipboard[i]='a'+i%26;
  file_clipboard[192]=saved_clipboard[192]=0;
  for(unsigned i=0;i<512;++i)memory[6][i]=i*37;
  Make("/main.asm","source");
}
static unsigned char Begin(const char* text) {
  assert(strlen(text)<=FIELD_MAX);
  Copy(lines.input.text,text);lines.input.length=strlen(text);Save(0);
  request.command=TERMINAL_EXECUTE;
  TerminalRedirectParse(&request);TerminalAsmParse(&request);
  assert(CommandMain(&request)==TERMINAL_BUILD);
  request.command=TERMINAL_BUILD;
  return ToolMain(&request);
}
static void Clipboard(void){assert(!memcmp(file_clipboard,saved_clipboard,sizeof(file_clipboard)));}
static unsigned char Step(unsigned char error,unsigned char code) {
  request.error=error;request.invocation.continuation[1]=code;
  return ToolMain(&request);
}
static void Ready(void) {
  assert(Begin("asm main.asm")==TERMINAL_COMMAND_FILE);
  assert(request.invocation.phase==COMMAND_SERVICE && request.invocation.id==COMMAND_ASM);
  assert(request.invocation.continuation[0]==4 && request.invocation.continuation[1]==1);
  AsmContext* context=(AsmContext*)file_clipboard;
  assert(context->kind==(ASM_TEXT|ASM_DOC) && context->text_block==ASM_COMMAND_SOURCE && context->text_length==6);
  assert(!strcmp(context->name,"main.asm") && !browser.path[0]);
}
static void Linked(void) {
  assert(Step(0,0)==TERMINAL_COMMAND_FILE);
  assert(request.invocation.continuation[1]==0);
  ((AsmContext*)file_clipboard)->blocks=1;
}
int main(void) {
  AsmReset();Ready();Linked();assert(Step(0,0)==TERMINAL_BUILD);Clipboard();
  int n=Lookup("/main.gb");assert(n>=0 && disk[n].size==512 && !memcmp(disk[n].bytes,memory[6],512));
  assert(request.invocation.status==COMMAND_SUCCESS && request.invocation.phase==COMMAND_DONE && source_loads==1);
  request.command=TERMINAL_BUILD_RESULT;assert(!ToolMain(&request));Save(1);assert(!state.last_status);
  AsmReset();Make("/main name.asm","source");assert(Begin("asm 'main name.asm' -o 'out file.gb'")==TERMINAL_COMMAND_FILE);
  assert(request.invocation.argc==4);assert(!strcmp(lines.history+request.invocation.argv[2],"-o"));
  Linked();assert(Step(0,0)==TERMINAL_BUILD);assert(Lookup("/out file.gb")>=0);Clipboard();
  AsmReset();Make("/main.gb","old");assert(Begin("asm main.asm")==TERMINAL_BUILD);assert(request.invocation.status==COMMAND_USAGE && !source_loads);Contents("/main.gb","old");Clipboard();
  AsmReset();assert(Begin("asm")==TERMINAL_BUILD);assert(request.invocation.status==COMMAND_USAGE && !source_loads);Clipboard();
  { // words past the asm block's room (A_WORDS to A_INV): usage, and nothing written past it
    char typed[TERMINAL_LINE+1]="asm ";memset(typed+4,'a',TERMINAL_LINE-8);strcpy(typed+TERMINAL_LINE-4,".asm");
    AsmReset();Window(ASM_COMMAND_BLOCK);WINDOW[A_INV+2]=0x5A;
    assert(Begin(typed)==TERMINAL_BUILD);assert(request.invocation.status==COMMAND_USAGE && !source_loads);
    Window(ASM_COMMAND_BLOCK);assert(WINDOW[A_INV+2]==0x5A); }
  AsmReset();assert(Begin("asm -o main.gb")==TERMINAL_BUILD);assert(request.invocation.status==COMMAND_USAGE && !source_loads);
  AsmReset();assert(Begin("asm main.asm -x out.gb")==TERMINAL_BUILD);assert(request.invocation.status==COMMAND_USAGE && !source_loads);
  AsmReset();Make("/bad.c","source");assert(Begin("asm bad.c")==TERMINAL_BUILD);assert(request.invocation.status==COMMAND_USAGE && !source_loads);
  AsmReset();int big=Make("/large.asm","");disk[big].size=65536;assert(Begin("asm large.asm")==TERMINAL_BUILD);assert(request.invocation.status==COMMAND_USAGE && !source_loads);
  AsmReset();Ready();assert(Step(32,0)==TERMINAL_BUILD);assert(request.invocation.status==COMMAND_CANCELLED && request.invocation.cancel && Lookup("/main.gb")<0);Clipboard();
  AsmReset();Ready();assert(Step(4,0)==TERMINAL_BUILD);assert(request.invocation.status==COMMAND_UNAVAILABLE && request.invocation.loader_error==4);Clipboard();
  AsmReset();Ready();assert(Step(0xFE,0)==TERMINAL_BUILD);assert(request.invocation.status==COMMAND_USAGE);Clipboard();
  AsmReset();Ready();((AsmContext*)file_clipboard)->line=7;assert(Step(0,ASM_ERR_SYNTAX)==TERMINAL_BUILD);
  assert(request.invocation.status==COMMAND_FAILURE && request.output.count[0] && request.output.channel==COMMAND_STDERR);Clipboard();
  Window(SORT_META);assert(!memcmp(WINDOW+256,"main.asm\nLine 7\n",16));
  AsmReset();Ready();Linked();redirect_short=1;assert(Step(0,0)==TERMINAL_COMMAND_FILE);Clipboard();
  assert(request.invocation.status==COMMAND_IO && request.invocation.io_error && request.invocation.continuation[0]==3);
  n=Lookup("/main.gb");assert(n>=0 && disk[n].size==64);disk[n].name[0]=0;
  assert(Step(0,0)==TERMINAL_BUILD && Lookup("/main.gb")<0);
  AsmReset();Ready();Linked();redirect_fail_op=STREAM_CLOSE;assert(Step(0,0)==TERMINAL_COMMAND_FILE);Clipboard();redirect_fail_op=255;
  assert(request.invocation.status==COMMAND_IO);assert(Step(1,0)==TERMINAL_BUILD);assert(Lookup("/main.gb")>=0); // failed cleanup retains recovery bytes
  AsmReset();Ready();unsigned char phase=AsmGet(A_STAGE);request.invocation.version=99;assert(!Step(0,0));assert(AsmGet(A_STAGE)==phase && Lookup("/main.gb")<0);
  // cc: CCA.MOD reads the unit (no source load); each pass names the next; CCC.MOD hands ASM.MOD the text
  AsmReset();Make("/main.c","int main(void){return 0;}");
  assert(Begin("cc main.c")==TERMINAL_COMMAND_FILE);
  assert(request.invocation.id==COMMAND_CC && request.invocation.continuation[0]==4 && request.invocation.continuation[1]==3 && !source_loads);
  CcContext* unit=(CcContext*)file_clipboard;
  assert(unit->next==MODULE_CCA && !strcmp(unit->path,MODULE_CCA_PATH) && !strcmp(unit->name,"main.c") && unit->source==unit->name);
  assert(!(((AsmContext*)file_clipboard)->kind & ASM_COMPILE) && !browser.path[0]);
  unit->next=MODULE_CCB;assert(Step(0,0)==TERMINAL_COMMAND_FILE && request.invocation.continuation[1]==3);
  unit->next=MODULE_CCC;assert(Step(0,0)==TERMINAL_COMMAND_FILE && request.invocation.continuation[1]==3);
  ((AsmContext*)file_clipboard)->length=0;((AsmContext*)file_clipboard)->kind=ASM_DOC|ASM_TEXT;
  assert(Step(0,0)==TERMINAL_COMMAND_FILE && request.invocation.continuation[1]==1);
  assert(!strcmp(((AsmContext*)file_clipboard)->name,"main.c"));
  Linked();assert(Step(0,0)==TERMINAL_BUILD);Clipboard();
  n=Lookup("/main.gb");assert(n>=0 && disk[n].size==512 && !memcmp(disk[n].bytes,memory[6],512));
  assert(request.invocation.status==COMMAND_SUCCESS);
  request.command=TERMINAL_BUILD_RESULT;assert(!ToolMain(&request));Save(1);assert(!state.last_status);
  // cc -S: CCC.MOD's assembly, its exact length, beside the source by default
  AsmReset();Make("/game.c","int x;");for(unsigned i=0;i<512;++i)memory[7][i]=i*11;
  assert(Begin("cc -S game.c")==TERMINAL_COMMAND_FILE);
  assert(!browser.path[0] && !strcmp(((CcContext*)file_clipboard)->name,"game.c"));
  ((AsmContext*)file_clipboard)->length=0;((AsmContext*)file_clipboard)->text_length=300;
  assert(Step(0,0)==TERMINAL_BUILD);Clipboard();
  n=Lookup("/game.asm");assert(n>=0 && disk[n].size==300 && !memcmp(disk[n].bytes,memory[7],300));
  assert(request.invocation.status==COMMAND_SUCCESS && Lookup("/game.gb")<0);
  AsmReset();Make("/main.c","x");assert(Begin("cc -S main.c -o 'out file.s'")==TERMINAL_COMMAND_FILE);
  assert(request.invocation.argc==5);
  ((AsmContext*)file_clipboard)->length=0;((AsmContext*)file_clipboard)->text_length=128;
  assert(Step(0,0)==TERMINAL_BUILD);n=Lookup("/out file.s");assert(n>=0 && disk[n].size==128);
  // a compile error: CcState's file, line, code and name to stderr; nothing written
  AsmReset();Make("/main.c","x");assert(Begin("cc main.c")==TERMINAL_COMMAND_FILE);
  memset(memory[6],0,512);memory[6][offsetof(CcState,err_line)]=3;strcpy((char*)memory[6]+offsetof(CcState,err_extra),"foo");
  assert(Step(0,5)==TERMINAL_BUILD);Clipboard();
  assert(request.invocation.status==COMMAND_FAILURE && request.output.channel==COMMAND_STDERR);
  Window(SORT_META);assert(!memcmp(WINDOW+256,"main.c\nLine 3\n5\nfoo\n",20) && request.output.count[0]==20);
  assert(Lookup("/main.gb")<0);
  AsmReset();Make("/main.c","x");assert(Begin("cc main.c")==TERMINAL_COMMAND_FILE);
  memset(memory[6],0,512);memory[6][offsetof(CcState,err_file)]=1;memory[6][offsetof(CcState,err_line)]=9;strcpy((char*)memory[8]+64,"inc/a.h");
  assert(Step(0,7)==TERMINAL_BUILD);Window(SORT_META);assert(!memcmp(WINDOW+256,"inc/a.h\nLine 9\n7\n",17));
  // a pass that names itself or an earlier one is refused, as the host refuses other IDs
  AsmReset();Make("/main.c","x");assert(Begin("cc main.c")==TERMINAL_COMMAND_FILE);
  unit=(CcContext*)file_clipboard;unit->next=MODULE_CCA;assert(Step(0,0)==TERMINAL_BUILD);
  assert(request.invocation.status==COMMAND_UNAVAILABLE && request.invocation.loader_error==19);Clipboard();
  AsmReset();Make("/main.c","x");assert(Begin("cc main.c")==TERMINAL_COMMAND_FILE);assert(Step(32,0)==TERMINAL_BUILD);
  assert(request.invocation.status==COMMAND_CANCELLED && Lookup("/main.gb")<0);Clipboard();
  // usage: the right word, source and output
  AsmReset();assert(Begin("cc")==TERMINAL_BUILD && request.invocation.id==COMMAND_CC && request.invocation.status==COMMAND_USAGE);Clipboard();
  AsmReset();assert(Begin("cc -S")==TERMINAL_BUILD && request.invocation.status==COMMAND_USAGE);
  AsmReset();assert(Begin("cc main.asm")==TERMINAL_BUILD && request.invocation.status==COMMAND_USAGE);
  AsmReset();assert(Begin("asm -S main.asm")==TERMINAL_BUILD && request.invocation.status==COMMAND_USAGE);
  AsmReset();Make("/main.c","x");Make("/main.gb","old");assert(Begin("cc main.c")==TERMINAL_BUILD && request.invocation.status==COMMAND_USAGE);Contents("/main.gb","old");
  AsmReset();Make("/main.c","x");assert(Begin("cc main.c -o")==TERMINAL_BUILD && request.invocation.status==COMMAND_USAGE);
  puts("Standalone cc: pass chain, ROM and -S output, compile errors, pass order, cancellation and usage passed");
  puts("Standalone asm: parsed arguments, saved-source context, ROM bytes, no overwrite, failures, cancellation and clipboard passed");
}
