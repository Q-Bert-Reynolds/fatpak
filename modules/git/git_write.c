// Making an object (git_module.h): its header and bytes are hashed for the ID and, when it's
// written, framed as zlib stored blocks into objects/tmp_obj, which End then names
// objects/xx/yyyy... (an object already there is the same bytes: the new file goes). On GIT.MOD's
// second page with git_core.c, so hashing a file costs one page call per chunk.
#include "git_module.h"

#define hb (*(GitWriteBuffers*)&git_inflate_tables)
unsigned char git_io_error;
static unsigned char writing;

static char* Append(char* d, const char* s) {
  while ((*d = *s++)) ++d;
  return d;
}
char* GitObjectName(void) {
  char* d = Append(Append(git_other, git_dir), "/objects/");
  *d++ = git_hex[0];
  *d++ = git_hex[1];
  *d++ = '/';
  Append(d, git_hex + 2);
  return git_other;
}

static void Write(const unsigned char* data, unsigned int n) {
  git_out.data = (const char*)data;
  git_out.count = n;
  if (ModStream(STREAM_WRITE, &git_out) || git_out.done != n) git_io_error = 1;
}

unsigned char GitWriteStart(unsigned char type, GitU32 size, unsigned char write) {
  unsigned char n;
  git_io_error = 0;
  writing = write;
  n = GitHeader((char*)hb.header, type, size);
  GitSha1Start(&hb.sha);
  if (writing) {
    Append(Append(git_lock, git_dir), "/objects/tmp_obj");
    git_out.data = git_lock;
    if (ModStream(STREAM_REPLACE_OPEN, &git_out)) return 1;
    GitZlibStart(&hb.adler, hb.zlib);
    Write(hb.zlib, GIT_ZLIB_HEADER);
    hb.remaining = size + n;
    hb.block_left = 0;
  }
  GitWriteData(hb.header, n);
  return 0;
}

void GitWriteData(const unsigned char* data, unsigned int n) {
  unsigned int k;
  GitSha1Add(&hb.sha, data, n);
  if (!writing) return;
  while (n) {
    if (!hb.block_left) {
      hb.block_left = hb.remaining > 65535UL ? 65535U : (unsigned int)hb.remaining;
      if (!hb.block_left) { git_io_error = 1; return; } // more bytes than the size said
      GitStoredHeader(hb.zlib, hb.block_left);
      Write(hb.zlib, GIT_STORED_HEADER);
    }
    k = n < hb.block_left ? n : hb.block_left;
    GitAdler(&hb.adler, data, k);
    Write(data, k);
    data += k;
    n -= k;
    hb.block_left -= k;
    hb.remaining -= k;
  }
}

unsigned char GitWriteEnd(void) {
  unsigned char error;
  char* slash;
  GitSha1End(&hb.sha, git_id);
  GitHex(git_hex, git_id);
  if (!writing) return git_io_error;
  if (hb.remaining) git_io_error = 1; // fewer bytes than the size said
  GitZlibEnd(hb.adler, hb.zlib);
  Write(hb.zlib, GIT_ZLIB_END);
  if (ModStream(STREAM_CLOSE, &git_out)) git_io_error = 1;
  if (git_io_error) return 1;
  // objects/xx, then the object's name in it.
  for (slash = GitObjectName(); *slash; ++slash);
  slash -= GIT_HEX_SIZE - 1;
  *slash = 0;
  git_out.data = git_other;
  if ((error = ModStream(STREAM_MKDIR, &git_out)) && error != 8) return 1;
  *slash = '/';
  git_out.data = git_lock;
  StreamRenameTo(&git_out, git_other);
  if ((error = ModStream(STREAM_RENAME, &git_out))) {
    if (error != 8 || ModStream(STREAM_UNLINK, &git_out)) return 1;
  }
  return 0;
}
