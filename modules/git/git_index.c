// The index and the working tree (git_module.h), on GIT.MOD's fourth page with the commands that
// use them most (git_add.c).
//
// .git/index is read as a stream, an entry at a time (version 2 or 3 without extended entries;
// unmerged entries and required extensions are refused). Optional extensions (TREE, ...) are
// skipped: whoever rewrites the index drops them, which Git allows.
//
// The walk lists a folder into the arena as 128-byte records (name, folder, size, FAT date and
// time, next) linked in Git's order as they arrive (a folder sorts as name/), so a depth-first walk
// meets paths in the index's order. A folder's records go after its parent's; 256 fit. Each item
// is checked against the ignore patterns (git_ignore.c) as it comes.
#include "git_module.h"

#define in git_work.in
#define entry git_work.entry
#define walk git_work.walker

char* GitCopy(char* d, const char* s) {
  while ((*d = *s++)) ++d;
  return d;
}
unsigned char GitLength(const char* s) {
  const char* e = s;
  while (*e) ++e;
  return (unsigned char)(e - s);
}
unsigned char GitEqual(const char* a, const char* b) {
  while (*a && *a == *b) { ++a; ++b; }
  return *a == *b;
}
static unsigned char Fold(unsigned char ch) { return ch >= 'A' && ch <= 'Z' ? ch + 32 : ch; }

// The index.

// n bytes of the index into d (0: skipped). 1 if it ended first.
static unsigned char In(unsigned char* d, GitU32 n) {
  in.used += n;
  while (n) {
    if (in.at == in.got) {
      in.s.data = (const char*)in.chunk;
      in.s.count = sizeof(in.chunk);
      if (ModStream(STREAM_READ, &in.s) || !in.s.done) return 1;
      in.got = (unsigned char)in.s.done;
      in.at = 0;
    }
    if (d) *d++ = in.chunk[in.at];
    ++in.at;
    --n;
  }
  return 0;
}
static GitU32 Be32(const unsigned char* p) {
  return (GitU32)p[0] << 24 | (GitU32)p[1] << 16 | (unsigned int)p[2] << 8 | p[3];
}

unsigned char GitIndexOpen(void) {
  unsigned char h[12], error;
  in.at = in.got = in.open = 0;
  in.left = in.used = 0;
  GitCopy(GitCopy(git_other, git_dir), "/index");
  in.s.data = git_other;
  if ((error = ModStream(STREAM_READ_OPEN, &in.s))) return error == 4 ? 0 : GIT_INDEX_READ;
  in.open = 1;
  if (In(h, 12)) return GIT_INDEX_BAD;
  if (h[0] != 'D' || h[1] != 'I' || h[2] != 'R' || h[3] != 'C' || h[4] || h[5] || h[6] || (h[7] != 2 && h[7] != 3)) return GIT_INDEX_BAD;
  in.left = Be32(h + 8);
  return 0;
}

// Past the entries: extensions (4-letter name, 32-bit size, data), then the 20-byte checksum.
// A name that doesn't start with a capital is one Git requires readers to understand.
static unsigned char Extensions(void) {
  unsigned char h[8];
  GitU32 left = StreamSize(&in.s) - in.used, n;
  while (left > GIT_ID_SIZE) {
    if (left < GIT_ID_SIZE + 8 || In(h, 8) || h[0] < 'A' || h[0] > 'Z') return GIT_INDEX_BAD;
    n = Be32(h + 4);
    if (n > left - GIT_ID_SIZE - 8 || In(0, n)) return GIT_INDEX_BAD;
    left -= 8 + n;
  }
  return left == GIT_ID_SIZE ? 0 : GIT_INDEX_BAD;
}

unsigned char GitIndexNext(void) {
  unsigned int n;
  if (!in.left) return in.open ? Extensions() : 0;
  --in.left;
  in.entry_at = in.used;
  if (In(entry.stat, 62)) return GIT_INDEX_BAD;
  if (entry.flags[0] & 0x70) return GIT_INDEX_BAD; // extended (version 3), or a merge's stage
  n = (unsigned int)(entry.flags[0] & 0x0F) << 8 | entry.flags[1];
  if (n >= PATH_SIZE || !n || In((unsigned char*)entry.path, n)) return GIT_INDEX_BAD;
  entry.path[n] = 0;
  return In(0, 8 - ((62 + n) & 7)) ? GIT_INDEX_BAD : 1; // 1 to 8 NULs to a multiple of 8
}

void GitIndexClose(void) {
  if (in.open) ModStream(STREAM_CLOSE, &in.s);
  in.open = 0;
}

// The walk.

