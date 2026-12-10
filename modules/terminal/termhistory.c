// Independent console buffers on the history page; only PSRAM crosses phases.
#ifndef HOST_TEST
#define CommandValid history_CommandValid
#define Copy history_Copy
#define Equal history_Equal
#define Length history_Length
#define Slot history_Slot
#define Transfer history_Transfer
#define OpenStream history_OpenStream
#define SeekStream history_SeekStream
#define Flush history_Flush
#define Save history_Save
#define Move history_Move
#define LineAt history_LineAt
#define echo_prefix history_echo_prefix
#define Segment history_Segment
#define Print history_Print
#define c history_c
#define path history_path
#define line history_line
#define rows history_rows
#define visible history_visible
#define offset history_offset
#define stream_buffer history_stream_buffer
#define AsmGet history_AsmGet
#define AsmSet history_AsmSet
#define AsmText history_AsmText
#endif
// History is a separate phase of TERMTOOL; only PSRAM state crosses pages.
#define TERMINAL_HISTORY_WRITER
#define TERMINAL_HISTORY_READER
#define TERMINAL_STATE_SHARED
#define TERMINAL_LINES_ALL
#include "terminal_console.h"
#include "terminal_history.h"
unsigned char TerminalAsmParse(TerminalCommandContext* request);
extern unsigned char TerminalRedirectParse(TerminalCommandContext* request);
extern unsigned char TerminalRedirectOutput(TerminalCommandContext* request);
// The first unquoted ; && or || in text, or 0xFF. Single & and | stay
// syntax errors (Parse), as do $ and <.
static unsigned char SequenceOperator(const char* text) {
  unsigned char i, quote = 0, ch;
  for (i = 0; (ch = text[i]); ++i) {
    if (ch == '\\' && quote != '\'') { if (text[i + 1]) ++i; continue; }
    if (ch == '\'' || ch == '"') {
      if (quote == ch) quote = 0;
      else if (!quote) quote = ch;
      continue;
    }
    if (!quote && (ch == ';' || ((ch == '&' || ch == '|') && text[i + 1] == ch))) return i;
  }
  return 0xFF;
}
static unsigned char SequenceBlank(const char* text, unsigned char n) {
  unsigned char i;
  for (i = 0; i < n; ++i) if (text[i] != ' ' && text[i] != '\t') return 0;
  return 1;
}
extern void TerminalScriptNext(BrowseContext* browser, unsigned char end);
extern void TerminalExpand(BrowseContext* browser);
static unsigned char ScriptRunning(void) { Window(FIND_BLOCK); return WINDOW[SCRIPT_OFFSET]; }
// A new line (typed, or a script's): its first command into the input, the
// rest into the sequence. An empty command refuses the line (and ends a script).
static void SequenceLine(char* text) {
  unsigned char at, n, start, end;
  lines.sequence[0] = 0;
  if ((at = SequenceOperator(text)) == 0xFF) return;
  echo_prefix = '>'; Print(text);
  state.options = TERMINAL_QUIET;
  for (start = 0;;) {
    n = SequenceOperator(text + start);
    end = n == 0xFF ? Length(text + start) : n;
    if (SequenceBlank(text + start, end) && !(n == 0xFF && start && text[start - 1] == ';')) {
      ModString(line, S_TERMINAL_SEQUENCE_SYNTAX); Print(line);
      state.last_status = COMMAND_USAGE;
      text[0] = 0; lines.input.length = 0;
      if (ScriptRunning()) TerminalScriptNext(c, 1);
      return;
    }
    if (n == 0xFF) break;
    start = start + n;
    start = start + (text[start] == ';' ? 1 : 2);
  }
  Copy(lines.sequence, text + at);
  text[at] = 0; lines.input.length = at;
}
// Take the next command into the input: the pending sequence's that its
// operator and the last result allow, or a running script's next line. A
// skipped command leaves the result as it was; a cancelled one ends the line.
static void SequenceStep(void) {
  unsigned char at, n, run;
  char* text = lines.input.text;
  const char* rest;
  if (*text) { SequenceLine(text); return; }
  if (lines.sequence[0]) state.options = TERMINAL_QUIET; // nothing left to run: no empty echo
  while (lines.sequence[0]) {
    // TERMINAL saw held B, Escape or Ctrl+C: the line (and a script) stops here.
    if (state.last_status == COMMAND_STOPPED) {
      ModString(line, S_TERMINAL_STOPPED); Print(line);
      state.last_status = COMMAND_CANCELLED;
    }
    if (state.last_status == COMMAND_CANCELLED) {
      if (ScriptRunning()) TerminalScriptNext(c, 1);
      break;
    }
    if (lines.sequence[0] == SCRIPT_MARK) {
      TerminalScriptNext(c, 0);
      if (*text) { state.options = 0; SequenceLine(text); return; }
      continue; // the script ended: the rest of the line that ran it
    }
    n = lines.sequence[0] == ';' ? 1 : 2;
    run = n == 1 || (lines.sequence[0] == '&' ? !state.last_status : state.last_status);
    rest = lines.sequence + n;
    at = SequenceOperator(rest);
    if (at == 0xFF) at = Length(rest);
    if (run) {
      for (n = 0; n < at; ++n) text[n] = rest[n];
      text[at] = 0; lines.input.length = at;
    }
    Copy(lines.sequence, rest + at); // forward, in place
    if (run) return;
  }
  lines.sequence[0] = 0;
}

