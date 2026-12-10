// GIT.MOD's formats (modules/git/git_core.c) against desktop Git: object IDs, loose objects that
// `git cat-file` and `git fsck --strict` accept, tree order, commits and dates. Needs git and sha1sum.
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include "../modules/git/git_core.h"

static char repo[] = "/tmp/fatpak-git-core-XXXXXX";

// A shell command's output (trailing newlines dropped); asserts it ran.
static void Run(const char* command, char* out, size_t size) {
  FILE* p = popen(command, "r");
  size_t n;
  assert(p);
  n = fread(out, 1, size - 1, p);
  out[n] = 0;
  while (n && out[n - 1] == '\n') out[--n] = 0;
  assert(pclose(p) == 0);
}
static void Id(char* hex, unsigned char type, const unsigned char* data, unsigned int n) {
  char header[GIT_HEADER_MAX];
  unsigned char id[GIT_ID_SIZE];
  GitSha1 s;
  GitSha1Start(&s);
  GitSha1Add(&s, (const unsigned char*)header, GitHeader(header, type, n));
  GitSha1Add(&s, data, n);
  GitSha1End(&s, id);
  GitHex(hex, id);
}
// The object as GIT.MOD will write it: header and data through stored blocks of up to 512 bytes
// (its chunks), into the repository's objects folder. Returns its hex ID.
static void Write(char* hex, unsigned char type, const unsigned char* data, unsigned int n) {
  char header[GIT_HEADER_MAX], path[512];
  unsigned char chunk[512 + GIT_HEADER_MAX], block[GIT_STORED_HEADER], end[GIT_ZLIB_END], z[GIT_ZLIB_HEADER];
  unsigned int length = GitHeader(header, type, n), at = 0, part;
  GitU32 adler;
  FILE* f;
  Id(hex, type, data, n);
  snprintf(path, sizeof(path), "%s/.git/objects/%.2s", repo, hex);
  mkdir(path, 0700);
  snprintf(path, sizeof(path), "%s/.git/objects/%.2s/%s", repo, hex, hex + 2);
  assert((f = fopen(path, "wb")));
  GitZlibStart(&adler, z);
  fwrite(z, 1, sizeof(z), f);
  memcpy(chunk, header, length); // the header shares the first block
  do {
    part = n - at > 512 ? 512 : n - at;
    memcpy(chunk + length, data + at, part);
    GitStoredHeader(block, length + part);
    GitAdler(&adler, chunk, length + part);
    fwrite(block, 1, sizeof(block), f);
    fwrite(chunk, 1, length + part, f);
    at += part;
    length = 0;
  } while (at < n);
  GitZlibEnd(adler, end);
  fwrite(end, 1, sizeof(end), f);
  fclose(f);
}
static void HashObject(char* hex, const char* type, const unsigned char* data, unsigned int n) {
  char command[600], file[300];
  FILE* f;
  snprintf(file, sizeof(file), "%s/input", repo);
  assert((f = fopen(file, "wb")));
  fwrite(data, 1, n, f);
  fclose(f);
  snprintf(command, sizeof(command), "git hash-object -t %s --literally '%s'", type, file);
  Run(command, hex, GIT_HEX_SIZE + 2);
}

static void TestSha1(void) {
  static const struct { const char* text; const char* id; } vectors[] = {
    {"", "da39a3ee5e6b4b0d3255bfef95601890afd80709"},
    {"abc", "a9993e364706816aba3e25717850c26c9cd0d89d"},
    {"abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq", "84983e441c3bd26ebaae4aa1f95129e5e54670f1"}};
  unsigned char id[GIT_ID_SIZE], data[200];
  char hex[GIT_HEX_SIZE + 1], command[600], expected[100];
  unsigned int i;
  GitSha1 s;
  for (i = 0; i < sizeof(vectors) / sizeof(vectors[0]); ++i) {
    GitSha1Start(&s);
    GitSha1Add(&s, (const unsigned char*)vectors[i].text, strlen(vectors[i].text));
    GitSha1End(&s, id);
    GitHex(hex, id);
    assert(!strcmp(hex, vectors[i].id));
  }
  // A million 'a's in uneven pieces.
  memset(data, 'a', sizeof(data));
  GitSha1Start(&s);
  for (i = 0; i < 1000000; i += 199) GitSha1Add(&s, data, 1000000 - i < 199 ? 1000000 - i : 199);
  GitSha1End(&s, id);
  GitHex(hex, id);
  assert(!strcmp(hex, "34aa973cd4c4daa4f61eeb2bdbad27316534016f"));
  // Every length across the padding's edges (55, 56, 63, 64, ...), against sha1sum.
  for (i = 0; i < 200; ++i) data[i] = (unsigned char)(i * 37 + 11);
  for (i = 0; i <= 130; ++i) {
    FILE* f;
    char file[300];
    snprintf(file, sizeof(file), "%s/input", repo);
    assert((f = fopen(file, "wb")));
    fwrite(data, 1, i, f);
    fclose(f);
    snprintf(command, sizeof(command), "sha1sum '%s' | cut -c1-40", file);
    Run(command, expected, sizeof(expected));
    GitSha1Start(&s);
    GitSha1Add(&s, data, i);
    GitSha1End(&s, id);
    GitHex(hex, id);
    assert(!strcmp(hex, expected));
  }
  assert(GitUnhex(id, "a9993e364706816aba3e25717850c26c9cd0d89d") && id[0] == 0xA9 && id[19] == 0x9D);
  assert(!GitUnhex(id, "A9993e364706816aba3e25717850c26c9cd0d89d")); // Git's IDs are lowercase
  assert(!GitUnhex(id, "a9993e364706816aba3e25717850c26c9cd0d89")); // short
  assert(!GitUnhex(id, "a9993e364706816aba3e25717850c26c9cd0d89dd")); // long
}