static unsigned char* Record(unsigned int i) {
  Window(GIT_WINDOW_BLOCK + (i >> 2));
  return WINDOW + ((i & 3) << 7);
}
#define RECORDS 256 // [0, 32 KiB) of the arena
#define END 0xFFFF
#define R_DIR 65
#define R_SIZE 66
#define R_DATE 70
#define R_TIME 72
#define R_NEXT 74
static unsigned int Get16(const unsigned char* p) { return p[0] | (unsigned int)p[1] << 8; }
static void Set16(unsigned char* p, unsigned int v) { p[0] = (unsigned char)v; p[1] = (unsigned char)(v >> 8); }
#define RecordNext(r) Get16((r) + R_NEXT)

// Git's order between a name and a record's: a folder's as if it ended in '/'.
static signed char Order(const char* a, unsigned char a_dir, const unsigned char* r) {
  const unsigned char* b = r;
  unsigned char x, y, b_dir = r[R_DIR];
  for (;; ++a, ++b) {
    x = *a ? (unsigned char)*a : a_dir ? '/' : 0;
    y = *b ? *b : b_dir ? '/' : 0;
    if (x != y) return x < y ? -1 : 1;
    if (!*a) return 0;
  }
}
static unsigned char SameName(const char* a, const char* b) { // any case: FAT's
  while (*a && Fold(*a) == Fold(*b)) { ++a; ++b; }
  return !*a && !*b;
}

// folder/.gitignore's patterns, for the folder in walk.path, n long.
static void LoadIgnore(unsigned char n) {
  unsigned char i;
  if (n > GIT_NAME_SIZE - 12) return;
  for (i = 0; i < n; ++i) git_other[i] = walk.path[i];
  GitCopy(git_other + n, "/.gitignore");
  GitIgnoreLoad(git_other, n + 1 - walk.root);
}

// The folder in walk.path, listed into records from first; frame depth gets them (its .gitignore
// first, unless the folder is ignored: nothing in it can be un-ignored). In the
// repository's top folder .git is skipped; any nested folder with a .git is another repository,
// left out (empty). only: that name alone.
static unsigned char List(unsigned int first, const char* only) {
  FileEntry* e = git_entry;
  GitWalkFrame* f = &walk.frame[walk.depth];
  unsigned int i = first, p, previous, head = END;
  unsigned char* r;
  unsigned char top = GitLength(walk.path) + 1 == walk.root, nested = 0;
  f->pats = walk.pats;
  if (!f->ignored) LoadIgnore(GitLength(walk.path));
  if (ModDirectory(FS_DIR_OPEN, walk.path, 0)) return GIT_WALK_ERROR;
  while (!ModDirectory(FS_DIR_NEXT, 0, e) && e->name[0]) {
    if (e->name[0] == '.' && (e->name[1] == 'g' || e->name[1] == 'G') && SameName(e->name, ".git")) {
      if (!top) nested = 1;
      continue;
    }
    if (only && !SameName(e->name, only)) continue;
    if (i == RECORDS) { ModDirectory(FS_DIR_CLOSE, 0, 0); return GIT_WALK_FULL; }
    previous = END;
    for (p = head; p != END; p = RecordNext(r)) {
      r = Record(p);
      if (Order(e->name, e->dir, r) < 0) break;
      previous = p;
    }
    r = Record(i);
    GitCopy((char*)r, e->name);
    r[R_DIR] = e->dir;
    *(GitU32*)(r + R_SIZE) = e->size;
    Set16(r + R_DATE, e->date);
    Set16(r + R_TIME, e->time);
    Set16(r + R_NEXT, p);
    if (previous == END) head = i;
    else Set16(Record(previous) + R_NEXT, i);
    ++i;
  }
  ModDirectory(FS_DIR_CLOSE, 0, 0);
  walk.nested = nested;
  f->cur = nested ? END : head;
  f->top = nested ? first : i;
  f->n = GitLength(walk.path);
  return 0;
}

// info/exclude, then the .gitignore of each folder above the walk's, each checked in turn.
unsigned char GitWalkStart(const char* folder, const char* only) {
  unsigned char n, i, j;
  char c;
  walk.depth = 0;
  GitCopy(walk.path, folder);
  if (only) walk.path[only - folder - 1] = 0; // only is folder's last name
  walk.pats = GIT_IGNORE_AT;
  walk.ignored = 0;
  GitCopy(GitCopy(git_other, git_dir), "/info/exclude");
  GitIgnoreLoad(git_other, 0);
  n = GitLength(walk.path);
  for (i = walk.root - 1; i < n && !walk.ignored; i = j) {
    LoadIgnore(i);
    for (j = i + 1; walk.path[j] && walk.path[j] != '/'; ++j);
    c = walk.path[j];
    walk.path[j] = 0;
    walk.dir = 1;
    walk.ignored = GitIgnored();
    walk.path[j] = c;
  }
  walk.frame[0].ignored = walk.ignored;
  return List(0, only);
}

