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
#include "../modules/git/git_inflate.c"
#undef STOP_INPUT
#include "../modules/git/git_object.c"

static char root[] = "/tmp/fatpak-git-XXXXXX";
static unsigned char memory[3][512], window[64][512];
unsigned char* psram_window;
void psram_select(unsigned int block) {
  if (block >= GIT_WINDOW_BLOCK && block < GIT_WINDOW_BLOCK + 64) { psram_window = window[block - GIT_WINDOW_BLOCK]; return; }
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
  case STREAM_READ_OPEN: case STREAM_REPLACE_OPEN:
    Real(name, s->data);
    if (op == STREAM_READ_OPEN && !stat(name, &st) && S_ISDIR(st.st_mode)) return 4;
    if (!(f = fopen(name, op == STREAM_READ_OPEN ? "rb" : "wb"))) return Errno();
    memcpy(s->handle, &f, sizeof(f));
    if (op == STREAM_READ_OPEN) { // FIL's size (StreamSize)
      stat(name, &st);
      for (int i = 0; i < 4; ++i) s->handle[STREAM_SIZE_AT + i] = (unsigned char)(st.st_size >> (8 * i));
    }
    return 0;
  case STREAM_READ: s->done = (unsigned int)fread((void*)s->data, 1, s->count, f); return 0;
  case STREAM_WRITE: s->done = (unsigned int)fwrite(s->data, 1, s->count, f); return 0;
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
unsigned char ModDirectory(unsigned char mode, const char* path, void* entry) {
  char name[PATH_SIZE + 64];
  struct dirent* d;
  FileEntry* e = entry;
  if (mode == FS_DIR_OPEN) { Real(name, path); return !(listing = opendir(name)); }
  if (mode == FS_DIR_CLOSE) { closedir(listing); return 0; }
  assert(mode == FS_DIR_NEXT);
  do d = readdir(listing); while (d && d->d_name[0] == '.' && (!d->d_name[1] || (d->d_name[1] == '.' && !d->d_name[2])));
  strcpy(e->name, d ? d->d_name : "");
  e->dir = d && d->d_type == DT_DIR;
  return 0;
}

// One git line typed at cwd: its status; its rows joined into out.
static char out[4096];
static unsigned char Git(const char* cwd, const char* typed) {
  TerminalCommandContext request = {0};
  unsigned long first;
  unsigned char i;
  strcpy(state.cwd, cwd);
  strcpy(state.history[0], typed);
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
  assert(FindObject(id) == 1 && !strcmp(git_hex, id));
  for (char* p = id; *p; ++p) *p = (char)toupper(*p);
  assert(FindObject(id) == 1);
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
  Shell("rm -rf '%s'", 0, 0);
  printf("Git module: init, config, hash-object and cat-file against desktop Git passed\n");
  return 0;
}
