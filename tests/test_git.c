// GIT.MOD's commands (modules/git/*.c, all pages in one program) on a real folder standing in for
// the card, checked with desktop Git: git init; git config's get, set (new key, new section,
// replacing, quoting) and -l in configs desktop Git wrote; hash-object with and without -w; and
// cat-file on desktop Git's compressed objects and the module's own, by abbreviated IDs. Typed
// lines keep the terminal's 40-character limit. Needs git; run by tests/run_git.sh.
#define _DEFAULT_SOURCE
#include <assert.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include <dirent.h>
#include <ctype.h>
#include "../modules/git/git.c"
#include "../modules/git/git_core.c"
#include "../modules/git/git_write.c"
#include "../modules/git/git_ignore.c"
#include "../modules/git/git_refresh.c"
#include "../modules/git/git_inflate.c"
#undef STOP_INPUT
#include "../modules/git/git_object.c"
#include "../modules/git/git_cat.c"
#include "../modules/git/git_message.c"
#include "../modules/git/git_index.c"
#include "../modules/git/git_add.c"
#include "../modules/git/git_refs.c"
#include "../modules/git/git_status.c"
#include "../modules/git/git_commit.c"
#include <time.h>

static char root[] = "/tmp/fatpak-git-XXXXXX";
static unsigned char memory[3][512], window[GIT_ARENA_BLOCKS][512];
unsigned char* psram_window;
void psram_select(unsigned int block) {
  static unsigned char line_block[512];
  if (block == TERMINAL_LINE_BLOCK) { psram_window = line_block; return; }
  if (block >= GIT_WINDOW_BLOCK && block < GIT_WINDOW_BLOCK + GIT_ARENA_BLOCKS) { psram_window = window[block - GIT_WINDOW_BLOCK]; return; }
  assert(block >= TERMINAL_BLOCK && block < TERMINAL_BLOCK + 3);
  psram_window = memory[block - TERMINAL_BLOCK];
}
char* ModString(char* dest, unsigned int id) { return dest + sprintf(dest, "S%u ", id); }
unsigned char ModWidth(const char* text) { return (unsigned char)(strlen(text) * 4); }

// The card: FatFs's results for what GIT.MOD does (4 no file, 5 no path, 8 exists).
static void Real(char* out, const char* name) { snprintf(out, PATH_SIZE + 64, "%s%s", root, name); }
static unsigned char Errno(void) { return errno == EEXIST || errno == ENOTEMPTY ? 8 : errno == ENOENT ? 4 : 5; }
unsigned char ModStream(unsigned char op, void* request) {
  ModuleStream* s = request;
  char name[PATH_SIZE + 64], to[PATH_SIZE + 64];
  FILE* f;
  struct stat st;
  memcpy(&f, s->handle, sizeof(f));
  switch (op) {
  case STREAM_READ_OPEN: case STREAM_REPLACE_OPEN: case STREAM_APPEND_OPEN:
    Real(name, s->data);
    if (op == STREAM_READ_OPEN && !stat(name, &st) && S_ISDIR(st.st_mode)) return 4;
    // Append as FatFs does it: at the end, but a seek writes in place ("ab" would always append).
    if (op == STREAM_APPEND_OPEN && !(f = fopen(name, "r+b")) && !(f = fopen(name, "w+b"))) return Errno();
    if (op != STREAM_APPEND_OPEN && !(f = fopen(name, op == STREAM_READ_OPEN ? "rb" : "wb"))) return Errno();
    if (op == STREAM_APPEND_OPEN) fseek(f, 0, SEEK_END);
    memcpy(s->handle, &f, sizeof(f));
    if (op != STREAM_REPLACE_OPEN) { // FIL's size (StreamSize)
      stat(name, &st);
      for (int i = 0; i < 4; ++i) s->handle[STREAM_SIZE_AT + i] = (unsigned char)(st.st_size >> (8 * i));
    }
    return 0;
  case STREAM_READ: s->done = (unsigned int)fread((void*)s->data, 1, s->count, f); return 0;
  case STREAM_WRITE: s->done = (unsigned int)fwrite(s->data, 1, s->count, f); return 0;
  case STREAM_SEEK: return fseek(f, (long)s->position, SEEK_SET) ? 1 : 0;
  case STREAM_CLOSE: return fclose(f) ? 1 : 0;
  case STREAM_MKDIR: Real(name, s->data); return mkdir(name, 0777) ? Errno() : 0;
  case STREAM_UNLINK: Real(name, s->data); return unlink(name) && rmdir(name) ? Errno() : 0;
  case STREAM_RENAME:
    Real(name, s->data);
    Real(to, *(const char**)s->handle);
    if (!stat(to, &st)) return 8;
    return rename(name, to) ? Errno() : 0;
  }
  assert(0);
  return 1;
}