unsigned char GitWalkNext(void) {
  GitWalkFrame* f;
  unsigned char* r;
  unsigned char n;
  unsigned int i;
  for (;;) {
    f = &walk.frame[walk.depth];
    walk.path[f->n] = 0;
    if (f->cur != END) break;
    if (!walk.depth) return 0;
    walk.pats = f->pats;
    --walk.depth;
  }
  r = Record(f->cur);
  f->cur = RecordNext(r);
  n = f->n;
  i = n + 1 + GitLength((const char*)r);
  if (i >= walk.root + PATH_SIZE || i >= sizeof(walk.path)) return GIT_WALK_FULL; // its repository path must fit the index's
  walk.path[n] = '/';
  GitCopy(walk.path + n + 1, (const char*)r);
  walk.dir = r[R_DIR];
  walk.size = *(GitU32*)(r + R_SIZE);
  walk.date = Get16(r + R_DATE);
  walk.time = Get16(r + R_TIME);
  walk.ignored = f->ignored || (walk.pats != GIT_IGNORE_AT && GitIgnored());
  return 1;
}

unsigned char GitWalkDescend(void) {
  unsigned int top = walk.frame[walk.depth].top;
  if (walk.depth == GIT_WALK_DEPTH - 1) return GIT_WALK_FULL;
  ++walk.depth;
  walk.frame[walk.depth].ignored = walk.ignored;
  return List(top, 0);
}

void GitWalkUp(unsigned char depth) {
  if (walk.depth <= depth) return;
  walk.pats = walk.frame[depth + 1].pats;
  walk.depth = depth;
}

signed char GitAgainst(const char* t) {
  const char* d = GitWalkPath();
  unsigned char x, y;
  for (; *t && *t == *d; ++t, ++d);
  x = *t;
  y = *d ? *d : walk.dir ? '/' : 0;
  if (x == y) return x ? 2 : 0;
  return x < y ? -1 : 1;
}

// FAT's date (years from 1980, month, day) and time (hours, minutes, seconds / 2).
GitU32 GitFatTime(unsigned int date, unsigned int time) {
  return GitUnixTime(1980 + (date >> 9), (date >> 5) & 15, date & 31, time >> 11, (time >> 5) & 63, (time & 31) << 1);
}
static void PutBe32(unsigned char* p, GitU32 v) {
  p[0] = (unsigned char)(v >> 24);
  p[1] = (unsigned char)(v >> 16);
  p[2] = (unsigned char)(v >> 8);
  p[3] = (unsigned char)v;
}
static unsigned char Same4(const unsigned char* a, const unsigned char* b) {
  return a[0] == b[0] && a[1] == b[1] && a[2] == b[2] && a[3] == b[3];
}
unsigned char GitStatChanged(void) {
  unsigned char b[4];
  PutBe32(b, walk.size);
  if (!Same4(b, entry.stat + GIT_STAT_SIZE)) return 1;
  PutBe32(b, GitFatTime(walk.date, walk.time));
  return !Same4(b, entry.stat + GIT_STAT_MTIME) ? 2 : 0;
}
// stat for the walk's item: an index entry's times, size and (unless keep) mode.
void GitStatSet(unsigned char* stat, unsigned char keep) {
  GitU32 t = GitFatTime(walk.date, walk.time);
  unsigned char i;
  if (!keep) {
    for (i = 0; i < 40; ++i) stat[i] = 0;
    PutBe32(stat + GIT_STAT_MODE, 0100644);
  }
  for (i = 4; i < 8; ++i) stat[i] = stat[8 + i] = 0; // nanoseconds
  PutBe32(stat, t);
  PutBe32(stat + GIT_STAT_MTIME, t);
  PutBe32(stat + GIT_STAT_SIZE, walk.size);
}

#define chunk ((unsigned char*)git_text) // 64 of its bytes
unsigned char GitBlob(unsigned char write) {
  git_in.data = walk.path;
  if (ModStream(STREAM_READ_OPEN, &git_in)) return 1;
  if (GitWriteStart(GIT_BLOB, StreamSize(&git_in), write)) { ModStream(STREAM_CLOSE, &git_in); return 1; }
  while (!git_io_error) {
    git_in.data = (const char*)chunk;
    git_in.count = 64;
    if (ModStream(STREAM_READ, &git_in)) git_io_error = 1;
    else if (!git_in.done) break;
    else GitWriteData(chunk, git_in.done);
  }
  if (ModStream(STREAM_CLOSE, &git_in)) git_io_error = 1;
  return GitWriteEnd();
}
#undef chunk

#undef in
#undef entry
#undef walk
#undef END