unsigned char TerminalHistory(TerminalCommandContext* request) {
  unsigned int index;
  c = request->browser;
  Save(1);
  if (request->command == TERMINAL_EXECUTE) {
    HistoryAppend(); // the whole line; a sequence's later commands come empty
    state.recalled = state.history_count;
    if (lines.input.text[0]) { Window(FIND_BLOCK); WINDOW[SCRIPT_OFFSET] = 0; } // typed: no script runs
    SequenceStep();
    // A script's lines keep coming once this one's commands are done.
    if (!lines.sequence[0] && ScriptRunning()) { lines.sequence[0] = SCRIPT_MARK; lines.sequence[1] = 0; }
    TerminalExpand(c); // $?, now that the previous command's result is in
  }
  else if (request->command == TERMINAL_HISTORY) {
    state.last_status = 0;
    for (index = 0; index < state.history_count; ++index)
      if (!HistoryRead(index, path)) { state.last_status = COMMAND_IO; break; } // path: a record is longer than line
      else Print(path);
  }
  else if (request->command >= TERMINAL_HISTORY_INIT && request->command <= TERMINAL_HISTORY_DOWN) {
    if (request->command == TERMINAL_HISTORY_INIT) {
      HistoryLoad();
      state.recalled = state.history_count;
    }
    else {
      if (!lines.input.length) state.recalled = state.history_count;
      if (request->command == TERMINAL_HISTORY_UP && state.recalled) --state.recalled;
      if (request->command == TERMINAL_HISTORY_DOWN && state.recalled < state.history_count) ++state.recalled;
      if (state.recalled == state.history_count) path[0] = 0;
      else if (!HistoryRead(state.recalled, path)) goto saved;
      Copy(lines.input.text, path);
      lines.input.length = lines.input.caret = lines.input.anchor = Length(path);
      lines.input.left = 0;
    }
  }
saved:
  Save(0);
  if (request->command == TERMINAL_EXECUTE) {
    TerminalRedirectParse(request);
    return TerminalAsmParse(request);
  }
  return 0;
}

