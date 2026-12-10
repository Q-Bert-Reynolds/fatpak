// git commit -m <message> | -F <file>: the index's trees, a commit on HEAD's, the branch moved to it, the
// logs. On page 5 with the refs.
//
// The trees come from one pass over the index, whose order is the trees' (a folder sorts as
// name/): each open folder's entries gather in the arena after its parent's, and a folder closes
// (its tree written, its entry added to its parent's) when a path leaves it. Every tree is
// written; one that exists already is the same bytes (GitWriteEnd keeps the old file).
//
// Its memory: HEAD's commit's tree first (reading it inflates, which uses all of git_work), then
// the identity at the end of git_work, the index's stream and the folders after the writer's
// buffers, and last the commit's text over those.
#include "git_module.h"

#define TREE_DEPTH GIT_WALK_DEPTH
typedef struct {
  GitWriteBuffers write;
  GitIndexIn in;
  GitIndexEntry entry;
  unsigned int start[TREE_DEPTH], top; // where each open folder's entries start; the arena's end
  unsigned char n[TREE_DEPTH], depth; // each one's path length (with its /)
  char dir[PATH_SIZE]; // the open folders' path
} GitCommitWork;
#define work (*(GitCommitWork*)&git_inflate_tables)
#define IDENTITY (sizeof(GitInflateTables) - 2 * (WIDTH_NAME + 1))
#define WIDTH_NAME 64
#define user_name ((char*)&git_inflate_tables + IDENTITY)
#define user_email (user_name + WIDTH_NAME + 1)
#define text ((char*)&git_inflate_tables + sizeof(GitWriteBuffers))
#define TEXT_MAX (IDENTITY - sizeof(GitWriteBuffers))
typedef char GitCommitFits[sizeof(GitCommitWork) <= IDENTITY && TEXT_MAX >= 520 ? 1 : -1];

static unsigned char parent[GIT_ID_SIZE], parent_tree[GIT_ID_SIZE], has_parent, overflow;

static void Stack(const unsigned char* s, unsigned char n) {
  if (work.top + n > GIT_MESSAGE_AT) { overflow = 1; return; }
  while (n--) {
    Window(GIT_WINDOW_BLOCK + (work.top >> 9));
    WINDOW[work.top & 511] = *s++;
    ++work.top;
  }
}
static void StackEntry(unsigned char mode, const char* name, const unsigned char* id) {
  Stack((const unsigned char*)git_text, GitTreeEntry(git_text, mode, name));
  Stack(id, GIT_ID_SIZE);
}
// The deepest open folder's tree: written, its ID in git_id, its entries gone. 0, or 1.
static unsigned char WriteTree(void) {
  unsigned int at = work.start[work.depth], size = work.top - at;
  unsigned char k, i;
  if (GitWriteStart(GIT_TREE, size, 1)) return 1;
  while (size) {
    k = size < 64 ? (unsigned char)size : 64;
    for (i = 0; i < k; ++i, ++at) {
      Window(GIT_WINDOW_BLOCK + (at >> 9));
      git_text[i] = WINDOW[at & 511];
    }
    GitWriteData((const unsigned char*)git_text, k);
    size -= k;
  }
  work.top = work.start[work.depth];
  return GitWriteEnd();
}
// Close the deepest folder: its tree, then its entry in its parent's.
// (An index, not a pointer: SDCC 4.x made "work.dir + work.n[work.depth] - 1" a pointer with its
// high byte zero, and the 0 went into ROM0's FarCall.)
static unsigned char CloseFolder(void) {
  unsigned char slash = work.n[work.depth] - 1;
  if (WriteTree()) return 1;
  --work.depth;
  work.dir[slash] = 0;
  StackEntry(GIT_MODE_TREE, work.dir + work.n[work.depth], git_id);
  work.dir[slash] = '/';
  return 0;
}
static unsigned char ModeOf(const unsigned char* stat) {
  unsigned char kind = stat[GIT_STAT_MODE + 2] >> 4;
  return kind == 0xA ? GIT_MODE_LINK : kind == 0xE ? GIT_MODE_GITLINK : stat[GIT_STAT_MODE + 3] & 0x40 ? GIT_MODE_EXEC : GIT_MODE_FILE;
}
// The index's trees: 0 (the top one in git_id and git_hex), EMPTY, or S_* why not.
#define EMPTY 0xFFFF
static unsigned int Trees(void) {
  unsigned char result, n, i, count = 0;
  const char* p = work.entry.path;
  if (GitIndexOpen()) return S_GIT_INDEX_BAD;
  work.top = work.start[0] = 0;
  work.n[0] = work.depth = 0;
  overflow = 0;
  while ((result = GitIndexNext()) == 1) {
    count = 1;
    // Leave the folders it isn't in.
    for (;;) {
      n = work.n[work.depth];
      for (i = 0; i < n && p[i] == work.dir[i]; ++i);
      if (i == n) break;
      if (CloseFolder()) goto failed;
    }
    // Open the ones it's in.
    for (;;) {
      for (i = n; p[i] && p[i] != '/'; ++i);
      if (!p[i]) break;
      if (work.depth == TREE_DEPTH - 1) { GitIndexClose(); return S_GIT_TOO_MANY; }
      ++i;
      for (; n < i; ++n) work.dir[n] = p[n];
      ++work.depth;
      work.start[work.depth] = work.top;
      work.n[work.depth] = n;
    }
    StackEntry(ModeOf(work.entry.stat), p + n, work.entry.id);
    if (overflow) { GitIndexClose(); return S_GIT_TOO_MANY; }
  }
  GitIndexClose();
  if (result) return S_GIT_INDEX_BAD;
  if (!count) return EMPTY;
  while (work.depth) if (CloseFolder()) goto failed;
  if (overflow) return S_GIT_TOO_MANY;
  if (WriteTree()) goto failed;
  return 0;
failed:
  GitIndexClose();
  return S_GIT_OBJECT_WRITE;
}

