// Builtins TERMTOOL runs itself: help, and any command with a redirection.
// Output goes straight to the sink (raw bytes for cat/head, one line per
// entry for ls) or to the console without paging. Nothing here draws or polls
// input: this is a wide page. Only PSRAM state crosses pages.
#ifndef HOST_TEST
#define Copy shell_Copy
#define Equal shell_Equal
#define Length shell_Length
#define Slot shell_Slot
#define Transfer shell_Transfer
#define OpenStream shell_OpenStream
#define SeekStream shell_SeekStream
#define Flush shell_Flush
#define Save shell_Save
#define Move shell_Move
#define LineAt shell_LineAt
#define echo_prefix shell_echo_prefix
#define Segment shell_Segment
#define Print shell_Print
#define c shell_c
#define path shell_path
#define line shell_line
#define rows shell_rows
#define visible shell_visible
#define offset shell_offset
#define stream_buffer shell_stream_buffer
#endif
#define TERMINAL_STATE_SHARED
#define TERMINAL_LINES_ALL
#include "terminal_console.h"
#include "../lib/command.h"
#include "../lib/text.h"
#include "../../build/modules/catalog.h"
#include <stddef.h>

extern unsigned char TerminalRedirectStart(TerminalCommandContext*, const char*, const char*);
extern unsigned char TerminalRedirectFinish(TerminalCommandContext*, const char*);
extern unsigned char TerminalRedirectOpen(TerminalCommandContext*, ModuleStream*);
extern void TerminalRedirectFail(TerminalCommandContext*, unsigned char);
extern unsigned char TerminalLookup(const char* name);

// Both handles stay open for the whole command; neither is the console's.
static ModuleStream shell_sink, shell_source;
static char shell_sink_data[128], shell_chunk[128], shell_text[128]; // chunk: a multiple of 4 (hexdump), and a script's whole line (TERMINAL_LINE) with its CR LF
static char shell_hidden[11]; // a replacement's temporary file, which ls leaves out
static unsigned char shell_sink_count, shell_sink_error, shell_redirected, shell_status;

static void ShellSinkFlush(void) {
  if (shell_sink_count && !shell_sink_error) {
    shell_sink.data = shell_sink_data;
    shell_sink.count = shell_sink_count;
    shell_sink_error = ModStream(STREAM_WRITE, &shell_sink);
    if (!shell_sink_error && shell_sink.done != shell_sink_count) shell_sink_error = 1;
  }
  shell_sink_count = 0;
}
// The console's partial line, as command_output.h wraps a build's chunks.
static char shell_partial[32];
static unsigned char shell_length, shell_channel, shell_cr;
static void ShellBreak(void) {
  shell_partial[shell_length] = 0;
  Print(shell_partial);
  shell_length = 0;
}
static void ShellChar(unsigned char ch) {
  unsigned char n;
  if (ch == '\n' && shell_cr) { shell_cr = 0; return; }
  shell_cr = ch == '\r';
  if (ch == '\r' || ch == '\n') { ShellBreak(); return; }
  if (ch == '\t') {
    n = 4 - (shell_length & 3);
    while (n--) ShellChar(' ');
    return;
  }
  if (ch < 32 || ch >= 127) ch = '?';
  shell_partial[shell_length] = ch;
  shell_partial[shell_length + 1] = 0;
  if (Segment(shell_partial) < shell_length + 1) {
    shell_partial[shell_length] = 0;
    ShellBreak();
  }
  shell_partial[shell_length++] = ch;
}
static void ShellEmit(unsigned char channel, const char* data, unsigned int n) {
  if (channel == shell_redirected) {
    while (n--) {
      shell_sink_data[shell_sink_count++] = *data++;
      if (shell_sink_count == sizeof(shell_sink_data)) ShellSinkFlush();
    }
    return;
  }
  if (shell_channel != channel && shell_length) ShellBreak();
  shell_channel = channel;
  while (n--) ShellChar(*data++);
}
static void ShellEmitLine(unsigned char channel, char* end) {
  *end++ = '\n';
  ShellEmit(channel, shell_text, end - shell_text);
}
static void ShellError(unsigned int id, unsigned char code) {
  shell_status = code;
  ShellEmitLine(COMMAND_STDERR, ModString(shell_text, id));
}
static char* ShellDate(char* end, unsigned int date, unsigned int time) {
  end = PutNumber(end, 1980 + (date >> 9)); *end++ = '-';
  end = PutNumber2(end, (date >> 5) & 15); *end++ = '-';
  end = PutNumber2(end, date & 31); *end++ = ' ';
  end = PutNumber2(end, time >> 11); *end++ = ':';
  return PutNumber2(end, (time >> 5) & 63);
}
static unsigned char ShellFold(unsigned char ch) { return ch >= 'a' && ch <= 'z' ? ch - 32 : ch; }
static unsigned char ShellSameName(const char* a, const char* b) {
  while (*a && ShellFold(*a) == ShellFold(*b)) { ++a; ++b; }
  return !*a && !*b;
}

