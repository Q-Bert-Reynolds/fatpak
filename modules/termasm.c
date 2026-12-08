// Standalone saved-source adapter. The host runs approved ASM/LINK phases only
// after this page yields. Context/clipboard live in WRAM0, other state in PSRAM.
#ifndef HOST_TEST
#define Copy asm_Copy
#define Equal asm_Equal
#define Length asm_Length
#define Slot asm_Slot
#define Transfer asm_Transfer
#define OpenStream asm_OpenStream
#define SeekStream asm_SeekStream
#define Flush asm_Flush
#define Save asm_Save
#define Segment asm_Segment
#define Print asm_Print
#define state asm_state
#define c asm_c
#define path asm_path
#define line asm_line
#define piece asm_piece
#define rows asm_rows
#define visible asm_visible
#define offset asm_offset
#define stream_buffer asm_stream_buffer
#define Resolve asm_Resolve
#define PathFold asm_PathFold
#define Spelled asm_Spelled
#define spelling_error asm_spelling_error
#define CommandValid asm_CommandValid
#endif
#include "lib/terminal_console.h"
#include "lib/terminal_path.h"
#ifndef HOST_TEST
static unsigned char spelling_error;
#endif
#include "lib/terminal_spelling.h"
#include "lib/command_validate.h"
#include "assembler/asm.h"
#include <stddef.h>

// Shared viewer scratch, below the assembler image and outside its source at
// $0200-$027f. No viewer runs concurrently with a foreground terminal command.
#define ASM_COMMAND_BLOCK 0x03FF
#define ASM_COMMAND_SOURCE 0x0200
#define A_VALID 0
#define A_STAGE 1
#define A_BACKUP 2
#define A_SOURCE 8
#define A_ARGOUT 49
#define A_PATH 90
#define A_OUTPUT 218
#define A_ARGC 346
#define A_BYTES 347
#define A_WORDS 348
#define A_INV 390
static char asm_source[PATH_SIZE], asm_tokens[FIELD_MAX + 1];
extern unsigned char TerminalRedirectStart(TerminalCommandContext*, const char*, const char*);
extern unsigned char TerminalRedirectFinish(TerminalCommandContext*, const char*);