// HEAD's commit (parent) and its tree (parent_tree): 0, or S_* why not.
static unsigned int Parent(void) {
  unsigned char i, b;
  has_parent = GitHead();
  if (has_parent > 1) return S_GIT_HEAD_BAD;
  if (!has_parent) return 0;
  for (i = 0; i < GIT_ID_SIZE; ++i) parent[i] = git_id[i];
  git_raw_at = 0;
  git_raw_end = GIT_ARENA_END;
  if (GitObjectRead(GitObjectName(), GIT_OBJECT_RAW) || git_object_type != GIT_COMMIT || git_object_size < 46) return S_GIT_OBJECT_BAD;
  for (i = 0; i < 45; ++i) {
    Window(GIT_WINDOW_BLOCK + ((git_object_body + i) >> 9));
    b = WINDOW[(git_object_body + i) & 511];
    git_text[i] = b;
  }
  git_text[45] = 0;
  if (git_text[0] != 't' || git_text[4] != ' ' || !GitUnhex(parent_tree, git_text + 5)) return S_GIT_OBJECT_BAD;
  return 0;
}

static unsigned char SameTree(const unsigned char* a, const unsigned char* b) {
  unsigned char i;
  for (i = 0; i < GIT_ID_SIZE; ++i) if (a[i] != b[i]) return 0;
  return 1;
}
// The message's subject, as Git takes it: its first paragraph, the lines joined by spaces; at most
// n bytes.
static char* Subject(char* d, unsigned char n) {
  unsigned int at;
  unsigned char b, last = 0;
  for (at = GIT_MESSAGE_AT; at < git_message_end && n; ++at, last = b) {
    Window(GIT_WINDOW_BLOCK + (at >> 9));
    b = WINDOW[at & 511];
    if (b == '\n') {
      if (last == '\n') break;
      continue;
    }
    if (last == '\n') { *d++ = ' '; if (!--n) break; }
    *d++ = b;
    --n;
  }
  return d;
}
// GitEqual's on page 5: page 4's can't read this page's literals.
static unsigned char Option(const char* typed, const char* option) {
  while (*typed && *typed == *option) { ++typed; ++option; }
  return *typed == *option;
}
static char* Hex(char* d, const unsigned char* id) {
  GitHex(d, id);
  return d + GIT_HEX_SIZE;
}

