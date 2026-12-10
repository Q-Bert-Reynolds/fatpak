// status's refresh of the index (git_module.h), on GIT.MOD's second page (the fifth is full): an
// entry whose file's time alone changed, its contents the same, gets the new time, so the file
// isn't hashed again next time, as Git's status does.
//
// The entries go down from GIT_LIST_END (status's untracked lines come up to meet them): the
// offset in the index and the new time, both big-endian. Then they're written in place over the
// entries' ctime and mtime (nanoseconds 0), and the checksum is zeroed as add writes it
// (notes/GIT.md): no new index. A failure leaves the entries to be hashed again.
#include "git_module.h"

#define walk git_work.walker
unsigned int git_fresh;
unsigned int* git_kept_end;

static unsigned char FreshByte(unsigned int at) {
  Window(GIT_WINDOW_BLOCK + (at >> 9));
  return WINDOW[at & 511];
}
static void FreshPut(unsigned int at, unsigned char b) {
  Window(GIT_WINDOW_BLOCK + (at >> 9));
  WINDOW[at & 511] = b;
}

void GitFresh(void) {
  GitU32 t = GitFatTime(walk.date, walk.time);
  const unsigned char* p = (const unsigned char*)&git_work.in.entry_at; // little-endian, both builds
  unsigned char i;
  if (*git_kept_end + 8 > git_fresh) return; // full: hashed again next time
  for (i = 0; i < 4; ++i) FreshPut(--git_fresh, p[i]);
  for (p = (const unsigned char*)&t, i = 0; i < 4; ++i) FreshPut(--git_fresh, p[i]);
}

void GitRefresh(void) {
  unsigned char b[16], i;
  unsigned char* at = (unsigned char*)&git_out.position;
  char* d = git_other;
  const char* s = git_dir;
  while ((*d = *s++)) ++d;
  for (s = "/index"; (*d++ = *s++););
  git_out.data = git_other;
  if (ModStream(STREAM_APPEND_OPEN, &git_out)) return;
  for (i = 0; i < 16; ++i) b[i] = 0;
  git_out.data = (const char*)b;
  git_out.position = StreamSize(&git_out) - GIT_ID_SIZE;
  git_out.count = 16;
  if (!ModStream(STREAM_SEEK, &git_out) && !ModStream(STREAM_WRITE, &git_out)) {
    git_out.count = 4;
    ModStream(STREAM_WRITE, &git_out);
  }
  while (git_fresh < GIT_LIST_END) {
    for (i = 0; i < 4; ++i) b[i] = b[8 + i] = FreshByte(git_fresh++);
    for (i = 4; i--;) at[i] = FreshByte(git_fresh++); // little-endian
    git_out.count = 16;
    if (ModStream(STREAM_SEEK, &git_out) || ModStream(STREAM_WRITE, &git_out)) break;
  }
  ModStream(STREAM_CLOSE, &git_out);
}

#undef walk