// A project build writes its ROM and build.log/.cache/.obj after a redirection
// sink opens; installing the log over them would destroy the build. The ROM's
// name is in project.gbp, so every .gb/.gbc target is refused as well.
static unsigned char BuildFold(unsigned char ch) { return ch >= 'a' && ch <= 'z' ? ch - 32 : ch; }
static unsigned char BuildSame(const char* a, const char* b) {
  while (*a && BuildFold(*a) == *b) { ++a; ++b; }
  return !*a && !*b;
}
unsigned char TerminalBuildOutput(const char* target, const char* manifest) {
  unsigned char i, slash = 0, dot = 0, folder = 0;
  for (i = 0; target[i]; ++i) {
    if (target[i] == '/') slash = i;
    else if (target[i] == '.') dot = i;
  }
  if (dot > slash && (BuildSame(target + dot, ".GB") || BuildSame(target + dot, ".GBC"))) return 1;
  for (i = 0; manifest[i]; ++i) if (manifest[i] == '/') folder = i;
  if (folder != slash) return 0;
  for (i = 0; i < slash; ++i) if (BuildFold(target[i]) != BuildFold(manifest[i])) return 0;
  target += slash + 1;
  return BuildSame(target, "BUILD.LOG") || BuildSame(target, "BUILD.CACHE") || BuildSame(target, "BUILD.OBJ");
}

#include "../lib/command_output.h"
unsigned char TerminalOutput(TerminalCommandContext* request) {
  if ((request->output.channel == COMMAND_STDOUT ? request->invocation.output :
      request->invocation.diagnostic) == COMMAND_FILE) return TerminalRedirectOutput(request);
  c = request->browser;
  Save(1);
  OutputSave(1);
  request->error = OutputChunk(request);
  OutputSave(0);
  Save(0);
  return 0;
}

