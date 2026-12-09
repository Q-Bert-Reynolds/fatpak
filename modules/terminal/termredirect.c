// File sinks and replacement transactions. Every FIL closes within one entry;
// only this bounded PSRAM record survives a module return.
#ifndef HOST_TEST
#define Copy redirect_Copy
#define Equal redirect_Equal
#define Length redirect_Length
#define Slot redirect_Slot
#define Transfer redirect_Transfer
#define OpenStream redirect_OpenStream
#define SeekStream redirect_SeekStream
#define Flush redirect_Flush
#define Save redirect_Save
#define Segment redirect_Segment
#define Print redirect_Print
#define c redirect_c
#define path redirect_path
#define line redirect_line
#define piece redirect_piece
#define rows redirect_rows
#define visible redirect_visible
#define offset redirect_offset
#define stream_buffer redirect_stream_buffer
#define Resolve redirect_Resolve
#define PathFold redirect_PathFold
#define Spelled redirect_Spelled
#define spelling_error redirect_spelling_error
#define CommandValid redirect_CommandValid
#endif
#define TERMINAL_STATE_SHARED
#include "terminal_console.h"
#include "terminal_path.h"
#ifndef HOST_TEST
static unsigned char spelling_error;
#endif
#include "terminal_spelling.h"
#include "../lib/command_validate.h"
#define REDIRECT_OFFSET 424 // after the state, also natively (wider ints)
// mode: 1 replace, 2 append. stage: ready, backup, install, remove backup,
// rollback, remove temp, done. Never overwrite recovery files from an old run.
typedef struct {
  char name[FIELD_MAX + 1];
  unsigned char mode, channel, stage, exists, error, invocation[2];
} TerminalRedirectState;
static TerminalRedirectState redirect;
static char redirect_other[PATH_SIZE];
typedef char RedirectFits[REDIRECT_OFFSET + sizeof(redirect) <= TERMINAL_OUTPUT_OFFSET ? 1 : -1];
typedef char RedirectAfterState[sizeof(TerminalState) <= REDIRECT_OFFSET ? 1 : -1];
static void RedirectSave(unsigned char load) {
  unsigned char i, *p = (unsigned char*)&redirect;
  Window(TERMINAL_BLOCK);
  for (i = 0; i < sizeof(redirect); ++i)
    if (load) p[i] = WINDOW[REDIRECT_OFFSET + i];
    else WINDOW[REDIRECT_OFFSET + i] = p[i];
}

unsigned char TerminalRedirectParse(TerminalCommandContext* request) {
  unsigned char i = 0, start, at, n = 0, quote = 0, ch, escaped, mode, channel;
  c = request->browser;
  Save(1);
  redirect.mode = redirect.stage = redirect.error = 0;
  RedirectSave(0);
  // Any command: TERMTOOL's shell page refuses the builtins without streams.
  for (; (ch = state.input.text[i]); ++i) {
    if (ch == '\\' && quote != '\'') { if (state.input.text[i + 1]) ++i; continue; }
    if (ch == '\'' || ch == '"') {
      if (quote == ch) quote = 0;
      else if (!quote) quote = ch;
    }
    if (ch == '>' && !quote) break;
  }
  if (!ch) return 0;
  start = i;
  channel = COMMAND_STDOUT;
  if (i && (state.input.text[i - 1] == '1' || state.input.text[i - 1] == '2') &&
      (i == 1 || state.input.text[i - 2] == ' ' || state.input.text[i - 2] == '\t')) {
    channel = state.input.text[--start] == '2' ? COMMAND_STDERR : COMMAND_STDOUT;
  }
  mode = state.input.text[++i] == '>' ? (++i, 2) : 1;
  while (state.input.text[i] == ' ' || state.input.text[i] == '\t') ++i;
  at = i; quote = 0;
  while ((ch = state.input.text[i++])) {
    escaped = 0;
    if (ch == '\\' && quote != '\'') { if (!(ch = state.input.text[i++])) return 0; escaped = 1; }
    if (!escaped && (ch == '\'' || ch == '"')) {
      if (!quote) { quote = ch; continue; }
      if (quote == ch) { quote = 0; continue; }
    }
    if (!escaped && !quote) {
      if (ch == ' ' || ch == '\t') {
        while (state.input.text[i] == ' ' || state.input.text[i] == '\t') ++i;
        if (state.input.text[i]) return 0;
        break;
      }
      if (ch == ';' || ch == '|' || ch == '&' || ch == '<' || ch == '>' || ch == '$') return 0;
    }
    redirect.name[n++] = ch;
  }
  if (quote || !n || at == i) return 0;
  redirect.name[n] = 0;
  redirect.mode = mode; redirect.channel = channel;
  RedirectSave(0);
  Copy(state.history[0], state.input.text); // echo/history retain original syntax
  if (!(state.options & TERMINAL_QUIET)) { Copy(Copy(line, ">"), state.input.text); Print(line); }
  while (start && (state.input.text[start - 1] == ' ' || state.input.text[start - 1] == '\t')) --start;
  state.input.text[start] = 0;
  state.input.length = start;
  state.options = 128;
  Save(0);
  return 0;
}

