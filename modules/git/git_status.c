// git status, in Git's short form with the branch line (git status -sb): "XY path", X how the
// index differs from HEAD (A added, M modified, D deleted), Y how the file differs from the index
// (M, D), "?? path" a file the index doesn't have (a folder with none: "?? folder/").
//
// HEAD's tree is flattened first: its trees inflated into the arena below GIT_LIST_AT, walked
// depth first, its files listed from GIT_LIST_AT (length, mode, ID, path), which is the index's
// order. Then one pass merges that list, the index and the walk of the working tree. A file whose
// size and time match its entry is unchanged; one whose time alone differs is hashed, and if its
// contents are the same its entry gets the new time (git_refresh.c), as Git's status does. Ignored
// files (git_ignore.c) that aren't tracked don't show, and ignored folders aren't entered unless
// a tracked path is in them.
#include "git_module.h"

#define entry git_work.entry
#define walk git_work.walker
#define head git_work.u.head

static unsigned int tree_at[GIT_WALK_DEPTH], tree_end[GIT_WALK_DEPTH], list_end, list_at, kept_end;
static unsigned char tree_n[GIT_WALK_DEPTH];

static unsigned char ArenaByte(unsigned int at) {
  Window(GIT_WINDOW_BLOCK + (at >> 9));
  return WINDOW[at & 511];
}
static void ArenaPut(unsigned int at, unsigned char byte) {
  Window(GIT_WINDOW_BLOCK + (at >> 9));
  WINDOW[at & 511] = byte;
}

// The tree git_id into the arena at at: 0, or 1 when it's missing or not a tree.
static unsigned char LoadTree(unsigned char depth, unsigned int at) {
  GitHex(git_hex, git_id);
  git_raw_at = at;
  git_raw_end = GIT_LIST_AT;
  if (GitObjectRead(GitObjectName(), GIT_OBJECT_RAW) || git_object_type != GIT_TREE) return 1;
  tree_at[depth] = git_object_body;
  tree_end[depth] = git_object_body + (unsigned int)git_object_size;
  return 0;
}

// HEAD's files from GIT_LIST_AT; its tree is git_id. 0, or S_* why not.
static unsigned int Flatten(void) {
  unsigned char depth = 0, n, b, i;
  unsigned int mode, at;
  if (LoadTree(0, 0)) return S_GIT_OBJECT_BAD;
  tree_n[0] = 0;
  for (;;) {
    if (tree_at[depth] == tree_end[depth]) {
      if (!depth) return 0;
      --depth;
      continue;
    }
    at = tree_at[depth];
    for (mode = 0; (b = ArenaByte(at++)) != ' ';) {
      if (b < '0' || b > '7' || at >= tree_end[depth]) return S_GIT_OBJECT_BAD;
      mode = mode << 3 | (b - '0');
    }
    n = tree_n[depth];
    while ((b = ArenaByte(at++))) {
      if (n == PATH_SIZE - 2 || at >= tree_end[depth]) return S_GIT_OBJECT_BAD;
      git_lock[n++] = b;
    }
    git_lock[n] = 0;
    for (i = 0; i < GIT_ID_SIZE; ++i) git_id[i] = ArenaByte(at++);
    if (at > tree_end[depth]) return S_GIT_OBJECT_BAD;
    tree_at[depth] = at;
    if (mode == 040000) {
      if (depth == GIT_WALK_DEPTH - 1) return S_GIT_TOO_MANY;
      git_lock[n++] = '/';
      ++depth;
      tree_n[depth] = n;
      if (LoadTree(depth, tree_end[depth - 1])) return S_GIT_OBJECT_BAD;
      continue;
    }
    if (list_end + 3 + GIT_ID_SIZE + n > GIT_LIST_END) return S_GIT_TOO_MANY;
    ArenaPut(list_end++, n);
    ArenaPut(list_end++, (unsigned char)(mode >> 8));
    ArenaPut(list_end++, (unsigned char)mode);
    for (i = 0; i < GIT_ID_SIZE; ++i) ArenaPut(list_end++, git_id[i]);
    for (i = 0; i < n; ++i) ArenaPut(list_end++, git_lock[i]);
  }
}
static unsigned char HeadNext(void) {
  unsigned char n, i;
  if (list_at == list_end) return 0;
  n = ArenaByte(list_at++);
  head.mode[0] = ArenaByte(list_at++);
  head.mode[1] = ArenaByte(list_at++);
  for (i = 0; i < GIT_ID_SIZE; ++i) head.id[i] = ArenaByte(list_at++);
  for (i = 0; i < n; ++i) head.path[i] = ArenaByte(list_at++);
  head.path[n] = 0;
  return 1;
}

