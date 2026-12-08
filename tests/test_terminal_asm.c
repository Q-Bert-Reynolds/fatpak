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
  Copy(state.input.text,text);state.input.length=strlen(text);Save(0);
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
  assert(request.invocation.argc==4);assert(!strcmp(state.history[0]+request.invocation.argv[2],"-o"));
  Linked();assert(Step(0,0)==TERMINAL_BUILD);assert(Lookup("/out file.gb")>=0);Clipboard();
  AsmReset();Make("/main.gb","old");assert(Begin("asm main.asm")==TERMINAL_BUILD);assert(request.invocation.status==COMMAND_USAGE && !source_loads);Contents("/main.gb","old");Clipboard();
  AsmReset();assert(Begin("asm")==TERMINAL_BUILD);assert(request.invocation.status==COMMAND_USAGE && !source_loads);Clipboard();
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
  puts("Standalone asm: parsed arguments, saved-source context, ROM bytes, no overwrite, failures, cancellation and clipboard passed");
}
