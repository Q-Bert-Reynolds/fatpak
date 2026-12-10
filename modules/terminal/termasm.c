// Standalone saved-source adapter for asm and cc. The host runs approved CC
// passes and ASM/LINK phases only after this page yields. Context/clipboard live
// in WRAM0, other state in PSRAM.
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
#define Move asm_Move
#define LineAt asm_LineAt
#define echo_prefix asm_echo_prefix
#define Segment asm_Segment
#define Print asm_Print
#define Say asm_Say
#define c asm_c
#define path asm_path
#define line asm_line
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
#define TERMINAL_STATE_SHARED
#define TERMINAL_LINES_ALL
#include "terminal_console.h"
#include "terminal_path.h"
#include "terminal_say.h"
#ifndef HOST_TEST
static unsigned char spelling_error;
#endif
#include "terminal_spelling.h"
#include "../lib/command_validate.h"
#include "../assembler/asm.h"
#include "../cc/cc_ctx.h"
#include "../../build/modules/modules.h"
#include <stddef.h>

#include "terminal_asm.h"
static char asm_source[PATH_SIZE];
extern unsigned char TerminalRedirectStart(TerminalCommandContext*, const char*, const char*);
extern unsigned char TerminalRedirectFinish(TerminalCommandContext*, const char*);

