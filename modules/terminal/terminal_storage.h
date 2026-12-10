#ifndef FATPAK_TERMINAL_STORAGE_H
#define FATPAK_TERMINAL_STORAGE_H
#include "../lib/stream.h"
#define TERMINAL_SPOOL "/GBCSYS/TERM.TMP"
#define TERMINAL_HISTORY_FILE "/GBCSYS/HISTORY.DAT"
#define HISTORY_LIMIT 128
#define HISTORY_RECORD (TERMINAL_LINE + 1)
#define HISTORY_HEADER 10

static ModuleStream* stream_buffer;
#define stream (*stream_buffer)
static unsigned char Transfer(unsigned char op, const char* data, unsigned char length) {
  unsigned char i, result;
  char* work = (char*)(stream_buffer + 1);
  stream.data = work;
  stream.count = length;
  if (op == STREAM_WRITE) for (i = 0; i < length; ++i) work[i] = data[i];
  result = ModStream(op, &stream);
  if (!result && op == STREAM_READ)
    for (i = 0; i < length && i < stream.done; ++i) ((char*)data)[i] = work[i];
  return result || stream.done != length;
}
static unsigned char OpenStream(const char* name, unsigned char mode) {
  ModuleStream* work;
  ModStream(STREAM_SCRATCH, &work);
  stream_buffer = work;
  stream.data = (char*)(stream_buffer + 1);
  Copy((char*)stream.data, name);
  return ModStream(mode, &stream);
}
static unsigned char SeekStream(unsigned long pos) {
  stream.position = pos;
  return ModStream(STREAM_SEEK, &stream);
}
// Cache rows are written in order before any unsaved row can be overwritten.
// A failed spool falls back to the cache and reports the failure in the footer.
static void Flush(void) {
  unsigned char i, failed, pending, slot;
  char* p;
  if (!state.spool || state.saved == state.total) return;
  failed = OpenStream(TERMINAL_SPOOL, STREAM_APPEND_OPEN);
  if (!failed) {
    pending = (unsigned char)(state.total - state.saved);
    slot = (unsigned char)state.saved;
    while (pending--) {
      p = Slot(slot & (LINES - 1));
      ++slot;
      for (i = 0; i < WIDTH; ++i) piece[i] = p[i];
      if (Transfer(STREAM_WRITE, piece, WIDTH)) { failed = 1; break; }
    }
    if (ModStream(STREAM_CLOSE, &stream)) failed = 1;
  }
  if (failed) { state.spool = 0; state.storage_error = 1; }
  else state.saved = state.total;
}
// Older rows are fetched on demand; the most recent sixteen stay in PSRAM.
#if defined(TERMINAL_PROMPT) || defined(TERMINAL_READER)
static void StoredRow(unsigned long index) {
  unsigned char i;
  const char* p;
#ifdef TERMINAL_PROMPT
  unsigned char failed;
  if (state.spool && index < state.total - state.count) {
    failed = OpenStream(TERMINAL_SPOOL, STREAM_READ_OPEN);
    if (!failed) {
      failed = SeekStream(index << 6) || Transfer(STREAM_READ, line, WIDTH);
      if (ModStream(STREAM_CLOSE, &stream)) failed = 1;
    }
    line[WIDTH] = 0;
    if (failed) { line[0] = 0; state.storage_error = 1; }
    return;
  }
  if (state.spool) p = Slot((unsigned char)index & (LINES - 1));
  else
#endif
    p = Slot((state.next + LINES - state.count + (unsigned char)index) & (LINES - 1));
  for (i = 0; i < WIDTH; ++i) line[i] = p[i];
  line[WIDTH] = 0;
}
#endif
#endif