static unsigned char AsmGet(unsigned int at) { Window(ASM_COMMAND_BLOCK); return WINDOW[at]; }
static void AsmSet(unsigned int at, unsigned char n) { Window(ASM_COMMAND_BLOCK); WINDOW[at] = n; }
static void AsmText(unsigned int at, char* text, unsigned char load) {
  unsigned char i;
  Window(ASM_COMMAND_BLOCK);
  for (i = 0; i < PATH_SIZE; ++i) {
    if (load) text[i] = WINDOW[at + i]; else WINDOW[at + i] = text[i];
    if (!text[i]) return;
  }
  if (load) text[PATH_SIZE - 1] = 0;
}
// Decode only this command's bounded words, with the ordinary shell's quoting
// and escape rules. Leave rejected input for TERMCMD's normal syntax reporting.
unsigned char TerminalAsmParse(TerminalCommandContext* request) {
  char* args[4];
  const char* s;
  char* d;
  unsigned char n = 0, active = 0, quote = 0, ch, i, bytes;
  c = request->browser; Save(1);
  AsmSet(A_VALID, 0);
  s = state.input.text; d = asm_tokens;
  while ((ch = *s++)) {
    if (!quote && (ch == ' ' || ch == '\t')) { if (active) { *d++ = 0; active = 0; } continue; }
    if (!active) { if (n == 4) return 0; args[n++] = d; active = 1; }
    if (ch == '\\' && quote != '\'') { if (!(ch = *s++)) return 0; }
    else if (ch == '\'' || ch == '"') {
      if (!quote) { quote = ch; continue; }
      if (quote == ch) { quote = 0; continue; }
    }
    else if (!quote && (ch == ';' || ch == '|' || ch == '&' || ch == '<' || ch == '>' || ch == '$')) return 0;
    *d++ = ch;
  }
  *d = 0;
  if (!n || !Equal(args[0], "asm")) return 0;
  if (quote) goto normalized;
  if ((n != 2 && n != 4) || !*args[1] || args[1][0] == '-' ||
      (n == 4 && (!Equal(args[2], "-o") || !*args[3]))) goto normalized;
  bytes = d - asm_tokens + (active ? 1 : 0);
  AsmText(A_SOURCE, args[1], 0);
  if (n == 4) AsmText(A_ARGOUT, args[3], 0);
  else {
    Copy(path, args[1]); i = Length(path);
    if (i < 4) goto normalized;
    Copy(path + i - 4, ".gb");
    AsmText(A_ARGOUT, path, 0);
  }
  Window(ASM_COMMAND_BLOCK);
  for (i = 0; i < bytes; ++i) WINDOW[A_WORDS + i] = asm_tokens[i];
  WINDOW[A_ARGC] = n; WINDOW[A_BYTES] = bytes; WINDOW[A_VALID] = 1;
normalized:
  if (!(state.options & 128)) { Copy(Copy(line, ">"), state.input.text); Print(line); }
  state.options = 128;
  Copy(state.input.text, "asm");
  state.input.length = state.input.caret = state.input.anchor = 3; state.input.left = 0;
  Save(0);
  return 0;
}
static void AsmInit(TerminalCommandContext* request) {
  unsigned char i, n = 0;
  ModuleCommand* cmd = &request->invocation;
  for (i = offsetof(TerminalCommandContext, invocation); i < sizeof(*request); ++i) ((unsigned char*)request)[i] = 0;
  cmd->version = COMMAND_VERSION; cmd->size = COMMAND_SIZE; cmd->id = COMMAND_ASM;
  cmd->phase = COMMAND_SERVICE; cmd->output = cmd->diagnostic = COMMAND_CONSOLE;
  cmd->capabilities = COMMAND_MUTATING | COMMAND_INTERACTIVE | COMMAND_RESUMABLE;
  cmd->argc = AsmGet(A_VALID) ? AsmGet(A_ARGC) : 1;
  cmd->arena_bytes = AsmGet(A_VALID) ? AsmGet(A_BYTES) : 4;
  if (cmd->argc == 1) Copy(state.history[0], "asm");
  else { Window(ASM_COMMAND_BLOCK); for (i = 0; i < cmd->arena_bytes; ++i) state.history[0][i] = WINDOW[A_WORDS + i]; }
  for (i = 0; i < cmd->argc; ++i) { cmd->argv[i] = n; while (state.history[0][n++]); }
  cmd->arena_block[0] = cmd->cwd_block[0] = TERMINAL_BLOCK & 255;
  cmd->arena_block[1] = cmd->cwd_block[1] = TERMINAL_BLOCK >> 8;
  cmd->arena_offset[0] = offsetof(TerminalState, history) & 255;
  cmd->arena_offset[1] = offsetof(TerminalState, history) >> 8;
  ++state.invocation;
  cmd->invocation[0] = state.invocation; cmd->invocation[1] = state.invocation >> 8;
  AsmSet(A_INV, cmd->invocation[0]); AsmSet(A_INV + 1, cmd->invocation[1]);
  AsmSet(A_BACKUP, 0);
}
static unsigned char AsmDone(TerminalCommandContext* request) {
  request->invocation.phase = COMMAND_DONE;
  state.last_status = request->invocation.status;
  AsmSet(A_STAGE, 4);
  Save(0);
  // Reuse the host's completed-command chunk/result drain. TerminalBuild
  // rejects this non-build ID without executing any project pipeline.
  return TERMINAL_BUILD;
}
static unsigned char AsmMissing(TerminalCommandContext* request, const char* name) {
  unsigned char error = OpenStream(name, STREAM_READ_OPEN);
  if (!error) {
    error = ModStream(STREAM_CLOSE, &stream);
    if (!error) return 0;
  }
  if (error != 4) { request->invocation.status = COMMAND_IO; request->invocation.io_error = error; }
  return error == 4;
}
static void AsmClipboard(unsigned char restore) {
  unsigned char i;
  Window(SORT_META);
  for (i = 0; i < PATH_SIZE + FS_NAME_SIZE; ++i)
    if (restore) c->clipboard[i] = WINDOW[256 + i]; else WINDOW[256 + i] = c->clipboard[i];
  AsmSet(A_BACKUP, !restore);
}
static unsigned char AsmPhase(TerminalCommandContext* request, unsigned char stage, unsigned char which) {
  AsmSet(A_STAGE, stage);
  request->command = TERMINAL_COMMAND_FILE;
  request->invocation.continuation[0] = 4;
  request->invocation.continuation[1] = which;
  request->error = 0;
  Save(0);
  return TERMINAL_COMMAND_FILE;
}
unsigned char TerminalAsmStart(TerminalCommandContext* request) {
  ModuleLoad load;
  AsmContext* context;
  unsigned char i, base = 0, error;
  c = request->browser; Save(1); AsmInit(request);
  if (!AsmGet(A_VALID)) { Print("Usage: asm source.asm [-o file]"); goto usage; }
  AsmText(A_SOURCE, asm_source, 1);
  if (!Resolve(asm_source) || !Spelled(path, 2) || c->entry->dir) { Print("Cannot open source"); goto usage; }
  i = Length(path);
  if (i < 4 || path[i-4] != '.' || PathFold(path[i-3]) != 'A' || PathFold(path[i-2]) != 'S' || PathFold(path[i-1]) != 'M') {
    Print("Use an .asm source"); goto usage;
  }
  if (c->entry->size > 65535UL) { Print("Source exceeds 65535 bytes"); goto usage; }
  AsmText(A_PATH, path, 0);
  AsmText(A_ARGOUT, asm_source, 1);
  if (!Resolve(asm_source) || !*path || Spelled(path, 1) != 2 || !AsmMissing(request, path)) { Print("Output exists/invalid"); goto usage; }
  AsmText(A_OUTPUT, path, 0);
  AsmText(A_PATH, asm_source, 1);
  load.block = ASM_COMMAND_SOURCE; load.blocks = 128;
  if (ModLoad(asm_source, &load) || load.size > 65535UL) {
    request->invocation.status = COMMAND_IO; request->invocation.io_error = 1;
    Print("Cannot read source"); return AsmDone(request);
  }
  Save(0);
  if (!TerminalRedirectStart(request, asm_source, path)) {
    Save(1); line[0] = 0;
    error = TerminalRedirectFinish(request, line);
    Save(1); return error;
  }
  Save(1);
  // No module writes the host context until its complete clipboard is backed up.
  AsmClipboard(0);
  context = (AsmContext*)c->clipboard;
  for (i = 0; i < sizeof(*context); ++i) ((unsigned char*)context)[i] = 0;
  context->kind = ASM_DOC | ASM_TEXT;
  context->text_block = ASM_COMMAND_SOURCE; context->text_length = load.size;
  for (i = 0; asm_source[i]; ++i) if (asm_source[i] == '/') base = i + 1;
  Copy(context->name, asm_source + base);
  Copy(c->path, asm_source); c->path[base ? base - 1 : 0] = 0;
  return AsmPhase(request, 1, 1);
usage:
  if (request->invocation.status != COMMAND_IO) request->invocation.status = COMMAND_USAGE;
  return AsmDone(request);
}
// Once ROM publication starts, finish the write/close before returning. On any
// failure only this command's newly created file is eligible for cleanup.
static unsigned char AsmImage(TerminalCommandContext* request, unsigned int blocks) {
  unsigned int block, i;
  unsigned char part, error, closed;
  AsmText(A_OUTPUT, path, 1);
  if (!blocks || blocks > ASM_IMAGE_BLOCKS) return 1;
  if (!AsmMissing(request, path)) return request->invocation.io_error ? request->invocation.io_error : 8;
  error = OpenStream(path, STREAM_REPLACE_OPEN);
  if (error) return error;
  AsmSet(A_STAGE, 3); // a newly created output may need deletion after failure
  for (block = 0; block < blocks && !error; ++block) {
    for (part = 0; part < 4 && !error; ++part) {
      Window(ASM_IMAGE_BLOCK + block);
      for (i = 0; i < 128; ++i) ((char*)stream.data)[i] = WINDOW[((unsigned int)part << 7) + i];
      stream.count = 128;
      error = ModStream(STREAM_WRITE, &stream);
      if (!error && stream.done != 128) error = 1;
    }
  }
  closed = ModStream(STREAM_CLOSE, &stream);
  if (!error) error = closed;
  return error;
}
static unsigned int AsmAdd(unsigned int n, const char* text) {
  while (*text && n < 256) WINDOW[256 + n++] = *text++;
  return n;
}
static void AsmNumber(char* out, unsigned int number) {
  static const unsigned int tens[] = {10000,1000,100,10,1};
  unsigned char i, digit, started = 0;
  for (i = 0; i < 5; ++i) {
    for (digit = '0'; number >= tens[i]; ++digit) number -= tens[i];
    if (digit != '0' || started || i == 4) { *out++ = digit; started = 1; }
  }
  *out = 0;
}
static void AsmDiagnostic(TerminalCommandContext* request, unsigned char code) {
  AsmContext* context = (AsmContext*)c->clipboard;
  unsigned int row = context->line, n;
  Copy(line, context->name + context->base);
  ModString(piece, S_ERR_SYNTAX + code - 1);
  if (AsmGet(A_BACKUP)) AsmClipboard(1);
  Window(SORT_META);
  n = AsmAdd(0, line);
  Copy(line, "\nLine "); AsmNumber(line + 6, row);
  n = AsmAdd(n, line); n = AsmAdd(n, "\n"); n = AsmAdd(n, piece); n = AsmAdd(n, "\n");
  request->output.block[0] = SORT_META & 255; request->output.block[1] = SORT_META >> 8;
  request->output.offset[0] = 0; request->output.offset[1] = 1;
  request->output.count[0] = n; request->output.count[1] = n >> 8;
  request->output.channel = COMMAND_STDERR; request->output.flags = COMMAND_OUTPUT_END;
}
unsigned char TerminalAsmStep(TerminalCommandContext* request) {
  ModuleCommand* cmd = &request->invocation;
  unsigned char stage, error, code;
  c = request->browser; Save(1);
  if (!CommandValid(cmd) || cmd->id != COMMAND_ASM || cmd->phase != COMMAND_SERVICE ||
      cmd->invocation[0] != AsmGet(A_INV) || cmd->invocation[1] != AsmGet(A_INV + 1)) return 0;
  stage = AsmGet(A_STAGE); error = request->error; code = cmd->continuation[1];
  if (stage == 3) {
    if (error) { Print("Incomplete output retained:"); AsmText(A_OUTPUT, path, 1); Print(path); }
    return AsmDone(request);
  }
  if (stage != 1 && stage != 2) return 0;
  if (!error && !code && stage == 1) return AsmPhase(request, 2, 0);
  if (error) {
    cmd->status = error == 32 ? COMMAND_CANCELLED : error == 0xFE ? COMMAND_USAGE : COMMAND_UNAVAILABLE;
    if (cmd->status == COMMAND_CANCELLED) cmd->cancel = 1;
    else if (error == 0xFE) Print("Close large document first");
    else cmd->loader_error = error;
  }
  else if (code) {
    cmd->status = COMMAND_FAILURE;
    if (code <= ASM_ERR_COUNT) AsmDiagnostic(request, code);
  }
  else {
    error = AsmImage(request, ((AsmContext*)c->clipboard)->blocks);
    if (error) { cmd->status = COMMAND_IO; cmd->io_error = error; }
  }
  if (AsmGet(A_BACKUP)) AsmClipboard(1);
  if (cmd->status == COMMAND_IO && AsmGet(A_STAGE) == 3) {
    AsmText(A_OUTPUT, c->path, 1);
    request->command = TERMINAL_COMMAND_FILE; request->error = 0;
    cmd->continuation[0] = 3;
    Save(0); return TERMINAL_COMMAND_FILE;
  }
  return AsmDone(request);
}