#include "../assembler/asm.h"
#include "../cc/cc_ctx.h"
#include <stddef.h>
#include "terminal_asm.h"
static char asm_tokens[TERMINAL_LINE + 1];
// Decode only this command's bounded words, with the ordinary shell's quoting
// and escape rules. Leave rejected input for TERMCMD's normal syntax reporting.
unsigned char TerminalAsmParse(TerminalCommandContext* request) {
  char* args[COMMAND_ARG_MAX];
  const char* s;
  char* d;
  unsigned char n = 0, active = 0, quote = 0, ch, i, bytes, mode, dot;
  c = request->browser; Save(1);
  AsmSet(A_VALID, 0);
  s = lines.input.text; d = asm_tokens;
  while ((ch = *s++)) {
    if (!quote && (ch == ' ' || ch == '\t')) { if (active) { *d++ = 0; active = 0; } continue; }
    if (!active) { if (n == COMMAND_ARG_MAX) return 0; args[n++] = d; active = 1; }
    if (ch == '\\' && quote != '\'') { if (!(ch = *s++)) return 0; }
    else if (ch == '\'' || ch == '"') {
      if (!quote) { quote = ch; continue; }
      if (quote == ch) { quote = 0; continue; }
    }
    else if (!quote && (ch == ';' || ch == '|' || ch == '&' || ch == '<' || ch == '>' || ch == '$')) return 0;
    *d++ = ch;
  }
  *d = 0;
  if (!n) return 0;
  mode = Equal(args[0], "cc");
  if (!mode && !Equal(args[0], "asm")) return 0;
  if (quote) goto normalized;
  // asm source.asm [-o output]; cc [-S] source.c [-o output]
  i = 1;
  if (mode && n > 1 && Equal(args[1], "-S")) { mode = CC_ASM; i = 2; }
  ch = n - i;
  if ((ch != 1 && ch != 3) || !*args[i] || args[i][0] == '-' ||
      (ch == 3 && (!Equal(args[i + 1], "-o") || !*args[i + 2]))) goto normalized;
  bytes = d - asm_tokens + (active ? 1 : 0);
  if (bytes > A_INV - A_WORDS) goto normalized; // the words' room in the asm block (and so each path's)
  AsmText(A_SOURCE, args[i], 0);
  if (ch == 3) AsmText(A_ARGOUT, args[i + 2], 0);
  else { // the source's extension replaced: .gb, or .asm for cc -S
    Copy(path, args[i]);
    for (dot = ch = 0; path[ch]; ++ch) if (path[ch] == '.') dot = ch; else if (path[ch] == '/') dot = 0;
    if (!dot) goto normalized;
    Copy(path + dot, mode == CC_ASM ? ".asm" : ".gb");
    AsmText(A_ARGOUT, path, 0);
  }
  Window(ASM_COMMAND_BLOCK);
  for (i = 0; i < bytes; ++i) WINDOW[A_WORDS + i] = asm_tokens[i];
  WINDOW[A_ARGC] = n; WINDOW[A_BYTES] = bytes; WINDOW[A_MODE] = mode; WINDOW[A_VALID] = 1;
normalized:
  if (!(state.options & (128 | TERMINAL_QUIET))) { echo_prefix = '>'; Print(lines.input.text); }
  state.options = 128;
  Copy(lines.input.text, mode ? "cc" : "asm");
  lines.input.length = lines.input.caret = lines.input.anchor = mode ? 2 : 3; lines.input.left = 0;
  Save(0);
  return 0;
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
// stderr: line (the file's name), its row, then piece (the error). Restores the
// clipboard first: the text goes in its backup's place.
static void AsmReport(TerminalCommandContext* request, unsigned int row) {
  unsigned int n;
  unsigned char i;
  if (AsmGet(A_BACKUP)) { // the clipboard back first: the text goes in its backup's place
    Window(SORT_META);
    for (i = 0; i < PATH_SIZE + FS_NAME_SIZE; ++i) c->clipboard[i] = WINDOW[256 + i];
    AsmSet(A_BACKUP, 0);
  }
  Window(SORT_META);
  n = AsmAdd(0, line);
  Copy(line, "\nLine "); AsmNumber(line + 6, row);
  n = AsmAdd(n, line); n = AsmAdd(n, "\n"); n = AsmAdd(n, piece); n = AsmAdd(n, "\n");
  request->output.block[0] = SORT_META & 255; request->output.block[1] = SORT_META >> 8;
  request->output.offset[0] = 0; request->output.offset[1] = 1;
  request->output.count[0] = n; request->output.count[1] = n >> 8;
  request->output.channel = COMMAND_STDERR; request->output.flags = COMMAND_OUTPUT_END;
}
static void AsmDiagnostic(TerminalCommandContext* request, unsigned char code) {
  AsmContext* context = (AsmContext*)c->clipboard;
  Copy(line, context->name + context->base);
  ModString(piece, S_ERR_SYNTAX + code - 1);
  AsmReport(request, context->line);
}
// CCERR.MOD's text without its box (notes/CC_ERRORS.md has the codes): the file
// (the unit or an #include as written), its line, C ERROR n and the name it's about.
static void CcDiagnostic(TerminalCommandContext* request, unsigned char code) {
  unsigned char file, i;
  unsigned int row;
  char* end;
  Window(CC_STATE_BLOCK);
  file = WINDOW[offsetof(CcState, err_file)];
  row = WINDOW[offsetof(CcState, err_line)] | (unsigned int)WINDOW[offsetof(CcState, err_line) + 1] << 8;
  end = ModString(piece, S_PART(S_C_ERROR, 0));
  AsmNumber(end, code); end += Length(end);
  end = ModString(end, S_PART(S_C_ERROR, 1));
  Window(CC_STATE_BLOCK);
  if (WINDOW[offsetof(CcState, err_extra)]) *end++ = '\n';
  for (i = 0; end < piece + WIDTH - 1 && (*end = WINDOW[offsetof(CcState, err_extra) + i]); ++i) ++end;
  *end = 0;
  if (file) {
    Window(CC_FILENAME_BLOCK + (file >> 3));
    for (i = 0; i < WIDTH && (line[i] = WINDOW[((file & 7) << 6) + i]); ++i);
    line[i] = 0;
  }
  else Copy(line, CC_NAME);
  AsmReport(request, row);
}
// The asm/cc adapter's diagnostic (termasm.c's page is full): ASM.MOD's or
// LINK.MOD's error code, or a CC pass's (cc).
void TerminalAsmReport(TerminalCommandContext* request, unsigned char code, unsigned char cc) {
  c = request->browser;
  if (cc) CcDiagnostic(request, code); else AsmDiagnostic(request, code);
}