static void ShellList(void) {
  char* end;
  FileEntry* entry = c->entry;
  if (ModDirectory(FS_DIR_OPEN, c->path, entry)) { ShellError(S_TERMINAL_DIRECTORY_ERROR, COMMAND_FAILURE); return; }
  while (1) {
    if (ModDirectory(state.options & TERMINAL_ALL ? FS_DIR_NEXT : FS_DIR_VISIBLE, 0, entry)) {
      ShellError(S_TERMINAL_ENTRY_ERROR, COMMAND_IO);
      break;
    }
    if (!entry->name[0]) break;
    if (ShellSameName(entry->name, shell_hidden)) continue;
    end = shell_text;
    if (state.options & TERMINAL_LONG) {
      *end++ = entry->dir ? 'd' : '-'; *end++ = ' ';
      end = PutNumber(end, entry->size); *end++ = ' ';
      if (entry->date) { end = ShellDate(end, entry->date, entry->time); *end++ = ' '; }
    }
    end = PutText(end, entry->name);
    if (entry->dir) *end++ = '/';
    ShellEmitLine(COMMAND_STDOUT, end);
  }
  ModDirectory(FS_DIR_CLOSE, 0, 0);
}

static void ShellStat(void) {
  FileEntry* entry = c->entry;
  unsigned char i;
  if (!*path) { // the root has no entry of its own
    for (i = 0; i < sizeof(FileEntry); ++i) ((unsigned char*)entry)[i] = 0;
    entry->dir = 1;
  }
  else if (!TerminalLookup(path)) { ShellError(S_TERMINAL_FILE_ERROR, COMMAND_FAILURE); return; }
  ShellEmitLine(COMMAND_STDOUT, ModString(shell_text, entry->dir ? S_TERMINAL_DIRECTORY : S_TERMINAL_FILE));
  ShellEmitLine(COMMAND_STDOUT, PutNumber(ModString(shell_text, S_TERMINAL_SIZE), entry->size));
  if (entry->date)
    ShellEmitLine(COMMAND_STDOUT, ShellDate(ModString(shell_text, S_TERMINAL_MODIFIED), entry->date, entry->time));
}

static unsigned char ShellRead(void) {
  shell_source.data = shell_chunk;
  shell_source.count = sizeof(shell_chunk);
  if (ModStream(STREAM_READ, &shell_source)) { ShellError(S_TERMINAL_READ_ERROR, COMMAND_IO); return 0; }
  return shell_source.done;
}
// cat/more copy bytes; head stops after ten lines (CR, LF or CRLF each).
static void ShellFile(unsigned char action) {
  unsigned long pos = 0, at;
  unsigned char got, i, n, ch, newlines = 0, cr = 0;
  char* end;
  shell_source.data = c->path;
  if (ModStream(STREAM_READ_OPEN, &shell_source)) { ShellError(S_TERMINAL_FILE_ERROR, COMMAND_FAILURE); return; }
  while ((got = ShellRead())) {
    if (action == TERMINAL_CAT) ShellEmit(COMMAND_STDOUT, shell_chunk, got);
    else if (action == TERMINAL_HEAD) {
      for (i = 0; i < got; ++i) {
        ch = shell_chunk[i];
        if (newlines == 10 && !(ch == '\n' && cr)) goto done;
        ShellEmit(COMMAND_STDOUT, shell_chunk + i, 1);
        if (ch == '\n' && cr) { cr = 0; continue; }
        cr = ch == '\r';
        if (ch == '\r' || ch == '\n') ++newlines;
      }
    }
    else for (i = 0; i < got; i += 4) { // hexdump: the console's rows
      n = got - i < 4 ? got - i : 4;
      end = shell_text;
      at = pos + i;
      for (ch = 4; ch--;) end = PutHex(end, ((unsigned char*)&at)[ch]);
      *end++ = ' '; *end++ = ' ';
      for (ch = 0; ch < 4; ++ch) {
        if (ch < n) end = PutHex(end, shell_chunk[i + ch]);
        else { *end++ = ' '; *end++ = ' '; }
        *end++ = ' ';
      }
      *end++ = ' ';
      for (ch = 0; ch < n; ++ch)
        *end++ = shell_chunk[i + ch] >= 32 && shell_chunk[i + ch] < 127 ? shell_chunk[i + ch] : '.';
      ShellEmitLine(COMMAND_STDOUT, end);
    }
    pos += got;
  }
done:
  ModStream(STREAM_CLOSE, &shell_source);
}

