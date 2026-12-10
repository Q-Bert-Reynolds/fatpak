// git add, ls-files and hash-object, and the dispatch for the commands past page 1 (page 4, with
// the index and the walk in git_index.c).
//
// add merges the old index with a walk of the path given: an entry outside it is copied; a file
// whose size and time match its entry is kept; a changed or new file is written as a blob and
// gets an entry; an entry whose file is gone is dropped. The new index goes to index.lock, its
// entry count filled in with a seek at the end, and its checksum is zeros: Git 2.40 and later
// skip checking it (index.skipHash), and hashing the whole index here would cost seconds.
// Ignored files (git_ignore.c) are left out unless they're tracked or -f is given; naming one
// is an error, as in Git.
#include "git_module.h"

#define in git_work.in
#define entry git_work.entry
#define walk git_work.walker
#define out git_work.u.add.out
#define fields git_work.u.add.stat

// The index's writer.
static void IndexDrain(void) {
  if (!out.n) return;
  out.s.data = (const char*)out.chunk;
  out.s.count = out.n;
  if (ModStream(STREAM_WRITE, &out.s) || out.s.done != out.n) git_io_error = 1;
  out.n = 0;
}
static void IndexOut(const unsigned char* s, unsigned char n) { // 0: NULs
  while (n--) {
    out.chunk[out.n++] = s ? *s++ : 0;
    if (out.n == sizeof(out.chunk)) IndexDrain();
  }
}
static char* IndexName(const char* suffix) {
  GitCopy(GitCopy(GitCopy(git_lock, git_dir), "/index"), suffix);
  return git_lock;
}
static const unsigned char index_header[] = {'D', 'I', 'R', 'C', 0, 0, 0, 2};
static unsigned char IndexStart(void) {
  out.n = 0;
  out.count = 0;
  out.s.data = IndexName(".lock");
  if (ModStream(STREAM_REPLACE_OPEN, &out.s)) return 1;
  IndexOut(index_header, 8);
  IndexOut(0, 4); // the count, at the end
  return 0;
}
static void IndexPut(const unsigned char* info, const unsigned char* id, const char* path) {
  unsigned char n = GitLength(path), flags[2];
  flags[0] = 0;
  flags[1] = n;
  IndexOut(info, 40);
  IndexOut(id, GIT_ID_SIZE);
  IndexOut(flags, 2);
  IndexOut((const unsigned char*)path, n);
  IndexOut(0, 8 - ((62 + n) & 7));
  ++out.count;
}
// The checksum's zeros, the count, then index.lock in index's place. 0, or 1 (the lock is gone).
static unsigned char IndexEnd(void) {
  unsigned char b[4], error;
  IndexOut(0, GIT_ID_SIZE);
  IndexDrain();
  out.s.position = 8;
  b[0] = (unsigned char)(out.count >> 24);
  b[1] = (unsigned char)(out.count >> 16);
  b[2] = (unsigned char)(out.count >> 8);
  b[3] = (unsigned char)out.count;
  out.s.data = (const char*)b;
  out.s.count = 4;
  if (ModStream(STREAM_SEEK, &out.s) || ModStream(STREAM_WRITE, &out.s) || out.s.done != 4) git_io_error = 1;
  if (ModStream(STREAM_CLOSE, &out.s)) git_io_error = 1;
  IndexName(".lock");
  if (git_io_error) goto failed;
  GitCopy(git_other, git_lock);
  git_other[GitLength(git_other) - 5] = 0;
  git_out.data = git_other;
  if ((error = ModStream(STREAM_UNLINK, &git_out)) && error != 4) goto failed;
  git_out.data = git_lock;
  StreamRenameTo(&git_out, git_other);
  if (!ModStream(STREAM_RENAME, &git_out)) return 0;
failed:
  git_out.data = git_lock;
  ModStream(STREAM_UNLINK, &git_out);
  return 1;
}

// A path given to add, from the repository: the path itself, under it, or everything ("").
static const char* scope;
static unsigned char InScope(const char* p) {
  const char* s = scope;
  unsigned char a, b;
  for (; *s; ++s, ++p) {
    a = *s; b = *p;
    if (a >= 'A' && a <= 'Z') a += 32;
    if (b >= 'A' && b <= 'Z') b += 32;
    if (a != b) return 0;
  }
  return !*p || *p == '/' || s == scope;
}
// The repository's paths start after git_dir less "/.git" and a slash.
static unsigned char Top(void) { return GitLength(git_dir) - 4; }

// The next file of the walk, going into every folder but ignored ones (those come back: a
// tracked path may be in one). 1, 0 the end, or why not.
static unsigned char force, refused;
static unsigned char NextFile(void) {
  unsigned char result;
  for (;;) {
    if ((result = GitWalkNext()) != 1 || !walk.dir || (walk.ignored && !force)) return result;
    if ((result = GitWalkDescend())) return result;
  }
}
// The walk's item is the path given.
static unsigned char Named(void) {
  const char* p = GitWalkPath();
  return GitLength(p) == GitLength(scope) && InScope(p);
}

