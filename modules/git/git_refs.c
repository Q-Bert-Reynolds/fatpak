// HEAD and refs (page 5, with status and commit): HEAD names a branch ("ref: refs/heads/x") or a
// commit (detached); a branch's commit is in its loose file, else in packed-refs (desktop Git
// packs them), else the branch has none yet. Writing goes through <name>.lock; logs/ gets a line
// per change (core.logallrefupdates).
#include "git_module.h"

char git_ref[64]; // HEAD's branch, or "" when detached

// Page 5's copy: its literals can't go to page 4's GitCopy.
char* GitPaste(char* d, const char* s) {
  while ((*d = *s++)) ++d;
  return d;
}

// The branch's short name: refs/heads/ left off.
const char* GitBranch(void) {
  const char* prefix = "refs/heads/";
  unsigned char i;
  for (i = 0; prefix[i] && git_ref[i] == prefix[i]; ++i);
  return prefix[i] ? git_ref : git_ref + i;
}

// git_dir/name into git_other.
static char* RefPath(const char* name) {
  GitPaste(GitPaste(GitPaste(git_other, git_dir), "/"), name);
  return git_other;
}
// A short file (git_other) into git_text, a line: 0, 4 when there's none, or another error.
static unsigned char ReadLine(void) {
  unsigned char error, n;
  git_in.data = git_other;
  if ((error = ModStream(STREAM_READ_OPEN, &git_in))) return error;
  git_in.data = git_text;
  git_in.count = sizeof(git_text) - 1;
  error = ModStream(STREAM_READ, &git_in);
  if (ModStream(STREAM_CLOSE, &git_in) || error) return 1;
  n = (unsigned char)git_in.done;
  git_text[n] = 0;
  for (n = 0; git_text[n] && git_text[n] != '\n' && git_text[n] != '\r'; ++n);
  git_text[n] = 0;
  return 0;
}

// packed-refs' line for git_ref: "<id> <name>". 1 found (git_text has the line), 0 not.
static unsigned char Packed(void) {
  unsigned char n = 0, i, skip = 0;
  char chunk[32];
  RefPath("packed-refs");
  git_in.data = git_other;
  if (ModStream(STREAM_READ_OPEN, &git_in)) return 0;
  for (;;) {
    git_in.data = chunk;
    git_in.count = sizeof(chunk);
    if (ModStream(STREAM_READ, &git_in) || !git_in.done) break;
    for (i = 0; i < git_in.done; ++i) {
      if (chunk[i] != '\n') {
        if (n < sizeof(git_text) - 1) git_text[n++] = chunk[i];
        else skip = 1;
        continue;
      }
      git_text[n] = 0;
      if (!skip && n > GIT_HEX_SIZE + 1 && git_text[GIT_HEX_SIZE] == ' ' && GitEqual(git_text + GIT_HEX_SIZE + 1, git_ref)) {
        ModStream(STREAM_CLOSE, &git_in);
        return 1;
      }
      n = skip = 0;
    }
  }
  ModStream(STREAM_CLOSE, &git_in);
  return 0;
}

// HEAD's commit: 1 (git_id, git_hex), 0 none yet (its branch is new), GIT_INDEX_BAD damaged or
// unsupported.
unsigned char GitHead(void) {
  unsigned char error;
  git_ref[0] = 0;
  RefPath("HEAD");
  if (ReadLine()) return GIT_INDEX_BAD;
  if (git_text[0] == 'r' && git_text[1] == 'e' && git_text[2] == 'f' && git_text[3] == ':') {
    char* s = git_text + 4;
    while (*s == ' ') ++s;
    if (GitLength(s) >= sizeof(git_ref) || s[0] != 'r' || s[1] != 'e' || s[2] != 'f' || s[3] != 's' || s[4] != '/') return GIT_INDEX_BAD;
    GitPaste(git_ref, s);
    RefPath(git_ref);
    if ((error = ReadLine()) == 4) {
      if (!Packed()) return 0;
      git_text[GIT_HEX_SIZE] = 0;
    }
    else if (error) return GIT_INDEX_BAD;
  }
  if (GitLength(git_text) != GIT_HEX_SIZE || !GitUnhex(git_id, git_text)) return GIT_INDEX_BAD;
  GitHex(git_hex, git_id);
  return 1;
}

// git_hex as HEAD's branch's commit (HEAD's when detached). 0, or 1 when it fails.
unsigned char GitSetHead(void) {
  unsigned char error;
  RefPath(git_ref[0] ? git_ref : "HEAD");
  GitPaste(GitPaste(git_lock, git_other), ".lock");
  git_out.data = git_lock;
  if (ModStream(STREAM_REPLACE_OPEN, &git_out)) return 1;
  git_hex[GIT_HEX_SIZE] = '\n';
  git_out.data = git_hex;
  git_out.count = GIT_HEX_SIZE + 1;
  error = ModStream(STREAM_WRITE, &git_out) || git_out.done != GIT_HEX_SIZE + 1;
  git_hex[GIT_HEX_SIZE] = 0;
  if (ModStream(STREAM_CLOSE, &git_out) || error) goto failed;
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

// A line (n bytes) at the end of logs/<name>, its folders made as needed. Failures are ignored:
// the logs are for recovery, the commit stands without them.
void GitLog(const char* name, const char* line, unsigned int n) {
  char* s;
  GitPaste(GitPaste(git_lock, "logs/"), name);
  RefPath(git_lock);
  for (s = git_other + GitLength(git_dir) + 1; *s; ++s) {
    if (*s != '/') continue;
    *s = 0;
    git_out.data = git_other;
    ModStream(STREAM_MKDIR, &git_out);
    *s = '/';
  }
  git_out.data = git_other;
  if (ModStream(STREAM_APPEND_OPEN, &git_out)) return;
  git_out.data = line;
  git_out.count = n;
  ModStream(STREAM_WRITE, &git_out);
  ModStream(STREAM_CLOSE, &git_out);
}