static DIR* listing;
static char listed[PATH_SIZE + 64];
static unsigned char clock_set = 1;
unsigned char ModDirectory(unsigned char mode, const char* path, void* entry) {
  char name[2 * PATH_SIZE + 64];
  struct dirent* d;
  FileEntry* e = entry;
  if (mode == FS_DIR_OPEN) { Real(name, path); strcpy(listed, path); return !(listing = opendir(name)); }
  if (mode == FS_DIR_CLOSE) { closedir(listing); return 0; }
  assert(mode == FS_DIR_NEXT);
  do d = readdir(listing); while (d && d->d_name[0] == '.' && (!d->d_name[1] || (d->d_name[1] == '.' && !d->d_name[2])));
  strcpy(e->name, d ? d->d_name : "");
  e->dir = d && d->d_type == DT_DIR;
  e->size = 0;
  e->date = e->time = 0;
  if (d) { // FAT's: 2-second times
    struct stat st;
    struct tm t;
    snprintf(name, sizeof(name), "%s%s/%s", root, listed, d->d_name);
    assert(!stat(name, &st));
    gmtime_r(&st.st_mtime, &t);
    e->size = e->dir ? 0 : (unsigned long)st.st_size;
    e->date = (unsigned int)((t.tm_year - 80) << 9 | (t.tm_mon + 1) << 5 | t.tm_mday);
    e->time = (unsigned int)(t.tm_hour << 11 | t.tm_min << 5 | t.tm_sec / 2);
  }
  return 0;
}
unsigned char ModClock(ModuleClock* clock) {
  if (!clock_set) return 1;
  clock->year = 26; clock->month = 12; clock->day = 10;
  clock->hour = 9; clock->minute = 30; clock->second = 15;
  return 0;
}

// One git line typed at cwd: its status; its rows joined into out.
static char out[4096];
static unsigned char Git(const char* cwd, const char* typed) {
  TerminalCommandContext request = {0};
  unsigned long first;
  unsigned char i;
  strcpy(state.cwd, cwd);
  strcpy(lines.history, typed);
  state.histories = 1;
  first = state.total;
  Save(0);
  request.browser = c;
  request.command = TERMINAL_GIT;
  assert(!ModuleMain(&request));
  Save(1);
  out[0] = 0;
  assert(state.total - first <= LINES);
  for (i = (unsigned char)(state.total - first); i; --i) {
    if (out[0]) strcat(out, "|");
    strcat(out, Slot((state.next + LINES - i) & (LINES - 1)));
  }
  return state.last_status;
}
// A message's rows, as one (Print wraps at 30 characters).
static const char* Joined(void) {
  static char joined[4096];
  char* d = joined;
  for (const char* s = out; *s; ++s) if (*s != '|') *d++ = *s;
  *d = 0;
  return joined;
}
static unsigned char Starts(const char* text, unsigned int id) {
  char prefix[16];
  snprintf(prefix, sizeof(prefix), "S%u ", id);
  return !strncmp(text, prefix, strlen(prefix));
}

static void Shell(const char* format, const char* a, char* result) {
  char command[2048];
  FILE* p;
  size_t n = 0;
  snprintf(command, sizeof(command), format, root, a);
  assert((p = popen(command, "r")));
  if (result) {
    n = fread(result, 1, 4095, p);
    while (n && result[n - 1] == '\n') --n;
    result[n] = 0;
  }
  assert(pclose(p) == 0);
}
// Desktop Git's value for a key in a repository's config.
static const char* Desktop(const char* repo, const char* key) {
  static char result[4096];
  char command[512];
  snprintf(command, sizeof(command), "git -C '%%s%s' config --get '%s'", repo, key);
  Shell(command, 0, result);
  return result;
}

static void TestInit(void) {
  char result[4096], name[PATH_SIZE + 64];
  Shell("mkdir -p '%s/repo/a/b' '%s/plain'", root, 0);
  assert(Git("/repo", "git init") == COMMAND_SUCCESS);
  assert(Starts(Joined(), S_GIT_INITIALIZED) && strstr(Joined(), " /repo/.git/"));
  // Desktop Git takes it: an empty repository on branch master, FAT's settings.
  Shell("cd '%s/repo' && git status --porcelain=v2 --branch | head -2 && git fsck --strict 2>&1", 0, result);
  assert(strstr(result, "# branch.head master"));
  assert(!strcmp(Desktop("/repo", "core.bare"), "false") && !strcmp(Desktop("/repo", "core.ignorecase"), "true"));
  assert(!strcmp(Desktop("/repo", "core.filemode"), "false"));
  // Again: kept. A HEAD desktop Git changed stays.
  Shell("git -C '%s/repo' symbolic-ref HEAD refs/heads/main", 0, 0);
  assert(Git("/repo/a", "git init ..") == COMMAND_SUCCESS && Starts(Joined(), S_GIT_REINITIALIZED));
  Shell("git -C '%s/repo' symbolic-ref HEAD", 0, result);
  assert(!strcmp(result, "refs/heads/main"));
  // A new folder, a path, the root.
  assert(Git("/plain", "git init 'new repo'") == COMMAND_SUCCESS && strstr(Joined(), "/plain/new repo/.git/"));
  Shell("git -C '%s/plain/new repo' rev-parse --is-inside-work-tree", 0, result);
  assert(!strcmp(result, "true"));
  assert(Git("", "git init") == COMMAND_SUCCESS && strstr(Joined(), " /.git/"));
  Shell("rm -rf '%s/.git'", 0, 0);
  // A folder under a missing one, a file in the way, too many words.
  assert(Git("/plain", "git init x/y") == COMMAND_FAILURE && Starts(out, S_GIT_INIT_FAILED));
  Real(name, "/plain/file");
  fclose(fopen(name, "w"));
  assert(Git("/plain", "git init file") == COMMAND_FAILURE);
  assert(Git("/plain", "git init a b") == COMMAND_USAGE && Starts(out, S_GIT_USAGE));
}