// cc: the command word was cc (its mode is the parsed one, if valid)
static void AsmInit(TerminalCommandContext* request, unsigned char cc) {
  unsigned char i, n = 0;
  ModuleCommand* cmd = &request->invocation;
  for (i = offsetof(TerminalCommandContext, invocation); i < sizeof(*request); ++i) ((unsigned char*)request)[i] = 0;
  if (!AsmGet(A_VALID)) AsmSet(A_MODE, cc);
  cmd->version = COMMAND_VERSION; cmd->size = COMMAND_SIZE; cmd->id = cc ? COMMAND_CC : COMMAND_ASM;
  cmd->phase = COMMAND_SERVICE; cmd->output = cmd->diagnostic = COMMAND_CONSOLE;
  cmd->capabilities = COMMAND_MUTATING | COMMAND_INTERACTIVE | COMMAND_RESUMABLE;
  cmd->argc = AsmGet(A_VALID) ? AsmGet(A_ARGC) : 1;
  if (cmd->argc == 1) { Copy(lines.history, cc ? "cc" : "asm"); cmd->arena_bytes = cc ? 3 : 4; }
  else {
    cmd->arena_bytes = AsmGet(A_BYTES);
    Window(ASM_COMMAND_BLOCK); for (i = 0; i < cmd->arena_bytes; ++i) lines.history[i] = WINDOW[A_WORDS + i];
  }
  for (i = 0; i < cmd->argc; ++i) { cmd->argv[i] = n; while (lines.history[n++]); }
  cmd->cwd_block[0] = TERMINAL_BLOCK & 255;
  cmd->cwd_block[1] = TERMINAL_BLOCK >> 8;
  cmd->arena_block[0] = TERMINAL_LINE_BLOCK & 255; // the words, in the last command's place
  cmd->arena_block[1] = TERMINAL_LINE_BLOCK >> 8;
  cmd->arena_offset[0] = LINE_HISTORY & 255;
  cmd->arena_offset[1] = LINE_HISTORY >> 8;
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
// $? in the input becomes the last result, outside single quotes and escapes,
// before anything parses it (the history page calls this for each command; the
// shell page is full). The line is echoed first as it was typed, once. A line
// the number would lengthen past the prompt's limit keeps its $?: a syntax error.
void TerminalExpand(BrowseContext* browser) {
  const char* s = lines.input.text;
  char* d = path; // scratch until the next command resolves one
  unsigned char quote = 0, ch, n = 0, value, hundreds, tens;
  c = browser;
  while ((ch = *s++)) {
    if (d - path > TERMINAL_LINE) return; // too long with its numbers (the iteration writes 4 at most)
    if (ch == '\\' && quote != '\'' && *s) { *d++ = ch; ch = *s++; }
    else if ((ch == '\'' || ch == '"') && (!quote || quote == ch)) quote ^= ch;
    else if (ch == '$' && *s == '?' && quote != '\'') {
      ++s; ++n;
      value = state.last_status; hundreds = tens = 0;
      while (value >= 100) { value -= 100; ++hundreds; }
      while (value >= 10) { value -= 10; ++tens; }
      if (hundreds) *d++ = '0' + hundreds;
      if (hundreds || tens) *d++ = '0' + tens;
      ch = '0' + value;
    }
    *d++ = ch;
  }
  *d = 0;
  if (!n || d - path > TERMINAL_LINE) return;
  if (!(state.options & TERMINAL_QUIET)) {
    echo_prefix = '>';
    Print(lines.input.text);
    state.options = TERMINAL_QUIET;
  }
  Copy(lines.input.text, path);
  lines.input.length = d - path;
}

unsigned char TerminalAsmStart(TerminalCommandContext* request, unsigned char cc) {
  ModuleLoad load;
  AsmContext* context;
  unsigned char i, base = 0, error, mode;
  c = request->browser; Save(1); AsmInit(request, cc);
  mode = AsmGet(A_MODE);
  if (!AsmGet(A_VALID)) { Say(mode ? S_TERMINAL_CC_USAGE : S_TERMINAL_ASM_USAGE); goto usage; }
  AsmText(A_SOURCE, asm_source, 1);
  if (!Resolve(asm_source) || !Spelled(path, 2) || c->entry->dir) { Say(S_TERMINAL_SOURCE_OPEN); goto usage; }
  i = Length(path);
  if (mode ? i < 2 || path[i-2] != '.' || PathFold(path[i-1]) != 'C' :
      i < 4 || path[i-4] != '.' || PathFold(path[i-3]) != 'A' || PathFold(path[i-2]) != 'S' || PathFold(path[i-1]) != 'M') {
    Say(mode ? S_TERMINAL_SOURCE_C : S_TERMINAL_SOURCE_ASM); goto usage;
  }
  if (c->entry->size > 65535UL) { Say(S_TERMINAL_SOURCE_BIG); goto usage; }
  AsmText(A_PATH, path, 0);
  AsmText(A_ARGOUT, asm_source, 1);
  if (!Resolve(asm_source) || !*path || Spelled(path, 1) != 2 || !AsmMissing(request, path)) { Say(S_TERMINAL_OUTPUT_EXISTS); goto usage; }
  AsmText(A_OUTPUT, path, 0);
  AsmText(A_PATH, asm_source, 1);
  load.block = ASM_COMMAND_SOURCE; load.blocks = 128;
  if (!mode && (ModLoad(asm_source, &load) || load.size > 65535UL)) { // cc: CCA.MOD reads it
    request->invocation.status = COMMAND_IO; request->invocation.io_error = 1;
    Say(S_TERMINAL_SOURCE_READ); return AsmDone(request);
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
  for (i = 0; asm_source[i]; ++i) if (asm_source[i] == '/') base = i + 1;
  Copy(c->path, asm_source); c->path[base ? base - 1 : 0] = 0; // the host's module_dir: strict roots
  if (mode) { // CCA.MOD reads the unit from the card (kind has no ASM_COMPILE: wrapped with the runtime)
    CcContext* unit = (CcContext*)context;
    Copy(CC_NAME, asm_source + base);
    unit->name = unit->source = CC_NAME;
    unit->next = MODULE_CCA;
    Copy(unit->path, MODULE_CCA_PATH);
    AsmSet(A_PASS, MODULE_CCA);
    return AsmPhase(request, 5, 3);
  }
  context->kind = ASM_DOC | ASM_TEXT;
  context->text_block = ASM_COMMAND_SOURCE; context->text_length = load.size;
  Copy(context->name, asm_source + base);
  return AsmPhase(request, 1, 1);
usage:
  if (request->invocation.status != COMMAND_IO) request->invocation.status = COMMAND_USAGE;
  return AsmDone(request);
}
// Once ROM publication starts, finish the write/close before returning. On any
// failure only this command's newly created file is eligible for cleanup.
// parts 128-byte pieces from block, the last one last bytes long (1 to 128):
// LINK.MOD's ROM image, or CCC.MOD's assembly for cc -S.
static unsigned char AsmImage(TerminalCommandContext* request, unsigned int block, unsigned int parts, unsigned char last) {
  unsigned int part;
  unsigned char i, error, closed;
  AsmText(A_OUTPUT, path, 1);
  if (!parts) return 1;
  if (!AsmMissing(request, path)) return request->invocation.io_error ? request->invocation.io_error : 8;
  error = OpenStream(path, STREAM_REPLACE_OPEN);
  if (error) return error;
  AsmSet(A_STAGE, 3); // a newly created output may need deletion after failure
  for (part = 0; part < parts && !error; ++part) {
    Window(block + (part >> 2));
    for (i = 0; i < 128; ++i) ((char*)stream.data)[i] = WINDOW[((part & 3) << 7) + i];
    stream.count = part == parts - 1 ? last : 128;
    error = ModStream(STREAM_WRITE, &stream);
    if (!error && stream.done != (part == parts - 1 ? last : 128)) error = 1;
  }
  closed = ModStream(STREAM_CLOSE, &stream);
  if (!error) error = closed;
  return error;
}
// stderr for a failed phase, on the history page (which restores the clipboard)
extern void TerminalAsmReport(TerminalCommandContext* request, unsigned char code, unsigned char cc);
unsigned char TerminalAsmStep(TerminalCommandContext* request) {
  ModuleCommand* cmd = &request->invocation;
  AsmContext* context;
  unsigned char stage, error, code, mode;
  unsigned int n;
  c = request->browser; Save(1);
  context = (AsmContext*)c->clipboard;
  mode = AsmGet(A_MODE);
  if (!CommandValid(cmd) || cmd->id != (mode ? COMMAND_CC : COMMAND_ASM) || cmd->phase != COMMAND_SERVICE ||
      cmd->invocation[0] != AsmGet(A_INV) || cmd->invocation[1] != AsmGet(A_INV + 1)) return 0;
  stage = AsmGet(A_STAGE); error = request->error; code = cmd->continuation[1];
  if (stage == 3) {
    if (error) { Say(S_TERMINAL_OUTPUT_KEPT); AsmText(A_OUTPUT, path, 1); Print(path); }
    return AsmDone(request);
  }
  if (stage != 1 && stage != 2 && stage != 5) return 0;
  if (!error && !code && stage == 1) return AsmPhase(request, 2, 0);
  if (!error && !code && stage == 5) {
    n = context->length; // CcContext's next: CCB.MOD, CCC.MOD, or 0 after CCC.MOD
    if (n) {
      if (n <= AsmGet(A_PASS) || n > MODULE_CCC) error = 19; // each pass names a later one
      else { AsmSet(A_PASS, n); return AsmPhase(request, 5, 3); }
    }
    else if (mode == CC_ROM) { // CCC.MOD left the AsmContext ready for ASM.MOD
      Copy(context->name, CC_NAME);
      return AsmPhase(request, 1, 1);
    }
  }
  if (error) {
    cmd->status = error == 32 ? COMMAND_CANCELLED : error == 0xFE ? COMMAND_USAGE : COMMAND_UNAVAILABLE;
    if (cmd->status == COMMAND_CANCELLED) cmd->cancel = 1;
    else if (error == 0xFE) Say(S_TERMINAL_CLOSE_LARGE);
    else cmd->loader_error = error;
  }
  else if (code) {
    cmd->status = COMMAND_FAILURE;
    if (stage == 5 || code <= ASM_ERR_COUNT) { Save(0); TerminalAsmReport(request, code, stage == 5); Save(1); }
  }
  else {
    if (stage == 5) { // cc -S: the assembly, whole
      n = context->text_length;
      error = AsmImage(request, CC_OUT_BLOCK, (n >> 7) + ((n & 127) != 0), (n & 127) ? n & 127 : 128);
    }
    else {
      n = context->blocks;
      error = n > ASM_IMAGE_BLOCKS ? 1 : AsmImage(request, ASM_IMAGE_BLOCK, n << 2, 128);
    }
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