// The bounded ring of terminal_history.h, read with this page's own handle.
static void ShellHistory(void) {
  unsigned int count, next, index;
  unsigned char failed;
  Copy(c->path, TERMINAL_HISTORY_FILE); // paths in WRAM
  shell_source.data = c->path;
  failed = ModStream(STREAM_READ_OPEN, &shell_source);
  if (failed) { if (failed != 4 && failed != 5) ShellError(S_TERMINAL_READ_ERROR, COMMAND_IO); return; }
  shell_source.data = shell_text;
  shell_source.count = HISTORY_HEADER;
  if (ModStream(STREAM_READ, &shell_source) || shell_source.done != HISTORY_HEADER) goto failed;
  count = (unsigned char)shell_text[6] | (unsigned int)(unsigned char)shell_text[7] << 8;
  next = (unsigned char)shell_text[8] | (unsigned int)(unsigned char)shell_text[9] << 8;
  if (count > HISTORY_LIMIT || next >= HISTORY_LIMIT) goto failed;
  for (index = 0; index < count; ++index) {
    shell_source.position = HISTORY_HEADER + (unsigned int)(((next + HISTORY_LIMIT - count + index) & (HISTORY_LIMIT - 1)) * HISTORY_RECORD);
    shell_source.data = shell_text;
    shell_source.count = HISTORY_RECORD;
    if (ModStream(STREAM_SEEK, &shell_source) || ModStream(STREAM_READ, &shell_source) ||
        shell_source.done != HISTORY_RECORD || shell_text[TERMINAL_LINE]) goto failed;
    ShellEmitLine(COMMAND_STDOUT, shell_text + Length(shell_text));
  }
  ModStream(STREAM_CLOSE, &shell_source);
  return;
failed:
  ModStream(STREAM_CLOSE, &shell_source);
  ShellError(S_TERMINAL_READ_ERROR, COMMAND_IO);
}

// ModList reaches page 4, which this wide module borrows: read the folder raw.
static void ShellModules(void) {
  unsigned char i, found = 0;
  FileEntry* entry = c->entry;
  Copy(c->path, "/GBCSYS/MODULES");
  if (ModDirectory(FS_DIR_OPEN, c->path, entry)) { ShellError(S_TERMINAL_DIRECTORY_ERROR, COMMAND_FAILURE); return; }
  while (1) {
    if (ModDirectory(FS_DIR_NEXT, 0, entry)) { ShellError(S_TERMINAL_ENTRY_ERROR, COMMAND_IO); break; }
    if (!entry->name[0]) break;
    if (entry->dir) continue;
    for (i = 0; i < sizeof(module_catalog) / sizeof(module_catalog[0]); ++i) {
      if (!ShellSameName(entry->name, module_catalog[i].name)) continue;
      found = 1;
      ShellEmitLine(COMMAND_STDOUT, PutText(PutText(PutNumber(shell_text, module_catalog[i].id), " "), module_catalog[i].name));
      break;
    }
  }
  ModDirectory(FS_DIR_CLOSE, 0, 0);
  if (!found) ShellError(S_TERMINAL_NO_MODULES, COMMAND_FAILURE);
}

static void ShellHelp(void) {
  unsigned int id;
  for (id = S_TERMINAL_HELP_COMMANDS; id < S_TERMINAL_HELP_COMMANDS + 12; ++id)
    ShellEmitLine(COMMAND_STDOUT, ModString(shell_text, id));
  ShellEmitLine(COMMAND_STDOUT, ModString(shell_text, S_TERMINAL_HELP_TOOLS));
  ShellEmitLine(COMMAND_STDOUT, ModString(shell_text, S_TERMINAL_REMOVE_HELP));
  ShellEmitLine(COMMAND_STDOUT, ModString(shell_text, S_TERMINAL_HELP_REDIRECT));
}