static void TestConfig(void) {
  char result[4096], lines[4096];
  // Set: a new section, then into it, then replacing; desktop Git reads each.
  assert(Git("/repo/a/b", "git config user.name 'Ada Lovelace'") == COMMAND_SUCCESS && !out[0]);
  assert(!strcmp(Desktop("/repo", "user.name"), "Ada Lovelace"));
  assert(Git("/repo", "git config user.email ada@example.com") == COMMAND_SUCCESS);
  assert(Git("/repo", "git config User.Name \"Grace Hopper\"") == COMMAND_SUCCESS);
  Shell("git -C '%s/repo' config --get-all user.name", 0, result);
  assert(!strcmp(result, "Grace Hopper"));
  assert(!strcmp(Desktop("/repo", "user.email"), "ada@example.com"));
  assert(Git("/repo", "git config core.editor vi") == COMMAND_SUCCESS);
  Shell("grep -c '^\\[core\\]' '%s/repo/.git/config'", 0, result);
  assert(!strcmp(result, "1") && !strcmp(Desktop("/repo", "core.editor"), "vi") && !strcmp(Desktop("/repo", "core.bare"), "false"));
  // Get, like Git: the value, or nothing and status 1.
  assert(Git("/repo", "git config user.email") == COMMAND_SUCCESS && !strcmp(out, "ada@example.com"));
  assert(Git("/repo", "git config user.signingkey") == COMMAND_FAILURE && !out[0]);
  // Values that need quotes and escapes, both ways.
  assert(Git("/repo", "git config a.k \" a#b;c\\\"d\\\\e\t \"") == COMMAND_SUCCESS);
  assert(!strcmp(Desktop("/repo", "a.k"), " a#b;c\"d\\e\t "));
  Shell("git -C '%s/repo' config alias.st \"status  -s # short\"", 0, 0);
  assert(Git("/repo", "git config alias.st") == COMMAND_SUCCESS && !strcmp(out, "status  -s # short"));
  // A config desktop Git wrote: comments, a subsection, a boolean, no final newline.
  Shell("cd '%s/repo' && git config remote.origin.url https://example.com/r.git && "
    "printf '# note\\n[Branch]\\n\\tAuto = 1 ; why\\n[help]\\n\\tautocorrect' >> .git/config", 0, 0);
  assert(Git("/repo", "git config help.autocorrect") == COMMAND_SUCCESS && !out[0]);
  assert(Git("/repo", "git config branch.auto") == COMMAND_SUCCESS && !strcmp(out, "1"));
  assert(Git("/repo", "git config help.format web") == COMMAND_SUCCESS);
  assert(!strcmp(Desktop("/repo", "help.format"), "web") && !Desktop("/repo", "help.autocorrect")[0]);
  assert(!strcmp(Desktop("/repo", "remote.origin.url"), "https://example.com/r.git"));
  assert(Git("/repo", "git config remote.url x") == COMMAND_SUCCESS); // [remote] isn't [remote "origin"]
  assert(!strcmp(Desktop("/repo", "remote.url"), "x") && !strcmp(Desktop("/repo", "remote.origin.url"), "https://example.com/r.git"));
  Shell("git -C '%s/repo' config --unset a.k", 0, 0); // a tab: the console shows '?'
  // -l: every variable desktop Git lists, but subsections' (not read yet).
  assert(Git("/repo", "git config -l") == COMMAND_SUCCESS);
  Shell("git -C '%s/repo' config --local -l | grep -v '^remote\\.origin\\.'", 0, result);
  strcpy(lines, out);
  for (char* p = lines; *p; ++p) if (*p == '|') *p = '\n';
  if (strcmp(lines, result)) fprintf(stderr, "module:\n%s\ndesktop:\n%s\n", lines, result);
  assert(!strcmp(lines, result));
  // No config: one is made. No repository, bad keys, bad forms.
  Shell("rm '%s/repo/.git/config'", 0, 0);
  assert(Git("/repo", "git config user.name X") == COMMAND_SUCCESS && !strcmp(Desktop("/repo", "user.name"), "X"));
  assert(Git("/plain", "git config user.name") == COMMAND_FAILURE && Starts(out, S_GIT_NOT_REPOSITORY));
  assert(Git("/repo", "git config user") == COMMAND_USAGE && Starts(out, S_GIT_KEY));
  assert(Git("/repo", "git config user.9 x") == COMMAND_USAGE && Starts(out, S_GIT_KEY));
  assert(Git("/repo", "git config remote.origin.url x") == COMMAND_USAGE && Starts(out, S_GIT_KEY));
  assert(Git("/repo", "git config") == COMMAND_USAGE && Starts(out, S_GIT_USAGE));
  assert(Git("/repo", "git config a.b c d") == COMMAND_USAGE);
  assert(Git("/repo", "git") == COMMAND_USAGE && Starts(out, S_GIT_USAGE));
  assert(Git("/repo", "git frobnicate") == COMMAND_USAGE && Starts(out, S_GIT_UNKNOWN));
  assert(Git("/repo", "git config 'a.b") == COMMAND_USAGE && Starts(out, S_GIT_USAGE));
  Shell("cd '%s/repo' && git fsck --strict >/dev/null 2>&1 && git status --short", 0, result);
  assert(!result[0]);
}

