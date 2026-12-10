// A commit's message (git_module.h), on GIT.MOD's third page: -m's text or -F's file into the
// arena from GIT_MESSAGE_AT, cleaned up as Git does when no editor runs (--cleanup=whitespace):
// each line's trailing whitespace cut, blank lines at the start and the end dropped, a run of
// them kept as one, every line ended with a newline. # lines stay (they're only comments when
// an editor wrote the message).
#include "git_module.h"

unsigned int git_message_end;
static unsigned int message_out, message_line, message_kept; // the end; the line's start; past its last non-blank
static unsigned char message_blank, message_full; // the last line written was blank; it didn't fit

static void MessagePut(unsigned char b) {
  if (message_out == GIT_ARENA_END) { message_full = 1; return; }
  Window(GIT_WINDOW_BLOCK + (message_out >> 9));
  WINDOW[message_out & 511] = b;
  ++message_out;
}
static void MessageByte(unsigned char b) {
  if (b != '\n') {
    MessagePut(b);
    if (b != ' ' && b != '\t' && b != '\r' && b != '\v' && b != '\f') message_kept = message_out;
    return;
  }
  message_out = message_kept;
  if (message_out != message_line) { MessagePut('\n'); message_blank = 0; }
  else if (message_out != GIT_MESSAGE_AT && !message_blank) { MessagePut('\n'); message_blank = 1; }
  message_line = message_kept = message_out;
}

unsigned int GitMessage(const char* typed, unsigned char file) {
  unsigned char i;
  message_out = message_line = message_kept = GIT_MESSAGE_AT;
  message_blank = message_full = 0;
  git_io_error = 0;
  if (!file) while (*typed) MessageByte(*typed++);
  else {
    git_in.data = typed;
    if (ModStream(STREAM_READ_OPEN, &git_in)) return S_TERMINAL_FILE_ERROR;
    for (;;) {
      git_in.data = git_text;
      git_in.count = 64;
      if (ModStream(STREAM_READ, &git_in)) { git_io_error = 1; break; }
      if (!git_in.done) break;
      for (i = 0; i < (unsigned char)git_in.done; ++i) MessageByte(git_text[i]);
    }
    ModStream(STREAM_CLOSE, &git_in);
  }
  MessageByte('\n'); // the last line's end (a line with nothing is dropped)
  if (message_blank) --message_out;
  if (message_full) return S_GIT_MESSAGE_LONG;
  if (git_io_error) return S_TERMINAL_READ_ERROR;
  if (message_out == GIT_MESSAGE_AT) return S_GIT_EMPTY_MESSAGE;
  git_message_end = message_out;
  return 0;
}
