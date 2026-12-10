// Exercise actual spool/history helpers with independent byte-addressed files.
#define main TerminalBaseMain
#define TERMINAL_STORAGE_TEST
#include "test_terminal.c"
#undef main
#include <stdlib.h>

typedef struct { unsigned char bytes[HISTORY_HEADER + HISTORY_LIMIT * HISTORY_RECORD + 200000]; unsigned long size, position; int exists, open; } Disk;
static Disk spool_disk, history_disk;
static Disk* active;
static unsigned char fail_op = 255, short_write;
unsigned char ModStream(unsigned char op, void* request) {
  static unsigned char scratch[512];
  if (op == STREAM_SCRATCH) { *(ModuleStream**)request=(ModuleStream*)scratch; return 0; }
  ModuleStream* io = request;
  if (op == fail_op) { if (op == STREAM_CLOSE && active) active->open = 0; return 1; }
  if (op <= STREAM_REPLACE_OPEN) {
    assert(!active || !active->open);
    active = !strcmp(io->data, TERMINAL_SPOOL) ? &spool_disk : &history_disk;
    if (op == STREAM_READ_OPEN && !active->exists) return 4;
    active->open = active->exists = 1;
    if (op == STREAM_REPLACE_OPEN) active->size = 0;
    active->position = op == STREAM_APPEND_OPEN ? active->size : 0;
    return 0;
  }
  assert(active && active->open);
  if (op == STREAM_CLOSE) { active->open = 0; return 0; }
  if (op == STREAM_SEEK) { active->position = io->position; return 0; }
  unsigned int n = io->count;
  if (op == STREAM_READ) {
    if (active->position >= active->size) n = 0;
    else if (n > active->size - active->position) n = active->size - active->position;
    memcpy((char*)io->data, active->bytes + active->position, n);
  }
  else {
    assert(op == STREAM_WRITE);
    if (short_write && n) --n;
    assert(active->position + n <= sizeof(active->bytes));
    memcpy(active->bytes + active->position, io->data, n);
    if (active->position + n > active->size) active->size = active->position + n;
  }
  active->position += n;io->done = n;return 0;
}
int main(void) {
  BrowseContext context = {0};c = &context;c->rows = rows = 16;c->stride = 40;
  assert(sizeof(state) <= 512);
  memset(&state, 0, sizeof(state));state.spool = 1;
  assert(!OpenStream(TERMINAL_SPOOL, STREAM_REPLACE_OPEN));assert(!ModStream(STREAM_CLOSE, &stream));
  for (unsigned i = 0; i < 2000; ++i) { snprintf(line, sizeof(line), "row %u", i);Print(line); }
  Save(0);assert(state.total == 2000 && state.saved == 2000 && state.count == 16 && spool_disk.size == 2000 * WIDTH);
  for (unsigned i = 0; i < 2000; ++i) {
    StoredRow(i);char expected[30];snprintf(expected, sizeof(expected), "row %u", i);assert(!strcmp(line, expected));
  }
  offset = 1985;Draw();assert(!strcmp(screen[0], "row 0"));
  offset = 0;Draw();assert(!strcmp(screen[0], "row 1985"));
  Run("clear");Draw();assert(!strcmp(screen[0], "> ") && state.total == 2001);
  offset = 1986;Draw();assert(!strcmp(screen[0], "row 0"));
  fail_op = STREAM_READ;StoredRow(0);assert(!*line && state.storage_error);
  fail_op = 255;state.storage_error = 0;
  HistoryLoad();assert(!state.history_count && !state.history_valid);
  // An FTH1 file (40-character records) reads as none, and the first command replaces it.
  memcpy(history_disk.bytes, "FTH1\x80\0\x05\0\x05\0", HISTORY_HEADER);history_disk.size = HISTORY_HEADER + 5 * 41;history_disk.exists = 1;
  HistoryLoad();assert(!state.history_count && !state.history_valid && !state.storage_error);
  FieldSet(&lines.input, "first", 5);HistoryAppend();
  assert(!state.storage_error && history_disk.size == HISTORY_HEADER + HISTORY_RECORD && !memcmp(history_disk.bytes, "FTH2", 4));
  memset(&state, 0, sizeof(state));HistoryLoad();assert(state.history_count == 1 && HistoryRead(0, words) && !strcmp(words, "first"));
  memset(&state, 0, sizeof(state));history_disk.size = 0;history_disk.exists = 0;
  for (unsigned i = 0; i < HISTORY_LIMIT + 37; ++i) {
    snprintf(words, sizeof(words), "cmd %u", i);FieldSet(&lines.input, words, strlen(words));HistoryAppend();
  }
  assert(history_disk.size == HISTORY_HEADER + HISTORY_LIMIT * HISTORY_RECORD && state.history_count == HISTORY_LIMIT);
  memset(&state, 0, sizeof(state));HistoryLoad();assert(state.history_count == HISTORY_LIMIT && state.history_valid);
  for (unsigned i = 0; i < HISTORY_LIMIT; ++i) {
    assert(HistoryRead(i, words));char expected[30];snprintf(expected, sizeof(expected), "cmd %u", i + 37);assert(!strcmp(words, expected));
  }
  // Cancelling/erasing a recalled line starts navigation at the newest entry.
  FieldSet(&lines.input, "", 0);state.recalled = 0;Save(0);
  TerminalCommandContext request = {0};request.browser = c;request.command = TERMINAL_HISTORY_UP;
  ToolMain(&request);Save(1);assert(!strcmp(lines.input.text, "cmd 164"));
  FieldSet(&lines.input, "", 0);Save(0);request.command = TERMINAL_HISTORY_DOWN;
  ToolMain(&request);Save(1);assert(!lines.input.length && state.recalled == state.history_count);
  // A whole TERMINAL_LINE round-trips through its record and back to the prompt.
  { char full[TERMINAL_LINE + 1]; for (int i = 0; i < TERMINAL_LINE; ++i) full[i] = 'a' + i % 26; full[TERMINAL_LINE] = 0;
    FieldSet(&lines.input, full, TERMINAL_LINE);HistoryAppend();
    assert(HistoryRead(state.history_count - 1, words) && !strcmp(words, full));
    FieldSet(&lines.input, "", 0);state.recalled = state.history_count;Save(0);request.command = TERMINAL_HISTORY_UP;
    ToolMain(&request);Save(1);assert(lines.input.length == TERMINAL_LINE && !strcmp(lines.input.text, full)); }
  unsigned long retained = history_disk.size;
  fail_op = STREAM_READ_OPEN;HistoryLoad();assert(state.history_valid == 2 && state.storage_error);
  FieldSet(&lines.input, "blocked", 7);HistoryAppend();assert(history_disk.size == retained);
  fail_op = 255;state.storage_error = 0;HistoryLoad();assert(state.history_count == HISTORY_LIMIT);
  // A failed/short write or close must be visible, never reported as saved.
  fail_op = STREAM_WRITE;FieldSet(&lines.input, "failed", 6);HistoryAppend();assert(state.storage_error);
  fail_op = 255;state.storage_error = 0;short_write = 1;HistoryAppend();assert(state.storage_error);
  short_write = 0;state.storage_error = 0;fail_op = STREAM_CLOSE;HistoryAppend();assert(state.storage_error);
  fail_op = 255;state.storage_error = 0;
  memset(&state, 0, sizeof(state));state.spool = 1;state.saved = 0;Print("last cached row");
  fail_op = STREAM_WRITE;Flush();assert(!state.spool && state.storage_error && state.saved == 0);
  assert(!strcmp(Slot((state.next + LINES - 1) & (LINES - 1)), "last cached row"));
  puts("Terminal full-session spool, old-row retrieval, clear, persistent history, retention and I/O errors passed");
}