// hash-object: IDs desktop Git agrees with; -w objects it reads (stored blocks, one past 65535
// bytes) and fsck accepts. cat-file: objects desktop Git compressed, and the module's own.
static void TestObjects(void) {
  char result[4096], expected[4096], command[512], id[64];
  Shell("cd '%s/repo' && printf 'one\\ntwo\\r\\nthree' > text.txt && : > empty.txt && "
    "head -c 70000 /dev/urandom > big.bin && mkdir -p d && printf x > d/x.txt", 0, 0);
  const char* files[] = {"text.txt", "empty.txt", "big.bin", "d/x.txt"};
  for (unsigned i = 0; i < 4; ++i) {
    snprintf(command, sizeof(command), "git -C '%%s/repo' hash-object '%s'", files[i]);
    Shell(command, 0, expected);
    snprintf(command, sizeof(command), "git hash-object %s", files[i]);
    { unsigned char r = Git("/repo", command); if (r || strcmp(Joined(), expected)) fprintf(stderr, "%s: %u [%s] [%s]\n", files[i], r, out, expected); assert(!r && !strcmp(Joined(), expected)); }
    snprintf(command, sizeof(command), "git hash-object -w %s", files[i]);
    assert(Git("/repo", command) == COMMAND_SUCCESS && !strcmp(Joined(), expected));
    assert(Git("/repo/d", i == 3 ? "git hash-object -w x.txt" : "git hash-object -w ../d/x.txt") == COMMAND_SUCCESS); // again: kept
    snprintf(command, sizeof(command), "cd '%%s/repo' && git cat-file -p %s | cmp - '%s' && echo same", expected, files[i]);
    Shell(command, 0, result);
    assert(!strcmp(result, "same"));
  }
  Shell("cd '%s/repo' && ls .git/objects | grep -c tmp_obj || true", 0, result);
  assert(!strcmp(result, "0"));
  Shell("cd '%s/repo' && git fsck --strict >/dev/null 2>&1 && echo ok", 0, result);
  assert(!strcmp(result, "ok"));
  // Outside a repository: hashing works, writing doesn't.
  assert(Git("/plain", "git hash-object file") == COMMAND_SUCCESS);
  Shell("git hash-object '%s/plain/file'", 0, expected);
  assert(!strcmp(Joined(), expected));
  assert(Git("/plain", "git hash-object -w file") == COMMAND_FAILURE && Starts(out, S_GIT_NOT_REPOSITORY));
  assert(Git("/repo", "git hash-object nothing") == COMMAND_FAILURE && Starts(out, S_TERMINAL_FILE_ERROR));
  assert(Git("/repo", "git hash-object") == COMMAND_USAGE && Starts(out, S_GIT_USAGE));

  // cat-file on desktop Git's own (compressed) objects: a blob, a tree, a commit.
  Shell("cd '%s/repo' && git add text.txt big.bin d/x.txt && GIT_AUTHOR_DATE='2026-01-02T03:04:05Z' "
    "GIT_COMMITTER_DATE='2026-01-02T03:04:05Z' git -c user.name=T -c user.email=t@x commit -qm 'first line' && "
    "git hash-object -w --stdin </dev/null >/dev/null && git rev-parse HEAD", 0, id);
  snprintf(command, sizeof(command), "git cat-file -t %.7s", id);
  assert(Git("/repo", command) == COMMAND_SUCCESS && !strcmp(out, "commit"));
  snprintf(command, sizeof(command), "git cat-file -s %.7s", id);
  Shell("cd '%s/repo' && git cat-file -s HEAD", 0, expected);
  assert(Git("/repo", command) == COMMAND_SUCCESS && !strcmp(Joined(), expected));
  snprintf(command, sizeof(command), "git cat-file -p %.9s", id);
  Shell("cd '%s/repo' && git cat-file -p HEAD | tr -d '\\n'", 0, expected);
  assert(Git("/repo", command) == COMMAND_SUCCESS && !strcmp(Joined(), expected));
  Shell("cd '%s/repo' && git rev-parse HEAD^{tree}", 0, id);
  snprintf(command, sizeof(command), "git cat-file -p %.9s", id);
  Shell("cd '%s/repo' && git cat-file -p HEAD^{tree} | tr '\\t' ' ' | tr -d '\\n'", 0, expected);
  assert(Git("/repo", command) == COMMAND_SUCCESS && !strcmp(Joined(), expected));
  snprintf(command, sizeof(command), "git cat-file -t %.7s", id);
  assert(Git("/repo", command) == COMMAND_SUCCESS && !strcmp(out, "tree"));
  Shell("cd '%s/repo' && git rev-parse HEAD:text.txt", 0, id);
  snprintf(command, sizeof(command), "git cat-file -p %.9s", id);
  assert(Git("/repo", command) == COMMAND_SUCCESS && !strcmp(out, "one|two|three"));
  Shell("cd '%s/repo' && git rev-parse HEAD:big.bin", 0, id);
  snprintf(command, sizeof(command), "git cat-file -s %.7s", id);
  assert(Git("/repo", command) == COMMAND_SUCCESS && !strcmp(out, "70000"));
  snprintf(command, sizeof(command), "git cat-file -e %.4s", id);
  assert(Git("/repo", command) == COMMAND_SUCCESS && !out[0]);
  // Desktop Git's compressed copy of big.bin (gc repacks loose; this one re-zlibs it at level 9).
  Shell("cd '%s/repo' && git -c core.compression=9 -c core.looseCompression=9 hash-object -w big.bin >/dev/null", 0, 0);
  assert(Git("/repo", command) == COMMAND_SUCCESS);
  // Missing, malformed and damaged objects.
  assert(Git("/repo", "git cat-file -e 0123456789") == COMMAND_FAILURE && !out[0]);
  assert(Git("/repo", "git cat-file -t 0123456789abc") == COMMAND_FAILURE && Starts(out, S_GIT_BAD_OBJECT));
  assert(Git("/repo", "git cat-file -t 012") == COMMAND_FAILURE && Starts(out, S_GIT_BAD_OBJECT));
  assert(Git("/repo", "git cat-file -t 01g34") == COMMAND_FAILURE && Starts(out, S_GIT_BAD_OBJECT));
  // A full ID still works (in a script's line it would fit), any case; a shared prefix is ambiguous.
  Shell("cd '%s/repo' && git rev-parse HEAD", 0, id);
  strcpy(state.cwd, "/repo");
  assert(GitRepository() && GitFindObject(id) == 1 && !strcmp(git_hex, id));
  for (char* p = id; *p; ++p) *p = (char)toupper(*p);
  assert(GitFindObject(id) == 1);
  snprintf(command, sizeof(command), "cd '%%s/repo/.git/objects/%.2s' && cp %s %.6sffffffffffffffffffffffffffffffff", id + 0, id + 2, id + 2);
  for (char* p = command; *p; ++p) if (*p >= 'A' && *p <= 'F') *p = (char)tolower(*p);
  Shell(command, 0, 0);
  for (char* p = id; *p; ++p) *p = (char)tolower(*p);
  snprintf(command, sizeof(command), "git cat-file -t %.8s", id);
  assert(Git("/repo", command) == COMMAND_FAILURE && Starts(out, S_GIT_AMBIGUOUS));
  snprintf(command, sizeof(command), "git cat-file -t %.10s", id);
  assert(Git("/repo", command) == COMMAND_SUCCESS && !strcmp(out, "commit"));
  snprintf(command, sizeof(command), "rm '%%s/repo/.git/objects/%.2s/%.6sffffffffffffffffffffffffffffffff'", id, id + 2);
  Shell(command, 0, 0);
  assert(Git("/repo", "git cat-file -x 01234") == COMMAND_USAGE && Starts(out, S_GIT_USAGE));
  Shell("cd '%s/repo' && git rev-parse HEAD:d/x.txt", 0, id);
  snprintf(command, sizeof(command), "cd '%%s/repo/.git/objects/%.2s' && chmod u+w %s && printf 'x' | dd of=%s bs=1 seek=12 conv=notrunc 2>/dev/null", id, id + 2, id + 2);
  Shell(command, 0, 0);
  snprintf(command, sizeof(command), "git cat-file -p %.9s", id);
  assert(Git("/repo", command) == COMMAND_FAILURE && Starts(out, S_GIT_OBJECT_BAD));
}


