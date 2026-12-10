// Loose objects (git_module.h): the file through the inflater, its last 32 KiB of output in PSRAM
// (the arena's start) for the inflater's distances, the header parsed and the contents printed;
// or all of it kept in the arena (GIT_OBJECT_RAW: trees and commits to walk). On GIT.MOD's third
// page with git_inflate.c, so the per-byte calls stay on the page.
#include "git_module.h"

// The arena sits between the theme's text and the SGB file blocks.
typedef char GitArenaFree[THEME_JSON_BLOCK + THEME_JSON_BLOCKS <= GIT_WINDOW_BLOCK && GIT_WINDOW_BLOCK + GIT_ARENA_BLOCKS <= SGB_FILE_BLOCK &&
  (GitU32)GIT_ARENA_BLOCKS * 512 == GIT_ARENA_END ? 1 : -1];

#define STOP_INPUT 3 // the file ended early
#define STOP_DONE 4 // the header was all that was wanted
#define STOP_FORMAT 5 // not "<type> <size>\0"
#define HEADER_DONE 0xFF
#define NAME_AT 64 // a tree entry's name waits in git_text past the longest "<mode> <type> <id> "

unsigned char git_object_type;
GitU32 git_object_size;
unsigned int git_raw_at, git_raw_end, git_object_body;
static unsigned char chunk[64], chunk_at, chunk_got, mode, header, used, field;
static GitU32 out_at, body;
static char mode_text[8]; // a tree entry's mode
static unsigned char id_at;

unsigned char GitInByte(void) {
  if (chunk_at == chunk_got) {
    git_in.data = (const char*)chunk;
    git_in.count = sizeof(chunk);
    if (ModStream(STREAM_READ, &git_in) || !git_in.done) { git_inflate_error = STOP_INPUT; return 0; }
    chunk_got = (unsigned char)git_in.done;
    chunk_at = 0;
  }
  return chunk[chunk_at++];
}
// Where output byte at goes: the ring, or after git_raw_at.
static unsigned int Place(unsigned int at) {
  return mode == GIT_OBJECT_RAW ? git_raw_at + at : at & 0x7FFF;
}
unsigned char GitOutBack(unsigned int distance) {
  unsigned int p = Place((unsigned int)out_at - distance);
  Window(GIT_WINDOW_BLOCK + (p >> 9));
  return WINDOW[p & 511];
}

static const char* const types[] = {"blob", "tree", "commit", "tag"};
static unsigned char SameWord(const char* a, const char* b) {
  while (*a && *a == *b) { ++a; ++b; }
  return *a == *b;
}
// "<type> <size>" in git_text, its 0 just read.
static void Header(void) {
  char* s = git_text;
  unsigned char t;
  while (*s && *s != ' ') ++s;
  if (!*s) goto bad;
  *s++ = 0;
  for (t = 0; t < 4 && !SameWord(git_text, types[t]); ++t);
  if (t == 4 || !*s || (*s == '0' && s[1])) goto bad;
  git_object_type = t;
  git_object_size = 0;
  for (; *s; ++s) {
    if (*s < '0' || *s > '9' || git_object_size >= 429496729UL) goto bad;
    git_object_size = (git_object_size << 3) + (git_object_size << 1) + (unsigned char)(*s - '0');
  }
  header = HEADER_DONE;
  used = 0;
  git_object_body = git_raw_at + (unsigned int)out_at;
  if (mode < GIT_OBJECT_PRINT) git_inflate_error = STOP_DONE;
  return;
bad:
  git_inflate_error = STOP_FORMAT;
}

static void PrintLine(void) {
  git_text[used] = 0;
  GitPrint(git_text);
  used = 0;
}
// A tree entry, as git ls-tree shows it: "040000 tree <id> name".
static void Entry(void) {
  static const char* const kinds[] = {"blob ", "tree ", "commit "};
  char* d = git_text;
  const char* s;
  unsigned char n = 0, kind = mode_text[0] == '4' ? 1 : mode_text[0] == '1' && mode_text[1] == '6' ? 2 : 0;
  while (mode_text[n]) ++n;
  while (n++ < 6) *d++ = '0';
  for (s = mode_text; *s; ) *d++ = *s++;
  *d++ = ' ';
  for (s = kinds[kind]; *s; ) *d++ = *s++;
  GitHex(d, git_id);
  d[GIT_HEX_SIZE] = ' ';
  used = 6 + 1 + (kind == 2 ? 7 : 5) + GIT_HEX_SIZE + 1;
}
static void Tree(unsigned char byte) {
  if (field == 0) { // the mode, to its space
    if (byte == ' ') { mode_text[id_at] = 0; field = 1; id_at = 0; }
    else if (id_at < sizeof(mode_text) - 1) mode_text[id_at++] = byte;
    return;
  }
  if (field == 1) { // the name, to its 0 (kept in git_text past the used's start)
    if (!byte) { git_text[NAME_AT + id_at] = 0; field = 2; id_at = 0; }
    else if (id_at < sizeof(git_text) - 1 - NAME_AT) git_text[NAME_AT + id_at++] = byte;
    return;
  }
  git_id[id_at++] = byte;
  if (id_at < GIT_ID_SIZE) return;
  Entry();
  { const char* s = git_text + NAME_AT; while (*s) git_text[used++] = *s++; }
  PrintLine();
  field = id_at = 0;
}

void GitOutByte(unsigned char byte) {
  unsigned int p = Place((unsigned int)out_at);
  if (mode == GIT_OBJECT_RAW && (out_at >> 16 || (unsigned int)out_at >= git_raw_end - git_raw_at)) { git_inflate_error = STOP_FORMAT; return; }
  Window(GIT_WINDOW_BLOCK + (p >> 9));
  WINDOW[p & 511] = byte;
  ++out_at;
  if (header != HEADER_DONE) {
    if (header == sizeof(git_text) - 1) { git_inflate_error = STOP_FORMAT; return; }
    git_text[header++] = byte;
    if (!byte) Header();
    return;
  }
  ++body;
  if (mode != GIT_OBJECT_PRINT) return;
  if (git_object_type == GIT_TREE) { Tree(byte); return; }
  if (byte == '\r') return;
  if (byte == '\n') { PrintLine(); return; }
  git_text[used++] = byte == '\t' ? ' ' : byte;
  if (used == 128) PrintLine();
}

unsigned char GitObjectRead(const char* path, unsigned char how) {
  GitU32 size;
  unsigned char result;
  mode = how;
  header = used = field = id_at = 0;
  chunk_at = chunk_got = 0;
  out_at = body = 0;
  git_in.data = path;
  if (ModStream(STREAM_READ_OPEN, &git_in)) return GIT_OBJECT_MISSING;
  result = GitInflate(&size);
  if (ModStream(STREAM_CLOSE, &git_in) && !result) result = STOP_INPUT;
  if (result == STOP_DONE) return 0;
  if (result || header != HEADER_DONE || body != git_object_size) return GIT_OBJECT_BAD;
  if (used) PrintLine();
  return 0;
}
