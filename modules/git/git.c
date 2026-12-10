// GIT.MOD: the terminal's git command (notes/GIT.md). TERMCMD checked nothing past the
// command's name and left the whole line in state.history[0]; the host runs this like
// TERMREAD. A wide module: no frame waits (no paging, no stop key). The formats are in
// git_core.c on page 2, objects and the inflater on page 3 (git_module.h); literals passed
// there must be copied to WRAM first.
#include "../terminal/terminal_console.h"
#include "../terminal/terminal_path.h"
#include "git_module.h"
#include "git_inflate.h"

#define ARGS 8
static char words[FIELD_MAX + 1];
static char* arg[ARGS];
static unsigned char args;
#define io_error git_io_error
ModuleStream git_in, git_out;
char git_text[130];
unsigned char git_id[GIT_ID_SIZE];
char git_hex[GIT_HEX_SIZE + 1];
static char gitdir[PATH_SIZE + 24], other[PATH_SIZE + 24], lock[PATH_SIZE + 24]; // the repository's .git, a file in it, config.lock or a new object
static char in_chunk[64], out_chunk[64];
static unsigned char in_at, in_got, out_n, out_last;

// One command runs at a time: the inflater's tables (1 KB) hold the others' buffers too.
GitInflateTables git_inflate_tables;
typedef struct {
  char section[32], key[32], name[32], current[32], value[WIDTH + 1], found[WIDTH + 1];
} GitConfigBuffers;
typedef char GitBuffersFit[sizeof(GitConfigBuffers) <= sizeof(GitInflateTables) && sizeof(GitWriteBuffers) <= sizeof(GitInflateTables) ? 1 : -1];
#define config_buffers (*(GitConfigBuffers*)&git_inflate_tables)

void GitPrint(const char* text) { Print(text); }

#include "../terminal/terminal_say.h"
static void Fail(unsigned int id) {
  state.last_status = COMMAND_FAILURE;
  Say(id);
}

// Words as the shell splits them: blanks, quotes, backslashes.
static unsigned char Split(void) {
  const char* s = state.history[0];
  char* d = words;
  unsigned char quote = 0, active = 0, ch;
  args = 0;
  while ((ch = *s++)) {
    if (!quote && (ch == ' ' || ch == '\t')) {
      if (active) { *d++ = 0; active = 0; }
      continue;
    }
    if (!active) {
      if (args == ARGS) return 0;
      arg[args++] = d;
      active = 1;
    }
    if (ch == '\\' && quote != '\'') { if (!(ch = *s++)) return 0; }
    else if (ch == '\'' || ch == '"') {
      if (!quote) { quote = ch; continue; }
      if (quote == ch) { quote = 0; continue; }
    }
    *d++ = ch;
  }
  *d = 0;
  return !quote;
}

static unsigned char Op(ModuleStream* s, unsigned char op, const char* name) {
  s->data = name;
  return ModStream(op, s);
}
// gitdir + "/" + file, into other.
static char* Name(const char* file) {
  Copy(Copy(Copy(other, gitdir), "/"), file);
  return other;
}

static unsigned int Next(void) { // a byte of git_in, 0x100 at its end (io_error on a failed read)
  if (in_at == in_got) {
    git_in.data = in_chunk;
    git_in.count = sizeof(in_chunk);
    if (ModStream(STREAM_READ, &git_in)) { io_error = 1; return 0x100; }
    in_at = 0;
    if (!(in_got = (unsigned char)git_in.done)) return 0x100;
  }
  return (unsigned char)in_chunk[in_at++];
}
static void Drain(void) {
  if (!out_n) return;
  git_out.data = out_chunk;
  git_out.count = out_n;
  if (ModStream(STREAM_WRITE, &git_out) || git_out.done != out_n) io_error = 1;
  out_n = 0;
}
static void Emit(char ch) {
  out_chunk[out_n++] = ch;
  out_last = ch;
  if (out_n == sizeof(out_chunk)) Drain();
}
static void Emits(const char* s) { while (*s) Emit(*s++); }
// A new file with text: 0, or FatFs's error (8: it exists, kept).
static unsigned char Create(const char* file, const char* text) {
  unsigned char error;
  if (!Op(&git_in, STREAM_READ_OPEN, Name(file))) { ModStream(STREAM_CLOSE, &git_in); return 8; }
  if ((error = Op(&git_out, STREAM_REPLACE_OPEN, other))) return error;
  io_error = out_n = 0;
  Emits(text);
  Drain();
  return ModStream(STREAM_CLOSE, &git_out) | io_error;
}