// Module's status lines against desktop Git's `status -sb` (not refreshing its index), the
// branch line apart (the mock's strings are ids).
static void SameStatus(const char* cwd, const char* repo) {
  char result[4096], lines[4096], command[512];
  const char* mine;
  const char* theirs;
  assert(Git(cwd, "git status") == COMMAND_SUCCESS);
  snprintf(command, sizeof(command), "cd '%%s%s' && git --no-optional-locks status -sb", repo);
  Shell(command, 0, result);
  strcpy(lines, out);
  for (char* p = lines; *p; ++p) if (*p == '|') *p = '\n';
  mine = strchr(lines, '\n');
  theirs = strchr(result, '\n');
  if (!mine || !theirs ? mine != theirs : strcmp(mine, theirs)) fprintf(stderr, "module:\n%s\ndesktop:\n%s\n", lines, result);
  assert(!mine || !theirs ? mine == theirs : !strcmp(mine, theirs));
}
static unsigned char Has(unsigned int id) {
  char prefix[16];
  snprintf(prefix, sizeof(prefix), "S%u ", id);
  return strstr(out, prefix) != 0;
}
static void WriteFile(const char* name, const char* text) {
  char real[PATH_SIZE + 64];
  FILE* f;
  Real(real, name);
  assert((f = fopen(real, "w")));
  fputs(text, f);
  fclose(f);
}

