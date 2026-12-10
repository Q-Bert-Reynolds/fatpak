// .gitignore and .git/info/exclude (git_module.h), on GIT.MOD's second page.
//
// Patterns are a stack in the arena from GIT_IGNORE_AT to git_work.walker.pats: info/exclude
// first, then each open folder's .gitignore, the deepest last. Each is its text, then its length,
// flags and base (where the item's path, from the repository, is relative to the .gitignore's
// folder). The walk loads a folder's file when it lists the folder and drops its patterns when it
// leaves; GitIgnored checks the walk's item, the last matching pattern deciding, as in Git.
//
// Patterns follow gitignore(5): # comments, ! negates, a trailing / matches folders only, a
// slash anywhere else ties the pattern to its folder (otherwise it matches a name at any depth),
// *, ?, [...] (! or ^ negates, ranges) and ** as a whole segment for any number of folders.
// Case is ignored (FAT; init sets core.ignorecase). Lines longer than GIT_IGNORE_LINE are skipped.
#include "git_module.h"

#define walk git_work.walker
#define IGNORE_NEGATE 1
#define IGNORE_DIR 2
#define IGNORE_PATH 4
#define LINE git_text // the line being read, then the pattern being matched
#define CHUNK (git_text + GIT_IGNORE_LINE + 1) // the file's bytes, 32 at a time
typedef char GitIgnoreFits[GIT_IGNORE_LINE + 1 + 32 <= sizeof(git_text) ? 1 : -1];

static unsigned char ArenaGet(unsigned int at) {
  Window(GIT_WINDOW_BLOCK + (at >> 9));
  return WINDOW[at & 511];
}
static void ArenaSet(unsigned int at, unsigned char b) {
  Window(GIT_WINDOW_BLOCK + (at >> 9));
  WINDOW[at & 511] = b;
}

// A line of the file (LINE, n bytes) as a pattern on the stack, with base.
static void Pattern(unsigned char n, unsigned char base) {
  char* s = LINE;
  unsigned char flags = 0, i;
  if (n && s[n - 1] == '\r') --n;
  while (n && s[n - 1] == ' ' && !(n > 1 && s[n - 2] == '\\')) --n; // an escaped space stays
  if (!n || s[0] == '#') return;
  if (s[0] == '!') { flags = IGNORE_NEGATE; ++s; --n; }
  else if (s[0] == '\\' && n > 1 && (s[1] == '!' || s[1] == '#')) { ++s; --n; }
  if (n && s[n - 1] == '/') { flags |= IGNORE_DIR; --n; }
  for (i = 0; i < n; ++i) if (s[i] == '/') flags |= IGNORE_PATH;
  if (n && s[0] == '/') { ++s; --n; }
  if (!n || walk.pats + n + 3 > GIT_ARENA_END) return;
  for (i = 0; i < n; ++i) ArenaSet(walk.pats++, s[i]);
  ArenaSet(walk.pats++, n);
  ArenaSet(walk.pats++, flags);
  ArenaSet(walk.pats++, base);
}

void GitIgnoreLoad(const char* file, unsigned char base) {
  unsigned char n = 0, i, skip = 0, ch;
  git_in.data = file;
  if (ModStream(STREAM_READ_OPEN, &git_in)) return; // none
  for (;;) {
    git_in.data = CHUNK;
    git_in.count = 32;
    if (ModStream(STREAM_READ, &git_in) || !git_in.done) break;
    for (i = 0; i < (unsigned char)git_in.done; ++i) {
      ch = CHUNK[i];
      if (ch == '\n') {
        if (!skip) Pattern(n, base);
        n = skip = 0;
      }
      else if (n == GIT_IGNORE_LINE) skip = 1;
      else LINE[n++] = ch;
    }
  }
  if (!skip) Pattern(n, base);
  ModStream(STREAM_CLOSE, &git_in);
}

static unsigned char IgnoreFold(unsigned char ch) { return ch >= 'A' && ch <= 'Z' ? ch + 32 : ch; }

// [...] at p against ch: the class's end (past ']') in *end; 1 when it matches.
static unsigned char Class(const char* p, unsigned char ch, const char** end) {
  unsigned char negate = 0, found = 0, lo, hi;
  ++p;
  if (*p == '!' || *p == '^') { negate = 1; ++p; }
  do {
    if (!*p) { *end = 0; return 0; } // no ]: it doesn't match
    lo = *p == '\\' && p[1] ? *++p : *p;
    ++p;
    hi = lo;
    if (*p == '-' && p[1] && p[1] != ']') {
      ++p;
      hi = *p == '\\' && p[1] ? *++p : *p;
      ++p;
    }
    if (IgnoreFold(lo) <= ch && ch <= IgnoreFold(hi)) found = 1;
  } while (*p != ']');
  *end = p + 1;
  return found != negate;
}

// Pattern p against text t, / only matched by / (and by **/ and /**).
static const char* pattern_start;
static unsigned char Match(const char* p, const char* t) {
  const char* end;
  unsigned char c;
  for (;; ++p, ++t) {
    c = *p;
    if (!c) return !*t;
    if (c == '*') {
      if (p[1] == '*' && (p == pattern_start || p[-1] == '/') && (!p[2] || p[2] == '/')) {
        if (!p[2]) return 1; // trailing /**: everything under
        for (p += 3;; ++t) { // **/: no folders or any number
          if (Match(p, t)) return 1;
          while (*t && *t != '/') ++t;
          if (!*t) return 0;
        }
      }
      while (*p == '*') ++p;
      for (;; ++t) {
        if (Match(p, t)) return 1;
        if (!*t || *t == '/') return 0;
      }
    }
    if (!*t) return 0;
    if (c == '?') { if (*t == '/') return 0; continue; }
    if (c == '[') {
      if (*t == '/' || !Class(p, IgnoreFold(*t), &end)) return 0;
      p = end - 1;
      continue;
    }
    if (c == '\\' && p[1]) c = *++p;
    if (IgnoreFold(c) != IgnoreFold(*t)) return 0;
  }
}

unsigned char GitIgnored(void) {
  unsigned int at = walk.pats, start;
  const char* path = GitWalkPath();
  const char* name = path;
  unsigned char n, flags, base, i;
  while (*name) ++name;
  while (name > path && name[-1] != '/') --name;
  while (at > GIT_IGNORE_AT) {
    base = ArenaGet(--at);
    flags = ArenaGet(--at);
    n = ArenaGet(--at);
    at -= n;
    if ((flags & IGNORE_DIR) && !walk.dir) continue;
    for (start = at, i = 0; i < n; ++i) LINE[i] = ArenaGet(start++);
    LINE[n] = 0;
    pattern_start = LINE;
    if (Match(LINE, flags & IGNORE_PATH ? path + base : name)) return !(flags & IGNORE_NEGATE);
  }
  return 0;
}

#undef walk
#undef LINE
#undef CHUNK
