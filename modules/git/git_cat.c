// git cat-file (-t | -s | -e | -p) <id>, and finding an object by an abbreviated ID. On page 3
// with the object reader.
#include "git_module.h"

static unsigned char Is(const char* a, const char* b) {
  while (*a && *a == *b) { ++a; ++b; }
  return *a == *b;
}

// An object named by 4 to 40 hex digits (any case): 1 when it's one object, its file in git_other
// and its ID in git_hex; 2 when the abbreviation names more than one; 0 none. A typed line has
// room for only part of an ID, so abbreviations are what the terminal mostly gets.
unsigned char GitFindObject(const char* id) {
  unsigned char n = 0, i, k, ch, found = 0;
  char* rest;
  FileEntry* entry = git_entry;
  while (id[n]) ++n;
  if (n < 4 || n > GIT_HEX_SIZE) return 0;
  for (i = 0; i < n; ++i) {
    ch = id[i] | 0x20;
    if (!((ch >= '0' && ch <= '9') || (ch >= 'a' && ch <= 'f'))) return 0;
    git_hex[i] = ch;
  }
  git_hex[n] = 0;
  rest = GitObjectName(); // objects/xx/<the rest typed>
  if (n == GIT_HEX_SIZE) return 1;
  while (*rest) ++rest;
  rest -= n - 1; // its slash: list objects/xx
  *rest = 0;
  if (ModDirectory(FS_DIR_OPEN, git_other, 0)) return 0;
  while (!ModDirectory(FS_DIR_NEXT, 0, entry) && entry->name[0]) {
    for (i = 2; i < n && (entry->name[i - 2] | 0x20) == git_hex[i]; ++i);
    for (k = 0; entry->name[k]; ++k);
    if (i < n || k != GIT_HEX_SIZE - 2) continue;
    if (found++) break;
    for (i = 2; i < GIT_HEX_SIZE; ++i) git_hex[i] = entry->name[i - 2] | 0x20;
  }
  ModDirectory(FS_DIR_CLOSE, 0, 0);
  if (found != 1) return found ? 2 : 0;
  git_hex[GIT_HEX_SIZE] = 0;
  GitObjectName();
  return 1;
}

static const char* const type_words[] = {"blob", "tree", "commit", "tag"};
void GitCatFile(void) {
  unsigned char how, result;
  const char* a;
  char* d;
  if (git_args != 4) { GitSay(S_GIT_USAGE); return; }
  a = git_arg[2];
  how = Is(a, "-t") ? GIT_OBJECT_TYPE : Is(a, "-s") ? GIT_OBJECT_SIZE :
    Is(a, "-e") ? GIT_OBJECT_EXISTS : Is(a, "-p") ? GIT_OBJECT_PRINT : 0xFF;
  if (how == 0xFF) { GitSay(S_GIT_USAGE); return; }
  if (!GitRepository()) { GitFail(S_GIT_NOT_REPOSITORY); return; }
  result = GitFindObject(git_arg[3]);
  if (result == 1) {
    result = GitObjectRead(git_other, how);
    result = result == GIT_OBJECT_BAD ? 3 : result ? 0 : 1;
  }
  else if (result) result = 2;
  if (result != 1) { // 0 none, 2 ambiguous, 3 damaged
    GitStatus(COMMAND_FAILURE);
    if (how != GIT_OBJECT_EXISTS || result == 3) GitSay(result == 3 ? S_GIT_OBJECT_BAD : result ? S_GIT_AMBIGUOUS : S_GIT_BAD_OBJECT);
    return;
  }
  GitStatus(COMMAND_SUCCESS);
  if (how == GIT_OBJECT_TYPE) {
    for (a = type_words[git_object_type], d = git_text; (*d = *a); ++a, ++d);
    GitPrint(git_text);
  }
  else if (how == GIT_OBJECT_SIZE) { GitDecimal(git_hex, git_object_size); GitPrint(git_hex); }
}