// add, status, ls-files and commit in a new repository; desktop Git reads every step, and its
// own index (extensions) and packed refs are read back.
static void TestCommits(void) {
  char result[4096], expected[4096], command[512];
  Shell("cd '%s' && mkdir -p work/b/d work/z work/u", 0, 0);
  Shell("mkdir -p '%s/work/sub' && git -C '%s/work/sub' init -q", root, 0);
  assert(Git("/work", "git init") == COMMAND_SUCCESS);
  assert(Git("/work", "git config user.name Ada") == COMMAND_SUCCESS);
  assert(Git("/work", "git config user.email ada@example.com") == COMMAND_SUCCESS);
  WriteFile("/work/a.txt", "alpha\n");
  WriteFile("/work/b/c.txt", "charlie\n");
  WriteFile("/work/b/d/e.txt", "echo\n");
  WriteFile("/work/b-x.txt", "dash\n");
  WriteFile("/work/b0.txt", "zero\n");
  WriteFile("/work/u/v.txt", "victor\n");
  // Nothing tracked: every top name untracked; the empty folder isn't; the other repository is.
  SameStatus("/work", "/work");
  assert(strstr(out, "## S") && strstr(out, "master"));
  assert(Git("/work", "git ls-files") == COMMAND_SUCCESS && !out[0]);
  // add: a file and a folder; desktop Git's IDs.
  assert(Git("/work", "git add a.txt b") == COMMAND_SUCCESS && !out[0]);
  Shell("cd '%s/work' && git ls-files -s | tr '\\t' ' '", 0, result);
  Shell("cd '%s/work' && for f in a.txt b/c.txt b/d/e.txt; do echo \"100644 $(git hash-object $f) 0 $f\"; done", 0, expected);
  if (strcmp(result, expected)) fprintf(stderr, "index:\n%s\nexpected:\n%s\n", result, expected);
  assert(!strcmp(result, expected));
  assert(Git("/work/b", "git ls-files") == COMMAND_SUCCESS && !strcmp(out, "a.txt|b/c.txt|b/d/e.txt"));
  SameStatus("/work/b", "/work");
  // commit: desktop Git's tree for the index, the identity, the clock's time, the logs.
  assert(Git("/work", "git commit -m 'first one'") == COMMAND_SUCCESS);
  assert(!strncmp(out, "[master", 7) && Has(S_GIT_ROOT_COMMIT) && strstr(Joined(), "] first one"));
  char committed[256];
  strcpy(committed, Joined());
  Shell("cd '%s/work' && git fsck --strict >/dev/null 2>&1 && git rev-parse HEAD^{tree}", 0, result);
  Shell("cd '%s/work' && git write-tree", 0, expected);
  assert(!strcmp(result, expected));
  Shell("cd '%s/work' && git log -1 --format='%%an <%%ae> %%at %%ai|%%cn %%ct|%%s|%%P' && git log -1 --format=%%h", 0, result);
  Shell("date -u -d '2026-12-10 09:30:15' +%%s", 0, expected);
  snprintf(command, sizeof(command), "Ada <ada@example.com> %s 2026-12-10 09:30:15 +0000|Ada %s|first one|", expected, expected);
  if (strncmp(result, command, strlen(command))) fprintf(stderr, "log: %s\nwanted: %s\n", result, command);
  assert(!strncmp(result, command, strlen(command)));
  assert(strstr(committed, strchr(result, '\n') + 1)); // the abbreviated ID it printed
  Shell("cd '%s/work' && git reflog --format='%%gs' && cat .git/logs/refs/heads/master | wc -l", 0, result);
  assert(!strcmp(result, "commit (initial): first one\n1"));
  SameStatus("/work", "/work");
  assert(Git("/work", "git commit -m again") == COMMAND_FAILURE && Starts(out, S_GIT_NOTHING));
  // Changes: a new size, a new time alone, a file gone, new files; then add -A and a second commit.
  WriteFile("/work/a.txt", "alpha, longer\n");
  Shell("touch -d '2030-01-01 00:00:02' '%s/work/b/c.txt' && rm '%s/work/b/d/e.txt'", root, 0);
  SameStatus("/work", "/work");
  assert(strstr(out, " M a.txt") && strstr(out, " D b/d/e.txt") && !strstr(out, "c.txt"));
  // status put c.txt's new time in its entry (in place: the checksum zeroed); desktop Git agrees.
  Shell("cd '%s/work' && git ls-files --debug b/c.txt | sed -n 's/.*mtime: \\([0-9]*\\):.*/\\1/p' && stat -c %%Y b/c.txt && "
    "tail -c 20 .git/index | od -An -tx1 | tr -d ' \\n' && echo && git ls-files -s | wc -l", 0, result);
  if (strncmp(result, "1893", 4)) fprintf(stderr, "refreshed: %s\n", result);
  { char* second = strchr(result, '\n'); assert(second && !strncmp(result, second + 1, second - result)); }
  assert(strstr(result, "\n0000000000000000000000000000000000000000\n"));
  SameStatus("/work", "/work");
  assert(Git("/work/u", "git add -A") == COMMAND_SUCCESS);
  SameStatus("/work", "/work");
  assert(strstr(out, "M  a.txt") && strstr(out, "D  b/d/e.txt") && strstr(out, "A  u/v.txt") && !strstr(out, "?? b") && strstr(out, "?? sub/"));
  assert(Git("/work", "git commit -m second") == COMMAND_SUCCESS && strstr(Joined(), "] second") && !Has(S_GIT_ROOT_COMMIT));
  Shell("cd '%s/work' && git fsck --strict >/dev/null 2>&1 && git log --format=%%s | tr '\\n' ' ' && git status --porcelain", 0, result);
  assert(!strcmp(result, "second first one ?? sub/"));
  // Desktop Git's own index (a cache-tree extension) and packed refs; then a third commit here.
  Shell("cd '%s/work' && git -c user.name=D -c user.email=d@x commit -q --allow-empty -m desktop && git pack-refs --all && "
    "test ! -e .git/refs/heads/master && git status -s >/dev/null && git write-tree >/dev/null && grep -q TREE .git/index", 0, 0);
  Shell("cd '%s/work' && git ls-files", 0, result);
  assert(Git("/work", "git ls-files") == COMMAND_SUCCESS);
  for (char* p = out; *p; ++p) if (*p == '|') *p = '\n';
  assert(!strcmp(out, result));
  WriteFile("/work/z/new.txt", "new\n");
  SameStatus("/work", "/work");
  assert(Git("/work", "git add z/new.txt") == COMMAND_SUCCESS);
  assert(Git("/work", "git commit -m third") == COMMAND_SUCCESS);
  Shell("cd '%s/work' && git fsck --strict >/dev/null 2>&1 && git log --format=%%s | tr '\\n' ' ' && git status --porcelain", 0, result);
  assert(!strcmp(result, "third desktop second first one ?? sub/"));
  // -F: a message from a file, cleaned up as desktop Git's stripspace does; the subject (first
  // paragraph joined) in the summary and the reflog.
  WriteFile("/work/z/more.txt", "more\n");
  assert(Git("/work", "git add z") == COMMAND_SUCCESS);
  WriteFile("/work/msg.txt", "\n  \nTwo-line   \nsubject\t\r\n\n\n\n# kept, not a comment\nbody line  \n\n  \n");
  assert(Git("/work/z", "git commit -F ../msg.txt") == COMMAND_SUCCESS && strstr(Joined(), "] Two-line subject"));
  Shell("cd '%s/work' && git fsck --strict >/dev/null 2>&1 && git cat-file commit HEAD | sed '1,/^$/d' > got.txt && "
    "git stripspace < msg.txt | cmp - got.txt && git log -1 --format=%%s && git reflog -1 --format=%%gs && rm got.txt", 0, result);
  if (strcmp(result, "Two-line subject\ncommit: Two-line subject")) fprintf(stderr, "-F: %s\n", result);
  assert(!strcmp(result, "Two-line subject\ncommit: Two-line subject"));
  WriteFile("/work/blank.txt", " \n\t\n");
  WriteFile("/work/a.txt", "alpha, F\n");
  assert(Git("/work", "git add a.txt") == COMMAND_SUCCESS);
  assert(Git("/work", "git commit -F blank.txt") == COMMAND_FAILURE && Starts(out, S_GIT_EMPTY_MESSAGE));
  assert(Git("/work", "git commit --file nofile.txt") == COMMAND_FAILURE && Starts(out, S_TERMINAL_FILE_ERROR));
  assert(Git("/work", "git commit -m 'spaced  '") == COMMAND_SUCCESS && strstr(Joined(), "] spaced"));
  Shell("cd '%s/work' && git log -1 --format=%%B | od -An -c | tr -s ' '", 0, result);
  assert(!strcmp(result, " s p a c e d \\n \\n")); // its text "spaced\n", then log's own newline
  Shell("rm -f '%s/work/msg.txt' '%s/work/blank.txt'", root, 0);
  // Bad paths, no identity, no clock, a damaged index.
  assert(Git("/work", "git add nothing") == COMMAND_FAILURE && Starts(out, S_GIT_NO_MATCH));
  assert(Git("/work", "git add ../plain") == COMMAND_FAILURE && Starts(out, S_GIT_OUTSIDE));
  assert(Git("/work", "git add .git/HEAD") == COMMAND_FAILURE && Starts(out, S_GIT_OUTSIDE));
  assert(Git("/work", "git add") == COMMAND_USAGE && Starts(out, S_GIT_USAGE));
  assert(Git("/work", "git commit") == COMMAND_USAGE && Starts(out, S_GIT_COMMIT_USAGE));
  assert(Git("/work", "git commit -m ' '") == COMMAND_FAILURE && Starts(out, S_GIT_EMPTY_MESSAGE));
  assert(Git("/work", "git commit -x y") == COMMAND_USAGE && Starts(out, S_GIT_COMMIT_USAGE));
  WriteFile("/work/a.txt", "alpha, again\n");
  assert(Git("/work", "git add a.txt") == COMMAND_SUCCESS);
  clock_set = 0;
  assert(Git("/work", "git commit -m x") == COMMAND_FAILURE && Starts(out, S_GIT_CLOCK));
  clock_set = 1;
  Shell("git -C '%s/work' config --unset user.email", 0, 0);
  assert(Git("/work", "git commit -m x") == COMMAND_FAILURE && Starts(out, S_GIT_IDENTITY));
  Shell("cd '%s/work' && printf 'XXXX' | dd of=.git/index bs=1 seek=0 conv=notrunc 2>/dev/null", 0, 0);
  assert(Git("/work", "git status") == COMMAND_FAILURE && Has(S_GIT_INDEX_BAD));
  assert(Git("/work", "git add a.txt") == COMMAND_FAILURE && Starts(out, S_GIT_INDEX_BAD));
}