// git init [folder]: the folders and files desktop Git needs to call it a repository.
// An existing one keeps its HEAD and config (Git's "reinitialized").
static const char* const folders[] = {"objects", "objects/info", "objects/pack", "refs", "refs/heads", "refs/tags", "info"};
static void Init(void) {
  unsigned char i, error, again;
  if (args > 3) { Say(S_GIT_USAGE); return; }
  if (!Resolve(args == 3 ? (const char*)arg[2] : ".")) { Say(S_TERMINAL_BAD_PATH); return; }
  if (*path && (error = Op(&git_out, STREAM_MKDIR, path)) && error != 8) goto failed;
  Copy(Copy(gitdir, path), "/.git");
  error = Op(&git_out, STREAM_MKDIR, gitdir);
  again = error == 8;
  if (error && !again) goto failed;
  for (i = 0; i < sizeof(folders) / sizeof(folders[0]); ++i)
    if ((error = Op(&git_out, STREAM_MKDIR, Name(folders[i]))) && error != 8) goto failed;
  if ((error = Create("HEAD", "ref: refs/heads/master\n")) && error != 8) goto failed;
  // The card is FAT: no executable bits or links, and names ignore case.
  if ((error = Create("config", "[core]\n\trepositoryformatversion = 0\n\tfilemode = false\n\tbare = false\n"
      "\tlogallrefupdates = true\n\tsymlinks = false\n\tignorecase = true\n")) && error != 8) goto failed;
  state.last_status = COMMAND_SUCCESS;
  Copy(Copy(ModString(line, again ? S_GIT_REINITIALIZED : S_GIT_INITIALIZED), gitdir), "/");
  Print(line);
  return;
failed:
  Fail(S_GIT_INIT_FAILED);
}

// Its .git, from the shell's folder up to the root: 1 when found (gitdir).
static unsigned char Repository(void) {
  unsigned char n;
  Copy(gitdir, state.cwd);
  for (;;) {
    n = Length(gitdir);
    Copy(gitdir + n, "/.git/HEAD");
    if (!Op(&git_in, STREAM_READ_OPEN, gitdir)) {
      ModStream(STREAM_CLOSE, &git_in);
      gitdir[n + 5] = 0;
      return 1;
    }
    gitdir[n] = 0;
    if (!n) return 0;
    while (n && gitdir[--n] != '/');
    gitdir[n] = 0;
  }
}