static signed char Compare(const char* a, const char* b) {
  for (; *a && *a == *b; ++a, ++b);
  return (unsigned char)*a < (unsigned char)*b ? -1 : *a != *b;
}
static unsigned char SameId(const unsigned char* a, const unsigned char* b) {
  unsigned char i;
  for (i = 0; i < GIT_ID_SIZE; ++i) if (a[i] != b[i]) return 0;
  return 1;
}
// A line; an untracked one waits after HEAD's list (Git shows them last) unless that's full.
static void Line(char x, char y, const char* p, unsigned char folder) {
  char* d = git_text;
  unsigned char n = GitLength(p);
  if (x == '?' && kept_end + 2 + n <= git_fresh) {
    ArenaPut(kept_end++, n + folder);
    while (*p) ArenaPut(kept_end++, *p++);
    if (folder) ArenaPut(kept_end++, '/');
    return;
  }
  *d++ = x;
  *d++ = y;
  *d++ = ' ';
  d = GitPaste(d, p);
  if (folder) *d++ = '/';
  *d = 0;
  GitPrint(git_text);
}

// A folder no tracked path is in: "?? folder/" if any file that isn't ignored is somewhere in
// it, or it's another repository. The walk goes on after it. 1, or why the walk stopped.
static unsigned char Untracked(void) {
  unsigned char depth = walk.depth, result;
  GitPaste(git_lock, GitWalkPath());
  if ((result = GitWalkDescend())) return result;
  if (walk.nested) goto found; // another repository: Git lists it as a folder
  for (;;) {
    if ((result = GitWalkNext()) != 1 || walk.depth <= depth) return result;
    if (walk.ignored) continue;
    if (!walk.dir) break;
    if ((result = GitWalkDescend())) return result;
  }
found:
  Line('?', '?', git_lock, 1);
  GitWalkUp(depth);
  return GitWalkNext();
}