static void TestBlobs(void) {
  static unsigned char big[70000];
  const unsigned char text[] = "hello, Game Boy\r\n\0binary\xff";
  char ours[GIT_HEX_SIZE + 1], theirs[GIT_HEX_SIZE + 2], command[600], out[100];
  unsigned int i, sizes[] = {0, 1, sizeof(text) - 1, 494, 495, 512, 70000};
  for (i = 0; i < sizeof(big); ++i) big[i] = (unsigned char)(i * 7 + i / 251);
  memcpy(big, text, sizeof(text) - 1);
  for (i = 0; i < sizeof(sizes) / sizeof(sizes[0]); ++i) {
    Write(ours, GIT_BLOB, big, sizes[i]);
    HashObject(theirs, "blob", big, sizes[i]);
    assert(!strcmp(ours, theirs));
    // Desktop Git inflates it back to the same bytes.
    snprintf(command, sizeof(command), "cd '%s' && git cat-file -s %s && git cat-file blob %s | cmp -s - input && echo same", repo, ours, ours);
    Run(command, out, sizeof(out));
    snprintf(theirs, sizeof(theirs), "%u\nsame", sizes[i]);
    assert(!strcmp(out, theirs));
  }
}

// A tree of the given entries (any order in), sorted as Git sorts them.
typedef struct { unsigned char mode; const char* name; char id[GIT_HEX_SIZE + 1]; } Entry;
static int Compare(const void* a, const void* b) {
  const Entry *x = a, *y = b;
  return GitTreeOrder(x->name, x->mode == GIT_MODE_TREE, y->name, y->mode == GIT_MODE_TREE);
}
static unsigned int Tree(unsigned char* out, Entry* entries, unsigned int count) {
  unsigned int i, n = 0;
  qsort(entries, count, sizeof(Entry), Compare);
  for (i = 0; i < count; ++i) {
    n += GitTreeEntry((char*)out + n, entries[i].mode, entries[i].name);
    assert(GitUnhex(out + n, entries[i].id));
    n += GIT_ID_SIZE;
  }
  return n;
}
static void TestTrees(char* tree_hex) {
  Entry sub[1] = {{GIT_MODE_FILE, "inner.asm", ""}};
  // "foo-bar" < "foo.c" < "foo" as a tree ("foo/") < "foo0"; "bar" the file and "bar.x" too.
  Entry top[] = {{GIT_MODE_FILE, "foo0", ""}, {GIT_MODE_TREE, "foo", ""}, {GIT_MODE_FILE, "foo.c", ""},
    {GIT_MODE_FILE, "foo-bar", ""}, {GIT_MODE_EXEC, "run.sh", ""}, {GIT_MODE_FILE, "bar.x", ""},
    {GIT_MODE_FILE, "bar", ""}, {GIT_MODE_FILE, "Zed", ""}, {GIT_MODE_FILE, "caf\xc3\xa9.txt", ""}};
  unsigned char data[2048];
  char mktree[4096], command[8192], theirs[GIT_HEX_SIZE + 2], out[200];
  unsigned int i, n, at = 0;
  const unsigned char content[] = "ld a, 1\n";
  for (i = 0; i < sizeof(top) / sizeof(top[0]); ++i) Write(top[i].id, GIT_BLOB, (const unsigned char*)top[i].name, strlen(top[i].name));
  Write(sub[0].id, GIT_BLOB, content, sizeof(content) - 1);
  n = Tree(data, sub, 1);
  Write(top[1].id, GIT_TREE, data, n); // top[1] is "foo", the tree
  n = Tree(data, top, sizeof(top) / sizeof(top[0]));
  Write(tree_hex, GIT_TREE, data, n);
  for (i = 0; i < sizeof(top) / sizeof(top[0]); ++i)
    at += snprintf(mktree + at, sizeof(mktree) - at, "%s %s %s\t%s\n", top[i].mode == GIT_MODE_TREE ? "040000" : top[i].mode == GIT_MODE_EXEC ? "100755" : "100644",
      top[i].mode == GIT_MODE_TREE ? "tree" : "blob", top[i].id, top[i].name);
  snprintf(command, sizeof(command), "cd '%s' && printf '%%s' '%s' | git mktree", repo, mktree);
  Run(command, theirs, sizeof(theirs));
  assert(!strcmp(tree_hex, theirs));
  assert(!strcmp(top[0].name, "Zed") && !strcmp(top[4].name, "foo-bar") && !strcmp(top[5].name, "foo.c") && !strcmp(top[6].name, "foo") && !strcmp(top[7].name, "foo0"));
  snprintf(command, sizeof(command), "cd '%s' && git ls-tree -r %s | wc -l", repo, tree_hex);
  Run(command, out, sizeof(out));
  assert(atoi(out) == 9);
  assert(GitTreeOrder("a", 0, "a", 0) == 0 && GitTreeOrder("a", 0, "a", 1) < 0 && GitTreeOrder("a", 1, "a.b", 0) > 0 && GitTreeOrder("a", 1, "a0", 0) < 0);
}