// echo: its words, unquoted, with one space between them. Prepare left the
// command in the input (a redirection already cut off, $? already expanded).
static void ShellEcho(void) {
  const char* s = lines.input.text;
  char* d = shell_text;
  unsigned char quote = 0, ch, word = 0, active = 0;
  while ((ch = *s++)) {
    if (!quote && (ch == ' ' || ch == '\t')) {
      if (active) { active = 0; if (word > 1) *d++ = ' '; }
      continue;
    }
    if (!active) { active = 1; ++word; }
    if (ch == '\\' && quote != '\'') ch = *s++; // Parse checked a character follows
    else if (ch == '\'' || ch == '"') {
      if (!quote) { quote = ch; continue; }
      if (quote == ch) { quote = 0; continue; }
    }
    if (word > 1) *d++ = ch;
  }
  if (d > shell_text && !active && d[-1] == ' ') --d; // trailing blanks
  ShellEmitLine(COMMAND_STDOUT, d);
}

// source: the file's lines run as typed ones (TerminalScriptNext gives the
// history page each). The rest of the line that ran it waits in the record.
static void ShellSource(void) {
  unsigned char i;
  Window(TERMINAL_BLOCK); // Prepare's parse cleared state.options: the record has it
  if (WINDOW[TERMINAL_REDIRECT_OFFSET + offsetof(TerminalRedirectState, mode)]) {
    ShellError(S_TERMINAL_REDIRECT_UNSUPPORTED, COMMAND_USAGE); return;
  }
  Window(FIND_BLOCK);
  if (WINDOW[SCRIPT_OFFSET]) { ShellError(S_TERMINAL_SCRIPT_NESTED, COMMAND_USAGE); return; }
  if (!*path || !TerminalLookup(path)) { ShellError(S_TERMINAL_FILE_ERROR, COMMAND_FAILURE); return; }
  if (c->entry->dir) { ShellError(S_TERMINAL_TOOL_DIRECTORY, COMMAND_FAILURE); return; }
  Window(FIND_BLOCK);
  for (i = 0; i < SCRIPT_REST - SCRIPT_OFFSET; ++i) WINDOW[SCRIPT_OFFSET + i] = 0; // line 0, offset 0
  WINDOW[SCRIPT_OFFSET] = 1;
  Copy((char*)WINDOW + SCRIPT_REST, lines.sequence);
  Copy((char*)WINDOW + SCRIPT_PATH, path);
  lines.sequence[0] = SCRIPT_MARK; lines.sequence[1] = 0;
}

// The running script's next line into the input, past blank lines and # ones.
// At its end, or an error, or with end set, the script stops: the input is
// empty and the rest of the line that ran it is the sequence again.
void TerminalScriptNext(BrowseContext* browser, unsigned char end) {
  unsigned long position;
  unsigned int number;
  unsigned char got, n, i, comment = 0;
  char* text = lines.input.text;
  c = browser;
  shell_redirected = shell_status = shell_length = shell_channel = shell_cr = 0;
  text[0] = 0; lines.input.length = 0;
  if (end) goto ended;
  Window(FIND_BLOCK);
  number = WINDOW[SCRIPT_LINE] | (unsigned int)WINDOW[SCRIPT_LINE + 1] << 8;
  for (i = 0; i < 4; ++i) ((unsigned char*)&position)[i] = WINDOW[SCRIPT_POSITION + i];
  Copy(shell_text, (char*)WINDOW + SCRIPT_PATH);
  shell_source.data = shell_text;
  if (ModStream(STREAM_READ_OPEN, &shell_source)) { ShellError(S_TERMINAL_FILE_ERROR, COMMAND_FAILURE); goto ended; }
  while (1) {
    shell_source.position = position;
    if (ModStream(STREAM_SEEK, &shell_source)) { ShellError(S_TERMINAL_READ_ERROR, COMMAND_IO); break; }
    if (!(got = ShellRead())) break; // its end, or a read error (reported)
    if (!comment) ++number;
    for (n = 0; n < got && shell_chunk[n] != '\n'; ++n);
    position += n + (n < got);
    for (i = 0; i < n && (shell_chunk[i] == ' ' || shell_chunk[i] == '\t'); ++i);
    // A comment may be longer than a chunk: skip to its newline.
    if (comment || (i < n && shell_chunk[i] == '#')) { comment = n == got; continue; }
    if (n && shell_chunk[n - 1] == '\r') --n;
    if (n > TERMINAL_LINE) {
      ShellEmitLine(COMMAND_STDERR, ModString(PutNumber(ModString(shell_text, S_PART(S_TERMINAL_SCRIPT_LONG, 0)), number),
        S_PART(S_TERMINAL_SCRIPT_LONG, 1)));
      shell_status = COMMAND_USAGE;
      break;
    }
    if (i >= n) continue;
    for (i = 0; i < n; ++i) text[i] = (unsigned char)shell_chunk[i] < 32 ? ' ' : shell_chunk[i];
    text[n] = 0; lines.input.length = n;
    ModStream(STREAM_CLOSE, &shell_source);
    Window(FIND_BLOCK);
    WINDOW[SCRIPT_LINE] = number; WINDOW[SCRIPT_LINE + 1] = number >> 8;
    for (i = 0; i < 4; ++i) WINDOW[SCRIPT_POSITION + i] = ((unsigned char*)&position)[i];
    return;
  }
  ModStream(STREAM_CLOSE, &shell_source);
ended:
  if (shell_status) state.last_status = shell_status;
  Window(FIND_BLOCK);
  WINDOW[SCRIPT_OFFSET] = 0;
  Copy(lines.sequence, (char*)WINDOW + SCRIPT_REST);
}