// .gitignore and info/exclude: status hides what desktop Git hides, add leaves it out unless it's
// tracked or forced.
static void TestIgnore(void) {
  char result[4096];
  Shell("cd '%s' && mkdir -p ign/build ign/docs/a/b ign/deep/logs ign/sub ign/only ign/keep", 0, 0);
  assert(Git("/ign", "git init") == COMMAND_SUCCESS);
  WriteFile("/ign/.gitignore", "*.o\n# a comment\n\nbuild/\n!keep.o\n/top.txt\ndocs/**/*.tmp\nlogs\n\\#hash\n[Tt]emp?.c\nkeep/*\n!keep/in.txt\n");
  WriteFile("/ign/.git/info/exclude", "excluded.txt\r\n");
  WriteFile("/ign/sub/.gitignore", "!x.o\nlocal.txt  \n");
  const char* files[] = {"a.c", "x.o", "Y.O", "keep.o", "top.txt", "sub/top.txt", "sub/x.o", "sub/local.txt", "local.txt",
    "build/out.bin", "build/keep.o", "docs/a/b/c.tmp", "docs/d.tmp", "docs/readme", "logs", "deep/logs/x", "#hash",
    "Temp1.c", "temp22.c", "only/z.o", "excluded.txt", "keep/in.txt", "keep/out.txt"};
  for (unsigned i = 0; i < sizeof(files) / sizeof(files[0]); ++i) {
    char name[64];
    snprintf(name, sizeof(name), "/ign/%s", files[i]);
    WriteFile(name, files[i]);
  }
  SameStatus("/ign", "/ign");
  assert(!strstr(out, "x.o") && !strstr(out, "build") && !strstr(out, "only") && strstr(out, "?? keep.o"));
  SameStatus("/ign/sub", "/ign");
  // add: what isn't ignored; desktop Git then sees nothing untracked and nothing ignored tracked.
  assert(Git("/ign", "git add --all") == COMMAND_SUCCESS);
  Shell("cd '%s/ign' && git status --porcelain --untracked-files=all | grep -v '^A  ' ; git ls-files -ci --exclude-standard", 0, result);
  if (result[0]) fprintf(stderr, "after add --all:\n%s\n", result);
  assert(!result[0]);
  Shell("cd '%s/ign' && git ls-files | wc -l", 0, result);
  assert(!strcmp(result, "10"));
  SameStatus("/ign", "/ign");
  // Naming an ignored path refuses it; -f adds it, and tracked it's like any file.
  assert(Git("/ign", "git add x.o") == COMMAND_FAILURE && Starts(out, S_GIT_IGNORED));
  assert(Git("/ign", "git add build") == COMMAND_FAILURE && Starts(out, S_GIT_IGNORED));
  assert(Git("/ign", "git add build/out.bin") == COMMAND_FAILURE && Starts(out, S_GIT_IGNORED));
  assert(Git("/ign", "git add -f x.o build/out.bin") == COMMAND_SUCCESS);
  SameStatus("/ign", "/ign");
  assert(strstr(out, "A  x.o") && strstr(out, "A  build/out.bin"));
  WriteFile("/ign/build/out.bin", "changed, longer\n");
  SameStatus("/ign", "/ign");
  assert(strstr(out, "AM build/out.bin"));
  assert(Git("/ign", "git add --all") == COMMAND_SUCCESS);
  SameStatus("/ign", "/ign");
  assert(strstr(out, "A  build/out.bin") && !strstr(out, "build/keep.o"));
  Shell("cd '%s/ign' && git diff --cached --quiet build/out.bin; git diff --quiet build/out.bin && echo same", 0, result);
  assert(!strcmp(result, "same"));
}

int main(void) {
  BrowseContext context = {0};
  FileEntry entry;
  assert(mkdtemp(root));
  c = &context;
  c->stride = 40;
  c->entry = &entry;
  TestInit();
  TestConfig();
  TestObjects();
  TestCommits();
  TestIgnore();
  Shell("rm -rf '%s'", 0, 0);
  printf("Git module: init, config, hash-object, cat-file, add, status, ls-files, commit and .gitignore against desktop Git passed\n");
  return 0;
}