static unsigned char RedirectSame(const char* a, const char* b) {
  while (*a && PathFold(*a) == PathFold(*b)) { ++a; ++b; }
  return !*a && !*b;
}
static unsigned char RedirectDocument(TerminalCommandContext* request) {
  const char* a = path;
  const char* b = request->document_dir;
  if (!b || !request->document_name || !*request->document_name) return 0;
  while (*b && PathFold(*a) == PathFold(*b)) { ++a; ++b; }
  return !*b && *a == '/' && RedirectSame(a + 1, request->document_name);
}
// TERMTOOL's history page has room for the build-output guard (termhistory.c).
extern unsigned char TerminalBuildOutput(const char* target, const char* manifest);
// Derive a same-directory 8.3 recovery name from the invocation. Return failure
// before creating anything when the directory leaves insufficient path space.
static unsigned char RedirectName(unsigned char backup) {
  unsigned char i, slash = 0, n, x;
  for (i = 0; path[i]; ++i) if (path[i] == '/') slash = i;
  if (slash + 12 > PATH_SIZE) return 0;
  for (i = 0; i <= slash; ++i) redirect_other[i] = path[i];
  redirect_other[i++] = '~'; redirect_other[i++] = 't';
  for (n = 0; n < 4; ++n) {
    x = redirect.invocation[1 - (n >> 1)];
    x = (n & 1 ? x : x >> 4) & 15;
    redirect_other[i++] = x < 10 ? x + '0' : x - 10 + 'a';
  }
  Copy(redirect_other + i, backup ? ".bak" : ".tmp");
  return 1;
}
static void RedirectError(TerminalCommandContext* request, unsigned char error) {
  if (!redirect.error) redirect.error = error ? error : 1;
  request->invocation.status = COMMAND_IO;
  request->invocation.io_error = redirect.error;
}
// An absent literal entry can still be an existing file's FAT short alias.
// Probe read-only before any create/replace/append, including recovery names.
static unsigned char RedirectMissing(const char* name) {
  unsigned char error = OpenStream(name, STREAM_READ_OPEN);
  if (!error) { redirect.error = ModStream(STREAM_CLOSE, &stream); return 0; }
  if (error != 4) redirect.error = error;
  return error == 4; // FR_NO_FILE; the parent was checked by Spelled
}
// Open and close even an empty sink up front. The build never runs on a failed
// preflight, and a failed replacement never truncates the old destination.
unsigned char TerminalRedirectStart(TerminalCommandContext* request, const char* manifest, const char* output) {
  unsigned char error, found;
  c = request->browser; Save(1); RedirectSave(1);
  if (!redirect.mode) return 1;
  redirect.invocation[0] = request->invocation.invocation[0];
  redirect.invocation[1] = request->invocation.invocation[1];
  if (!Resolve(redirect.name) || !*path || RedirectSame(path, manifest) || (output ? RedirectSame(path, output) : TerminalBuildOutput(path, manifest)) || RedirectDocument(request) ||
      RedirectSame(path, TERMINAL_SPOOL) || RedirectSame(path, TERMINAL_HISTORY_FILE)) goto invalid;
  found = Spelled(path, 1);
  if (!found || (found == 1 && c->entry->dir)) goto invalid;
  if (found == 2 && !RedirectMissing(path)) goto invalid;
  redirect.exists = found == 1;
  if (redirect.mode == 1) {
    if (!RedirectName(1) || RedirectSame(path, redirect_other) || (output && RedirectSame(output, redirect_other)) || Spelled(redirect_other, 1) != 2 || !RedirectMissing(redirect_other) ||
        !RedirectName(0) || RedirectSame(path, redirect_other) || (output && RedirectSame(output, redirect_other)) || Spelled(redirect_other, 1) != 2 || !RedirectMissing(redirect_other)) goto invalid;
  }
  error = OpenStream(redirect.mode == 1 ? redirect_other : path,
    redirect.mode == 1 ? STREAM_REPLACE_OPEN : STREAM_APPEND_OPEN);
  if (!error) {
    redirect.stage = 1; // the empty temporary file now belongs to this request
    error = ModStream(STREAM_CLOSE, &stream);
  }
  if (error) {
    RedirectError(request, error);
    Print("Redirection I/O error");
    goto failed;
  }
  if (redirect.channel == COMMAND_STDOUT) request->invocation.output = COMMAND_FILE;
  else request->invocation.diagnostic = COMMAND_FILE;
  RedirectSave(0); return 1;
invalid:
  if (redirect.error) { RedirectError(request, redirect.error); Print("Redirection I/O error"); }
  else { Print("Invalid/busy output path"); request->invocation.status = COMMAND_USAGE; }
failed:
  request->invocation.phase = COMMAND_DONE;
  state.last_status = request->invocation.status;
  RedirectSave(0); Save(0); return 0;
}
static unsigned char RedirectBound(TerminalCommandContext* request) {
  return CommandValid(&request->invocation) && request->invocation.id >= COMMAND_BUILD && request->invocation.id <= COMMAND_SHELL &&
    redirect.mode && redirect.mode <= 2 && redirect.stage == 1 &&
    redirect.invocation[0] == request->invocation.invocation[0] &&
    redirect.invocation[1] == request->invocation.invocation[1];
}
// The scratch FIL and work buffer are shared with the console spool. Do not
// Print/Save until this handle has closed. A short write is an I/O failure.
static unsigned char RedirectWrite(TerminalCommandContext* request, const char* text, unsigned int count, unsigned int at) {
  unsigned int i;
  unsigned char error, closed;
  if (redirect.error) return 1;
  if (!Resolve(redirect.name) || (redirect.mode == 1 && !RedirectName(0))) {
    RedirectError(request, 6); RedirectSave(0); return 1;
  }
  error = OpenStream(redirect.mode == 1 ? redirect_other : path, STREAM_APPEND_OPEN);
  if (!error) {
    for (i = 0; i < count; ++i) {
      if (!text) Window(SORT_META);
      ((char*)stream.data)[i] = text ? text[i] : WINDOW[at + i];
    }
    stream.count = count;
    error = ModStream(STREAM_WRITE, &stream);
    if (!error && stream.done != count) error = 1;
    closed = ModStream(STREAM_CLOSE, &stream);
    if (!error) error = closed;
  }
  if (error) {
    RedirectError(request, error);
    Print("Redirection I/O error");
    RedirectSave(0); Save(0);
  }
  return error;
}
unsigned char TerminalRedirectOutput(TerminalCommandContext* request) {
  ModuleCommandOutput* out = &request->output;
  unsigned int count = out->count[0] | ((unsigned int)out->count[1] << 8);
  unsigned int at = out->offset[0] | ((unsigned int)out->offset[1] << 8);
  c = request->browser; Save(1); RedirectSave(1);
  if (!RedirectBound(request)) { request->error = 1; return 0; }
  if (out->block[0] != (SORT_META & 255) || out->block[1] != (SORT_META >> 8) ||
      at < 256 || at > 512 || count > 256 || count > 512 - at ||
      out->channel != redirect.channel || out->flags & ~COMMAND_OUTPUT_END) {
    request->error = 1; RedirectError(request, 1); RedirectSave(0); return 0;
  }
  request->error = RedirectWrite(request, 0, count, at);
  if (!request->error) out->count[0] = out->count[1] = 0;
  return 0;
}
// The shell page's own stream on the sink (temporary file, or the destination
// when appending), open for the whole command. Not with the console's stream.
unsigned char TerminalRedirectOpen(TerminalCommandContext* request, ModuleStream* sink) {
  c = request->browser; Save(1); RedirectSave(1);
  if (!RedirectBound(request) || !Resolve(redirect.name) || (redirect.mode == 1 && !RedirectName(0))) return 6;
  sink->data = redirect.mode == 1 ? redirect_other : path;
  return ModStream(STREAM_APPEND_OPEN, sink);
}
void TerminalRedirectFail(TerminalCommandContext* request, unsigned char error) {
  c = request->browser; Save(1); RedirectSave(1);
  RedirectError(request, error);
  Print("Redirection I/O error");
  RedirectSave(0); Save(0);
}
// Source is browser WRAM0; destination is copied to host WRAM after return.
static unsigned char RedirectRequest(TerminalCommandContext* request, unsigned char stage, const char* source, const char* destination) {
  unsigned char i;
  Copy(c->path, source);
  Window(SORT_META);
  for (i = 0; destination && i <= Length(destination); ++i) WINDOW[256 + i] = destination[i];
  redirect.stage = stage;
  request->invocation.continuation[0] = destination ? 2 : 3;
  request->command = TERMINAL_COMMAND_FILE;
  request->error = 0;
  RedirectSave(0); Save(0);
  return TERMINAL_COMMAND_FILE;
}
unsigned char TerminalRedirectFinish(TerminalCommandContext* request, const char* summary) {
  unsigned char error = request->error;
  ModuleCommand* cmd = &request->invocation;
  c = request->browser; Save(1); RedirectSave(1);
  if (!CommandValid(cmd) || cmd->id < COMMAND_BUILD || cmd->id > COMMAND_SHELL || cmd->phase != COMMAND_DONE ||
      !redirect.mode || redirect.mode > 2 || !redirect.stage || redirect.stage > 6) return 0;
  if (redirect.invocation[0] != cmd->invocation[0] || redirect.invocation[1] != cmd->invocation[1]) return 0;
  if (!Resolve(redirect.name)) return 0;
  if (summary) {
    if (!redirect.error && *summary) RedirectWrite(request, summary, Length(summary), 0);
    if (!Resolve(redirect.name)) return 0;
    if (redirect.mode == 2) goto done;
    if (redirect.error) goto cleanup;
    if (redirect.exists) {
      RedirectName(1);
      return RedirectRequest(request, 2, path, redirect_other);
    }
    goto install;
  }
  if (error) RedirectError(request, error);
  if (redirect.stage == 2) { if (error) goto cleanup; goto install; }
  if (redirect.stage == 3) {
    if (error) {
      if (!redirect.exists) goto cleanup;
      RedirectName(1);
      return RedirectRequest(request, 5, redirect_other, path);
    }
    if (!redirect.exists) goto done;
    RedirectName(1);
    return RedirectRequest(request, 4, redirect_other, 0);
  }
  if (redirect.stage == 5 && !error) goto cleanup;
  if (error) {
    Print("Recovery files retained:");
    if (redirect.stage != 4) { RedirectName(0); Print(redirect_other); }
    if (redirect.stage == 4 || redirect.stage == 5) { RedirectName(1); Print(redirect_other); }
  }
  goto done;
install:
  RedirectName(0);
  return RedirectRequest(request, 3, redirect_other, path);
cleanup:
  RedirectName(0);
  return RedirectRequest(request, 6, redirect_other, 0);
done:
  if (redirect.error) { RedirectError(request, redirect.error); Print("Redirection failed"); }
  state.last_status = cmd->status;
  redirect.stage = 7; redirect.mode = 0;
  RedirectSave(0); Save(0);
  return 0;
}
