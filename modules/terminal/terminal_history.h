#ifndef FATPAK_TERMINAL_HISTORY_H
#define FATPAK_TERMINAL_HISTORY_H
// Bounded on-disk ring: FTH2, capacity/count/next (little-endian u16), then
// fixed 121-byte (HISTORY_RECORD) NUL-terminated command records. FTH1's were
// 41 bytes: such a file reads as no history, and the next command replaces it.
// Only one record and the header are changed per submit. Older commands are
// replaced without rewriting the file or allocating another growing log.
#if defined(TERMINAL_HISTORY_WRITER) || defined(HOST_TEST)
static void HistoryHeader(void) {
  line[0] = 'F'; line[1] = 'T'; line[2] = 'H'; line[3] = '2';
  line[4] = HISTORY_LIMIT & 255; line[5] = HISTORY_LIMIT >> 8;
  line[6] = state.history_count & 255; line[7] = state.history_count >> 8;
  line[8] = state.history_next & 255; line[9] = state.history_next >> 8;
}
#endif
#if !defined(TERMINAL_HISTORY_WRITER) || defined(TERMINAL_HISTORY_READER) || defined(HOST_TEST)
static void HistoryLoad(void) {
  unsigned char result, failed;
  state.history_valid = state.history_count = state.history_next = 0;
  result = OpenStream(TERMINAL_HISTORY_FILE, STREAM_READ_OPEN);
  if (result) {
    if (result != 4 && result != 5) { state.storage_error = 1; state.history_valid = 2; }
    return;
  }
  failed = Transfer(STREAM_READ, line, HISTORY_HEADER);
  if (ModStream(STREAM_CLOSE, &stream)) failed = 1;
  if (failed) { state.storage_error = 1; state.history_valid = 2; return; }
  if (line[0] != 'F' || line[1] != 'T' || line[2] != 'H') goto bad;
  if (line[3] == '1') return; // the old format: none
  if (line[3] != '2' || (unsigned char)line[4] != (HISTORY_LIMIT & 255) || (unsigned char)line[5] != HISTORY_LIMIT >> 8) {
bad:
    state.storage_error = 1;
    return;
  }
  state.history_count = (unsigned char)line[6] | (unsigned int)(unsigned char)line[7] << 8;
  state.history_next = (unsigned char)line[8] | (unsigned int)(unsigned char)line[9] << 8;
  if (state.history_count > HISTORY_LIMIT || state.history_next >= HISTORY_LIMIT) {
    state.history_count = state.history_next = 0;
    state.storage_error = 1;
    return;
  }
  state.history_valid = 1;
}
static unsigned char HistoryRead(unsigned int index, char* dest) {
  unsigned char failed;
  unsigned int slot = (state.history_next + HISTORY_LIMIT - state.history_count + index) % HISTORY_LIMIT;
  failed = OpenStream(TERMINAL_HISTORY_FILE, STREAM_READ_OPEN);
  if (!failed) {
    failed = SeekStream(HISTORY_HEADER + (unsigned int)(slot * HISTORY_RECORD)) ||
      Transfer(STREAM_READ, dest, HISTORY_RECORD);
    if (ModStream(STREAM_CLOSE, &stream)) failed = 1;
  }
  if (!failed) {
    if (dest[TERMINAL_LINE]) failed = 1;
    dest[TERMINAL_LINE] = 0;
  }
  if (failed) state.storage_error = 1;
  return !failed;
}
#endif
#if defined(TERMINAL_HISTORY_WRITER) || defined(HOST_TEST)
static void HistoryAppend(void) {
  unsigned char i, failed;
  if (!lines.input.length) return;
  if (state.history_valid == 2) { state.storage_error = 1; return; }
  failed = OpenStream(TERMINAL_HISTORY_FILE, state.history_valid ? STREAM_APPEND_OPEN : STREAM_REPLACE_OPEN);
  if (!failed) {
    for (i = lines.input.length; i < HISTORY_RECORD; ++i) lines.input.text[i] = 0; // the record's padding
    failed = SeekStream(HISTORY_HEADER + (unsigned int)(state.history_next * HISTORY_RECORD)) ||
      Transfer(STREAM_WRITE, lines.input.text, HISTORY_RECORD);
    if (!failed) {
      if (state.history_count < HISTORY_LIMIT) ++state.history_count;
      state.history_next = (state.history_next + 1) % HISTORY_LIMIT;
      HistoryHeader();
      failed = SeekStream(0) || Transfer(STREAM_WRITE, line, HISTORY_HEADER);
    }
    if (ModStream(STREAM_CLOSE, &stream)) failed = 1;
  }
  if (failed) state.storage_error = 1;
  else state.history_valid = 1;
}
#endif
#endif