static void TestCommits(const char* tree) {
  static const struct { unsigned int year; unsigned char month, day, hour, minute, second; } dates[] = {
    {1970, 1, 1, 0, 0, 0}, {1999, 12, 31, 23, 59, 59}, {2000, 2, 29, 12, 0, 0}, {2000, 3, 1, 0, 0, 1},
    {2024, 2, 29, 6, 30, 0}, {2026, 12, 9, 18, 45, 7}, {2100, 3, 1, 0, 0, 0}, {2106, 2, 7, 6, 28, 15}};
  char body[1024], command[2048], expected[40], first[GIT_HEX_SIZE + 2], ours[GIT_HEX_SIZE + 1], out[2048];
  unsigned int i, n;
  GitU32 when;
  for (i = 0; i < sizeof(dates) / sizeof(dates[0]); ++i) {
    snprintf(command, sizeof(command), "date -u -d '%04u-%02u-%02u %02u:%02u:%02u' +%%s", dates[i].year, dates[i].month, dates[i].day, dates[i].hour, dates[i].minute, dates[i].second);
    Run(command, expected, sizeof(expected));
    when = GitUnixTime(dates[i].year, dates[i].month, dates[i].day, dates[i].hour, dates[i].minute, dates[i].second);
    assert(strtoul(expected, 0, 10) == when);
  }
  assert(GitDecimal(out, 0) == 1 && !strcmp(out, "0") && GitDecimal(out, 4294967295UL) == 10 && !strcmp(out, "4294967295"));
  // A root commit and its child, as `git commit-tree` writes them for the same people and times.
  when = GitUnixTime(2026, 12, 9, 18, 45, 7);
  for (i = 0; i < 2; ++i) {
    n = snprintf(body, sizeof(body), "tree %s\n", tree);
    if (i) n += snprintf(body + n, sizeof(body) - n, "parent %s\n", first);
    n += GitPerson(body + n, "author", "Game Boy", "gb@example.com", when, -300);
    n += GitPerson(body + n, "committer", "Game Boy", "gb@example.com", when + 61, 90);
    n += snprintf(body + n, sizeof(body) - n, "\n%s\n", i ? "Second" : "First commit");
    Write(ours, GIT_COMMIT, (const unsigned char*)body, n);
    snprintf(command, sizeof(command), "cd '%s' && GIT_AUTHOR_NAME='Game Boy' GIT_AUTHOR_EMAIL=gb@example.com GIT_AUTHOR_DATE='@%lu -0500' "
      "GIT_COMMITTER_NAME='Game Boy' GIT_COMMITTER_EMAIL=gb@example.com GIT_COMMITTER_DATE='@%lu +0130' git commit-tree %s %s%s -m '%s'",
      repo, (unsigned long)when, (unsigned long)when + 61, tree, i ? "-p " : "", i ? first : "", i ? "Second" : "First commit");
    Run(command, i ? out : first, i ? sizeof(out) : sizeof(first));
    assert(!strcmp(ours, i ? out : first));
  }
  // The history works: a branch on it, logged and checked strictly.
  snprintf(command, sizeof(command), "cd '%s' && git update-ref refs/heads/main %s && git log --format=%%s main | tr '\\n' ,", repo, ours);
  Run(command, out, sizeof(out));
  assert(!strcmp(out, "Second,First commit,"));
  snprintf(command, sizeof(command), "cd '%s' && git fsck --strict --no-dangling 2>&1 && echo clean", repo);
  Run(command, out, sizeof(out));
  if (strcmp(out, "clean")) fprintf(stderr, "fsck: %s\n", out);
  assert(!strcmp(out, "clean"));
}

int main(void) {
  char command[600], out[200], tree[GIT_HEX_SIZE + 1];
  assert(mkdtemp(repo));
  snprintf(command, sizeof(command), "git init -q -b main '%s' && echo ok", repo);
  Run(command, out, sizeof(out));
  TestSha1();
  TestBlobs();
  TestTrees(tree);
  TestCommits(tree);
  snprintf(command, sizeof(command), "rm -rf '%s'", repo);
  assert(!system(command));
  printf("Git core: SHA-1, stored-block loose objects, tree order, commits and dates match desktop Git\n");
  return 0;
}