// git config: one pass over .git/config's lines finds the key (its last line, and the line
// after its section's last), prints values (get, -l) or copies it with the change.
#define NONE 0xFFFF
#define CONFIG_GET 0
#define CONFIG_LIST 1
#define CONFIG_WRITE 2
#define section config_buffers.section
#define key config_buffers.key
#define name config_buffers.name
#define current config_buffers.current
#define value config_buffers.value
#define found config_buffers.found
#define text git_text
static const char* new_value;
static unsigned int match, insert;
static unsigned char Lower(unsigned char ch) { return ch >= 'A' && ch <= 'Z' ? ch + 32 : ch; }
static unsigned char NameChar(unsigned char ch) {
  return (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9') || ch == '-';
}
static unsigned char Same(const char* a, const char* b) {
  while (*a && Lower(*a) == Lower(*b)) { ++a; ++b; }
  return !*a && !*b;
}
// section.name, lowercase; no subsections yet.
static unsigned char Key(const char* s) {
  unsigned char n = 0;
  while (NameChar(*s)) {
    if (n == sizeof(section) - 1) return 0;
    section[n++] = Lower(*s++);
  }
  section[n] = 0;
  if (!n || *s++ != '.') return 0;
  n = 0;
  if (!((*s | 32) >= 'a' && (*s | 32) <= 'z')) return 0;
  while (NameChar(*s)) {
    if (n == sizeof(key) - 1) return 0;
    key[n++] = Lower(*s++);
  }
  key[n] = 0;
  return !*s;
}
// The line's value (text from s): quotes and escapes, comments and outer blanks dropped.
static void Value(const char* s) {
  unsigned char n = 0, keep = 0, quote = 0, ch;
  while (*s == ' ' || *s == '\t') ++s;
  while ((ch = *s++)) {
    if (!quote && (ch == '#' || ch == ';')) break;
    if (ch == '"') { quote ^= 1; keep = n; continue; }
    if (ch == '\\') {
      if (!(ch = *s++)) break;
      ch = ch == 'n' ? '\n' : ch == 't' ? '\t' : ch == 'b' ? '\b' : ch;
    }
    else if (!quote && (ch == ' ' || ch == '\t' || ch == '\r')) { if (n < WIDTH) value[n++] = ch; continue; }
    if (n < WIDTH) value[n++] = ch;
    keep = n;
  }
  value[keep] = 0;
}
static void KeyLine(void) {
  const char* s = new_value;
  unsigned char quote = 0;
  if (out_last != '\n') Emit('\n');
  if (match == NONE && insert == NONE) { Emit('['); Emits(section); Emits("]\n"); }
  Emit('\t'); Emits(key); Emits(" = ");
  if (*s == ' ' || *s == '\t' || (*s && (s[Length(s) - 1] == ' ' || s[Length(s) - 1] == '\t'))) quote = 1;
  for (; *s; ++s) if (*s == '#' || *s == ';') quote = 1;
  if (quote) Emit('"');
  for (s = new_value; *s; ++s) {
    if (*s == '"' || *s == '\\') Emit('\\');
    if (*s == '\t') { Emits("\\t"); continue; }
    Emit(*s);
  }
  if (quote) Emit('"');
  Emit('\n');
  match = 0; // written: not again at the end
}
static unsigned char Scan(unsigned char mode) {
  unsigned int ch, number;
  unsigned char n, in, sub, skip;
  const char* s;
  char* d;
  if (Op(&git_in, STREAM_READ_OPEN, Name("config"))) return 0;
  in_at = in_got = 0;
  in = 0;
  for (number = 0;; ++number) {
    if (mode == CONFIG_WRITE && number == insert && match == NONE) KeyLine();
    skip = mode == CONFIG_WRITE && number == match;
    n = 0;
    while ((ch = Next()) < 0x100) {
      if (mode == CONFIG_WRITE && !skip) Emit((char)ch);
      if (ch == '\n') break;
      if (n < sizeof(text) - 1) text[n++] = (char)ch;
    }
    if (ch == 0x100 && !n) break;
    if (skip) KeyLine();
    text[n] = 0;
    if (mode == CONFIG_WRITE) continue;
    s = text;
    while (*s == ' ' || *s == '\t') ++s;
    if (*s == '[') {
      d = current;
      sub = 0;
      for (++s; *s && *s != ']'; ++s) {
        if (*s == ' ' || *s == '"') sub = 1;
        else if (d < current + sizeof(current) - 1) *d++ = Lower(*s);
      }
      *d = 0;
      in = !sub && Same(current, section);
      if (sub) current[0] = 0;
      if (in) insert = number + 1;
      continue;
    }
    if (!((*s | 32) >= 'a' && (*s | 32) <= 'z') || !current[0]) continue;
    d = name;
    while (NameChar(*s)) { if (d < name + sizeof(name) - 1) *d++ = Lower(*s); ++s; }
    *d = 0;
    if (in) insert = number + 1;
    if (mode == CONFIG_GET && (!in || !Same(name, key))) continue;
    while (*s == ' ' || *s == '\t') ++s;
    if (*s == '=') Value(s + 1);
    else if (*s) continue; // not a variable
    else value[0] = 0; // a bare name (true): Git shows no value
    if (mode == CONFIG_GET) { match = number; Copy(found, value); continue; }
    n = *s; // text is rewritten next
    d = Copy(Copy(Copy(text, current), "."), name);
    if (n) Copy(Copy(d, "="), value);
    Print(text);
  }
  if (mode == CONFIG_WRITE && match == NONE) KeyLine(); // a new section at the end, or its last line
  if (ModStream(STREAM_CLOSE, &git_in)) io_error = 1;
  return 1;
}
static void Config(void) {
  unsigned char error;
  current[0] = 0;
  match = insert = NONE;
  io_error = 0;
  if (!Repository()) { Fail(S_GIT_NOT_REPOSITORY); return; }
  if (args == 3 && (Equal(arg[2], "-l") || Equal(arg[2], "--list"))) {
    if (!Scan(CONFIG_LIST) || io_error) Fail(S_GIT_CONFIG_READ);
    else state.last_status = COMMAND_SUCCESS;
    return;
  }
  if (args < 3 || args > 4) { Say(S_GIT_USAGE); return; }
  if (!Key(arg[2])) { Say(S_GIT_KEY); return; }
  if (args == 3) {
    if (!Scan(CONFIG_GET) || io_error) { state.last_status = COMMAND_FAILURE; if (io_error) Say(S_GIT_CONFIG_READ); return; }
    if (match == NONE) { state.last_status = COMMAND_FAILURE; return; } // like Git: no output, status 1
    state.last_status = COMMAND_SUCCESS;
    Print(found);
    return;
  }
  new_value = arg[3];
  // Find the key, then copy config to config.lock with it changed, then put the copy in its place.
  Scan(CONFIG_GET);
  if (io_error) goto failed;
  Copy(Copy(lock, gitdir), "/config.lock");
  if (Op(&git_out, STREAM_REPLACE_OPEN, lock)) goto failed;
  out_n = 0;
  out_last = '\n';
  if (!Scan(CONFIG_WRITE)) KeyLine(); // no config yet
  Drain();
  if (ModStream(STREAM_CLOSE, &git_out) || io_error) goto failed;
  Name("config");
  if ((error = Op(&git_out, STREAM_UNLINK, other)) && error != 4) goto failed;
  StreamRenameTo(&git_out, other);
  if (Op(&git_out, STREAM_RENAME, lock)) goto failed;
  state.last_status = COMMAND_SUCCESS;
  return;
failed:
  Fail(S_GIT_CONFIG_WRITE);
}

#undef section
#undef key
#undef name
#undef current
#undef value
#undef found
#undef text

// git hash-object [-w] [--] <file>: its blob's ID; -w also writes the object (stored, not
// compressed: notes/GIT.md) to objects/tmp_obj, then renames it to objects/xx/<38>.
static void HashObject(void) {
  unsigned char i = 2, n, error, writing = 0;
  if (args > i && Equal(arg[i], "-w")) { writing = 1; ++i; }
  if (args > i && Equal(arg[i], "--")) ++i;
  if (args != i + 1) { Say(S_GIT_USAGE); return; }
  if (writing && !Repository()) { Fail(S_GIT_NOT_REPOSITORY); return; }
  if (!Resolve(arg[i]) || !*path) { Say(S_TERMINAL_BAD_PATH); return; }
  if (Op(&git_in, STREAM_READ_OPEN, path)) { Fail(S_TERMINAL_FILE_ERROR); return; }
  if (writing) Copy(lock, Name("objects/tmp_obj"));
  if (GitWriteStart(GIT_BLOB, StreamSize(&git_in), writing ? lock : 0)) { ModStream(STREAM_CLOSE, &git_in); goto failed; }
  while (!io_error) {
    git_in.data = in_chunk;
    git_in.count = sizeof(in_chunk);
    if (ModStream(STREAM_READ, &git_in)) io_error = 1;
    else if (!git_in.done) break;
    else GitWriteData((unsigned char*)in_chunk, git_in.done);
  }
  if (ModStream(STREAM_CLOSE, &git_in)) io_error = 1;
  if (GitWriteEnd()) {
    if (!writing) { Fail(S_TERMINAL_READ_ERROR); return; }
    goto failed;
  }
  if (writing) {
    // objects/xx, then the object's name in it; one already there is the same bytes.
    Name("objects/");
    Copy(other + Length(other), git_hex);
    n = Length(other);
    other[n - 38] = 0;
    if ((error = Op(&git_out, STREAM_MKDIR, other)) && error != 8) goto failed;
    other[n - 38] = '/';
    Copy(other + n - 37, git_hex + 2);
    StreamRenameTo(&git_out, other);
    if ((error = Op(&git_out, STREAM_RENAME, lock))) {
      if (error != 8 || Op(&git_out, STREAM_UNLINK, lock)) goto failed;
    }
  }
  state.last_status = COMMAND_SUCCESS;
  Print(git_hex);
  return;
failed:
  Fail(S_GIT_OBJECT_WRITE);
}

// An object named by 4 to 40 hex digits (any case): 1 when it's one object, its file in other and
// its ID in git_hex; 2 when the abbreviation names more than one; 0 none. A typed line has room
// for only part of an ID, so abbreviations are what the terminal mostly gets.
static unsigned char FindObject(const char* id) {
  unsigned char n = Length(id), i, ch, found = 0;
  char* rest;
  FileEntry* entry = c->entry;
  if (n < 4 || n > GIT_HEX_SIZE) return 0;
  for (i = 0; i < n; ++i) {
    ch = id[i] | 0x20;
    if (!((ch >= '0' && ch <= '9') || (ch >= 'a' && ch <= 'f'))) return 0;
    git_hex[i] = ch;
  }
  git_hex[n] = 0;
  rest = Name("objects/xx") + Length(other);
  rest[-2] = git_hex[0];
  rest[-1] = git_hex[1];
  if (n == GIT_HEX_SIZE) found = 1;
  else {
    if (ModDirectory(FS_DIR_OPEN, other, 0)) return 0;
    while (!ModDirectory(FS_DIR_NEXT, 0, entry) && entry->name[0]) {
      for (i = 2; i < n && (entry->name[i - 2] | 0x20) == git_hex[i]; ++i);
      if (i < n || Length(entry->name) != GIT_HEX_SIZE - 2) continue;
      if (found++) break;
      for (i = 2; i < GIT_HEX_SIZE; ++i) git_hex[i] = entry->name[i - 2] | 0x20;
    }
    ModDirectory(FS_DIR_CLOSE, 0, 0);
    if (found != 1) return found ? 2 : 0;
    git_hex[GIT_HEX_SIZE] = 0;
  }
  Copy(Copy(rest, "/"), git_hex + 2);
  return 1;
}

// git cat-file (-t | -s | -e | -p) <id>: an object's type, size, presence or contents.
static const char* const git_type_names[] = {"blob", "tree", "commit", "tag"};
static void CatFile(void) {
  unsigned char how, result;
  if (args != 4) { Say(S_GIT_USAGE); return; }
  how = Equal(arg[2], "-t") ? GIT_OBJECT_TYPE : Equal(arg[2], "-s") ? GIT_OBJECT_SIZE :
    Equal(arg[2], "-e") ? GIT_OBJECT_EXISTS : Equal(arg[2], "-p") ? GIT_OBJECT_PRINT : 0xFF;
  if (how == 0xFF) { Say(S_GIT_USAGE); return; }
  if (!Repository()) { Fail(S_GIT_NOT_REPOSITORY); return; }
  result = FindObject(arg[3]);
  if (result != 1) {
    state.last_status = COMMAND_FAILURE;
    if (how != GIT_OBJECT_EXISTS) Say(result ? S_GIT_AMBIGUOUS : S_GIT_BAD_OBJECT);
    return;
  }
  result = GitObjectRead(other, how);
  if (result == GIT_OBJECT_MISSING) {
    state.last_status = COMMAND_FAILURE;
    if (how != GIT_OBJECT_EXISTS) Say(S_GIT_BAD_OBJECT);
    return;
  }
  if (result) { Fail(S_GIT_OBJECT_BAD); return; }
  state.last_status = COMMAND_SUCCESS;
  if (how == GIT_OBJECT_TYPE) Print(git_type_names[git_object_type]);
  else if (how == GIT_OBJECT_SIZE) { GitDecimal(git_hex, git_object_size); Print(git_hex); }
}

unsigned char ModuleMain(TerminalCommandContext* request) {
  c = request->browser;
  Save(1);
  state.last_status = COMMAND_USAGE;
  if (!Split() || args < 2) Say(S_GIT_USAGE);
  else if (Equal(arg[1], "init")) Init();
  else if (Equal(arg[1], "config")) Config();
  else if (Equal(arg[1], "hash-object")) HashObject();
  else if (Equal(arg[1], "cat-file")) CatFile();
  else Say(S_GIT_UNKNOWN);
  Save(0);
  return 0;
}