// git add <path>...: each path a pass over the index.
static unsigned int AddPath(const char* typed) {
  char* p;
  char* name = 0;
  unsigned char top = Top(), e, w, matched = 0, i;
  unsigned int result;
  signed char order;
  refused = 0;
  if (GitEqual(typed, "-A") || GitEqual(typed, "--all")) { // the whole tree: git_dir less ".git"
    git_dir[top] = 0;
    p = GitResolve(git_dir);
    git_dir[top] = '.';
  }
  else p = GitResolve(typed);
  if (!p) return S_TERMINAL_BAD_PATH;
  // Inside the working tree, not in .git.
  for (i = 0; i < top - 1 && p[i] == git_dir[i]; ++i);
  if (i < top - 1 || (p[i] && p[i] != '/')) return S_GIT_OUTSIDE;
  scope = p[i] ? p + i + 1 : p + i;
  if (scope[0] == '.' && (scope[1] | 32) == 'g' && (scope[2] | 32) == 'i' && (scope[3] | 32) == 't' && (!scope[4] || scope[4] == '/')) return S_GIT_OUTSIDE;
  // Walk the folder it's in, that name alone; or the whole tree.
  walk.root = top;
  if (*scope) for (name = p + GitLength(p); name[-1] != '/'; --name);
  if ((result = GitIndexOpen())) return S_GIT_INDEX_BAD;
  if (IndexStart()) { GitIndexClose(); return S_GIT_INDEX_WRITE; }
  git_io_error = 0;
  w = GitWalkStart(p, name);
  if (w == 0) w = NextFile();
  e = GitIndexNext();
  while ((e == 1 || w == 1) && !git_io_error) {
    order = e != 1 ? 1 : w != 1 ? -1 : GitAgainst(entry.path);
    if (order > 0 && (walk.dir || (walk.ignored && !force))) { // an ignored item no entry is (or, a folder, is in)
      if (order == 2) { if (!(w = GitWalkDescend())) w = NextFile(); }
      else {
        if (Named()) refused = 1;
        w = NextFile();
      }
      continue;
    }
    if (order < 0) { // in the index alone: gone from the folder, or not under the path
      if (InScope(entry.path) && entry.stat[GIT_STAT_MODE + 2] != 0xE0) matched = 1; // dropped (a submodule's stays)
      else IndexPut(entry.stat, entry.id, entry.path);
      e = GitIndexNext();
      continue;
    }
    matched = 1;
    if (!order && !GitStatChanged()) IndexPut(entry.stat, entry.id, entry.path);
    else {
      if (!order) { unsigned char i; for (i = 0; i < 40; ++i) fields[i] = entry.stat[i]; }
      GitStatSet(fields, !order);
      if (GitBlob(1)) { result = S_GIT_OBJECT_WRITE; goto failed; }
      IndexPut(fields, git_id, GitWalkPath());
    }
    if (!order) e = GitIndexNext();
    w = NextFile();
  }
  result = e > 1 ? S_GIT_INDEX_BAD : w == GIT_WALK_FULL ? S_GIT_TOO_MANY : w > 1 ? S_TERMINAL_READ_ERROR : git_io_error ? S_GIT_INDEX_WRITE : 0;
  if (!result && !matched) result = refused ? S_GIT_IGNORED : S_GIT_NO_MATCH;
  if (result) goto failed;
  GitIndexClose();
  return IndexEnd() ? S_GIT_INDEX_WRITE : 0;
failed:
  GitIndexClose();
  ModStream(STREAM_CLOSE, &out.s);
  git_out.data = IndexName(".lock");
  ModStream(STREAM_UNLINK, &git_out);
  return result;
}

static void Add(void) {
  unsigned char i = 2;
  unsigned int result;
  force = 0;
  if (git_args > i && (GitEqual(git_arg[i], "-f") || GitEqual(git_arg[i], "--force"))) { force = 1; ++i; }
  if (git_args <= i) { GitSay(S_GIT_USAGE); return; }
  if (!GitRepository()) { GitFail(S_GIT_NOT_REPOSITORY); return; }
  for (; i < git_args; ++i) {
    if ((result = AddPath(git_arg[i]))) { GitFail(result); return; }
  }
  GitStatus(COMMAND_SUCCESS);
}

// git ls-files: the index's paths.
static void LsFiles(void) {
  unsigned char result;
  if (git_args != 2) { GitSay(S_GIT_USAGE); return; }
  if (!GitRepository()) { GitFail(S_GIT_NOT_REPOSITORY); return; }
  if (!(result = GitIndexOpen()))
    while ((result = GitIndexNext()) == 1) GitPrint(entry.path);
  GitIndexClose();
  if (result) GitFail(S_GIT_INDEX_BAD);
  else GitStatus(COMMAND_SUCCESS);
}

// git hash-object [-w] [--] <file>: its blob's ID; -w also writes the object (stored, not
// compressed: notes/GIT.md).
static void HashObject(void) {
  unsigned char i = 2, writing = 0;
  char* p;
  if (git_args > i && GitEqual(git_arg[i], "-w")) { writing = 1; ++i; }
  if (git_args > i && GitEqual(git_arg[i], "--")) ++i;
  if (git_args != i + 1) { GitSay(S_GIT_USAGE); return; }
  if (writing && !GitRepository()) { GitFail(S_GIT_NOT_REPOSITORY); return; }
  if (!(p = GitResolve(git_arg[i])) || !*p) { GitSay(S_TERMINAL_BAD_PATH); return; }
  GitCopy(walk.path, p);
  git_io_error = 0;
  git_in.data = walk.path;
  if (ModStream(STREAM_READ_OPEN, &git_in)) { GitFail(S_TERMINAL_FILE_ERROR); return; }
  ModStream(STREAM_CLOSE, &git_in);
  if (GitBlob(writing)) { GitFail(writing ? S_GIT_OBJECT_WRITE : S_TERMINAL_READ_ERROR); return; }
  GitStatus(COMMAND_SUCCESS);
  GitPrint(git_hex);
}

unsigned char GitMore(void) {
  const char* command = git_arg[1];
  if (GitEqual(command, "add")) Add();
  else if (GitEqual(command, "status")) GitStatusCommand();
  else if (GitEqual(command, "commit")) GitCommit();
  else if (GitEqual(command, "ls-files")) LsFiles();
  else if (GitEqual(command, "hash-object")) HashObject();
  else return 0;
  return 1;
}

#undef in
#undef entry
#undef walk
#undef out
#undef fields