// action: Command()'s, checked by termtool.c; input: its resolved path or "".
unsigned char TerminalShell(TerminalCommandContext* request, unsigned char action, const char* input) {
  unsigned char i, error;
  ModuleCommand* cmd = &request->invocation;
  c = request->browser;
  Save(1);
  shell_sink_count = shell_sink_error = shell_redirected = shell_status = 0;
  shell_length = shell_channel = shell_cr = 0;
  shell_hidden[0] = 0;
  Copy(shell_text, input); // the other pages resolve into their own path (the same one natively)
  for (i = offsetof(TerminalCommandContext, invocation); i < sizeof(*request); ++i) ((unsigned char*)request)[i] = 0;
  cmd->version = COMMAND_VERSION; cmd->size = COMMAND_SIZE; cmd->id = COMMAND_SHELL;
  cmd->phase = COMMAND_SERVICE; cmd->output = cmd->diagnostic = COMMAND_CONSOLE;
  ++state.invocation;
  cmd->invocation[0] = state.invocation; cmd->invocation[1] = state.invocation >> 8;
  if (action == COMMAND_SOURCE) {
    Copy(path, shell_text);
    ShellSource();
    state.last_status = shell_status;
    Save(0);
    return 0;
  }
  Save(0);
  // The input can't be the output (cat a > a): it's the start's "manifest".
  if (!TerminalRedirectStart(request, shell_text, shell_hidden)) return TerminalRedirectFinish(request, shell_hidden);
  Save(1);
  shell_redirected = cmd->output == COMMAND_FILE ? COMMAND_STDOUT : cmd->diagnostic == COMMAND_FILE ? COMMAND_STDERR : 0;
  if (shell_redirected) {
    error = TerminalRedirectOpen(request, &shell_sink);
    if (error) {
      Save(0); TerminalRedirectFail(request, error); Save(1);
      goto finished;
    }
    shell_hidden[0] = '~'; shell_hidden[1] = 't'; // ~tHHHH.tmp, as termredirect.c names it
    for (i = 0; i < 4; ++i) {
      error = cmd->invocation[1 - (i >> 1)];
      error = (i & 1 ? error : error >> 4) & 15;
      shell_hidden[2 + i] = error < 10 ? error + '0' : error - 10 + 'a';
    }
    Copy(shell_hidden + 6, ".tmp");
  }
  Copy(path, shell_text);
  Copy(c->path, path);
  if (action == TERMINAL_LIST) ShellList();
  else if (action == TERMINAL_INFO) ShellStat();
  else if (action == COMMAND_HISTORY) ShellHistory();
  else if (action == TERMINAL_MODULES) ShellModules();
  else if (action == COMMAND_HELP) ShellHelp();
  else if (action == COMMAND_ECHO) ShellEcho();
  else if (action == COMMAND_PWD) {
    Copy(shell_text, state.cwd[0] ? (const char*)state.cwd : "/");
    ShellEmitLine(COMMAND_STDOUT, shell_text + Length(shell_text));
  }
  else ShellFile(action);
  if (shell_length) ShellBreak();
  if (shell_redirected) {
    ShellSinkFlush();
    error = ModStream(STREAM_CLOSE, &shell_sink);
    if (!shell_sink_error) shell_sink_error = error;
    if (shell_sink_error) { Save(0); TerminalRedirectFail(request, shell_sink_error); Save(1); }
  }
finished:
  shell_hidden[0] = 0; // an empty summary: these commands print none
  if (!cmd->status) cmd->status = shell_status;
  cmd->phase = COMMAND_DONE;
  state.last_status = cmd->status;
  Save(0);
  return TerminalRedirectFinish(request, shell_hidden);
}