void GitStatusCommand(void) {
  unsigned char e, h, w, in_e, in_h, in_w, x, y, born;
  unsigned int failure = 0;
  const char* t;
  signed char order;
  char* d;
  if (git_args > 3 || (git_args == 3 && git_arg[2][0] != '-')) { GitSay(S_GIT_USAGE); return; } // -s, -sb: what it shows anyway
  if (!GitRepository()) { GitFail(S_GIT_NOT_REPOSITORY); return; }
  // The branch line.
  born = GitHead();
  if (born > 1) { GitFail(S_GIT_HEAD_BAD); return; }
  d = GitPaste(git_text, "## ");
  if (!git_ref[0]) ModString(d, S_GIT_NO_BRANCH);
  else {
    if (!born) d = ModString(d, S_GIT_NO_COMMITS);
    GitPaste(d, GitBranch());
  }
  GitPrint(git_text);
  // HEAD's files.
  list_at = list_end = GIT_LIST_AT;
  if (born) {
    GitHex(git_hex, git_id);
    git_raw_at = 0;
    git_raw_end = GIT_LIST_AT;
    if (GitObjectRead(GitObjectName(), GIT_OBJECT_RAW) || git_object_type != GIT_COMMIT || git_object_size < 46 ||
        ArenaByte(git_object_body) != 't' || ArenaByte(git_object_body + 4) != ' ') { GitFail(S_GIT_OBJECT_BAD); return; }
    for (x = 0; x < GIT_HEX_SIZE; ++x) git_text[x] = ArenaByte(git_object_body + 5 + x);
    git_text[GIT_HEX_SIZE] = 0;
    if (!GitUnhex(git_id, git_text) || (failure = Flatten())) { GitFail(failure ? failure : S_GIT_OBJECT_BAD); return; }
  }
  // The merge: index, HEAD, folders.
  kept_end = list_end;
  git_fresh = GIT_LIST_END;
  git_kept_end = &kept_end;
  if ((e = GitIndexOpen())) { GitFail(S_GIT_INDEX_BAD); return; }
  e = GitIndexNext();
  h = HeadNext();
  GitPaste(git_lock, git_dir);
  git_lock[GitLength(git_lock) - 5] = 0;
  walk.root = GitLength(git_lock) + 1;
  w = GitWalkStart(git_lock, 0);
  if (!w) w = GitWalkNext();
  while (e == 1 || h == 1 || w == 1) {
    t = 0;
    if (e == 1) t = entry.path;
    if (h == 1 && (!t || Compare(head.path, t) < 0)) t = head.path;
    order = w != 1 ? -1 : t ? GitAgainst(t) : 1;
    if (w == 1 && walk.dir) {
      if (order == 2) { w = GitWalkDescend(); if (!w) w = GitWalkNext(); continue; }
      if (order > 0) { w = walk.ignored ? GitWalkNext() : Untracked(); continue; }
    }
    in_w = order == 0;
    if (order > 0) { // a file the index doesn't have
      if (!walk.ignored) Line('?', '?', GitWalkPath(), 0);
      w = GitWalkNext();
      continue;
    }
    in_e = e == 1 && !Compare(entry.path, t);
    in_h = h == 1 && !Compare(head.path, t);
    x = in_e && in_h ? (SameId(head.id, entry.id) && head.mode[0] == entry.stat[GIT_STAT_MODE + 2] && head.mode[1] == entry.stat[GIT_STAT_MODE + 3] ? ' ' : 'M') : in_e ? 'A' : 'D';
    y = ' ';
    if (in_e && entry.stat[GIT_STAT_MODE + 2] != 0xE0) {
      if (!in_w) y = 'D';
      else if ((order = (signed char)GitStatChanged()) == 1) y = 'M';
      else if (order) {
        if (GitBlob(0)) { failure = S_TERMINAL_READ_ERROR; break; }
        if (!SameId(git_id, entry.id)) y = 'M';
        else GitFresh();
      }
    }
    if (x != ' ' || y != ' ') Line(x, y, t, 0);
    if (!in_e && in_w && !walk.ignored) Line('?', '?', t, 0);
    if (in_w) w = GitWalkNext();
    if (in_h) h = HeadNext();
    if (in_e) e = GitIndexNext();
  }
  GitIndexClose();
  if (git_fresh != GIT_LIST_END) GitRefresh();
  for (list_at = list_end; list_at < kept_end;) {
    unsigned char n = ArenaByte(list_at++), i;
    git_text[0] = git_text[1] = '?';
    git_text[2] = ' ';
    for (i = 0; i < n; ++i) git_text[3 + i] = ArenaByte(list_at++);
    git_text[3 + n] = 0;
    GitPrint(git_text);
  }
  if (!failure) failure = e > 1 ? S_GIT_INDEX_BAD : w == GIT_WALK_FULL ? S_GIT_TOO_MANY : w > 1 ? S_TERMINAL_READ_ERROR : 0;
  if (failure) GitFail(failure);
  else GitStatus(COMMAND_SUCCESS);
}

#undef entry
#undef walk
#undef head