void GitCommit(void) {
  ModuleClock clock;
  unsigned int failure, at;
  GitU32 seconds;
  const char* value;
  char* d;
  unsigned int n;
  unsigned char i, k, file;
  file = Option(git_arg[2], "-F") || Option(git_arg[2], "--file");
  if (git_args != 4 || (!file && !Option(git_arg[2], "-m") && !Option(git_arg[2], "--message"))) { GitSay(S_GIT_COMMIT_USAGE); return; }
  if (!GitRepository()) { GitFail(S_GIT_NOT_REPOSITORY); return; }
  // The message (-m's or -F's file's), cleaned up into the arena.
  value = git_arg[3];
  if (file && !(value = GitResolve(value))) { GitFail(S_TERMINAL_BAD_PATH); return; }
  if ((failure = GitMessage(value, file))) { GitFail(failure); return; }
  if (ModClock(&clock)) { GitFail(S_GIT_CLOCK); return; }
  if ((failure = Parent())) { GitFail(failure); return; }
  // Who: user.name and user.email from the config (page 1 reads it into git_work: copied out).
  GitPaste(git_text, "user.name");
  if (!(value = GitConfigGet(git_text)) || !*value || GitLength(value) > WIDTH_NAME) { GitFail(S_GIT_IDENTITY); return; }
  GitPaste(user_name, value);
  GitPaste(git_text, "user.email");
  if (!(value = GitConfigGet(git_text)) || GitLength(value) > WIDTH_NAME) { GitFail(S_GIT_IDENTITY); return; }
  GitPaste(user_email, value);
  if ((failure = Trees())) { GitFail(failure == EMPTY ? S_GIT_NOTHING : failure); return; }
  if (has_parent && SameTree(git_id, parent_tree)) { GitFail(S_GIT_NOTHING); return; }
  // The commit's text.
  d = GitPaste(text, "tree ");
  d = Hex(d, git_id);
  *d++ = '\n';
  if (has_parent) {
    d = GitPaste(d, "parent ");
    d = Hex(d, parent);
    *d++ = '\n';
  }
  seconds = GitUnixTime(2000 + clock.year, clock.month, clock.day, clock.hour, clock.minute, clock.second);
  d += GitPerson(d, 0, user_name, user_email, seconds, 0);
  d += GitPerson(d, 1, user_name, user_email, seconds, 0);
  *d++ = '\n';
  n = (unsigned int)(d - text);
  if (GitWriteStart(GIT_COMMIT, n + (git_message_end - GIT_MESSAGE_AT), 1)) { GitFail(S_GIT_OBJECT_WRITE); return; }
  GitWriteData((const unsigned char*)text, n);
  for (at = GIT_MESSAGE_AT; at < git_message_end; at += k) { // then the message, 64 bytes at a time
    k = git_message_end - at < 64 ? (unsigned char)(git_message_end - at) : 64;
    for (i = 0; i < k; ++i) {
      Window(GIT_WINDOW_BLOCK + ((at + i) >> 9));
      git_text[i] = WINDOW[(at + i) & 511];
    }
    GitWriteData((const unsigned char*)git_text, k);
  }
  if (GitWriteEnd() || GitSetHead()) { GitFail(S_GIT_OBJECT_WRITE); return; }
  // The logs: "<old> <new> <who> <when>\tcommit: <message>".
  d = has_parent ? Hex(text, parent) : text;
  if (!has_parent) for (i = 0; i < GIT_HEX_SIZE; ++i) *d++ = '0';
  *d++ = ' ';
  d = GitPaste(d, git_hex);
  *d++ = ' ';
  d += GitPerson(d, 2, user_name, user_email, seconds, 0);
  d[-1] = '\t';
  d = GitPaste(d, has_parent ? "commit: " : "commit (initial): ");
  d = Subject(d, 200);
  *d++ = '\n';
  n = (unsigned int)(d - text);
  GitLog("HEAD", text, n);
  if (git_ref[0]) GitLog(git_ref, text, n);
  // "[master (root-commit) 1a2b3c4] message", as Git says it.
  d = GitPaste(git_text, "[");
  if (git_ref[0]) d = GitPaste(d, GitBranch());
  else d = ModString(d, S_GIT_DETACHED);
  if (!has_parent) d = ModString(d, S_GIT_ROOT_COMMIT);
  *d++ = ' ';
  for (i = 0; i < 7; ++i) *d++ = git_hex[i];
  *d++ = ']';
  *d++ = ' ';
  *Subject(d, (unsigned char)(git_text + sizeof(git_text) - 1 - d)) = 0;
  GitStatus(COMMAND_SUCCESS);
  GitPrint(git_text);
}

#undef work
#undef text
