// What GIT.MOD's pages share (notes/GIT.md): git.c's console, init and config on page 1;
// git_core.c and the object writer on page 2; reading objects and cat-file on page 3; the index,
// the folder walk, add, ls-files and hash-object on page 4; status, commit and refs on page 5.
// All of it is BSS in WRAMX, which every page sees; code and literals are only seen by their own
// page, so strings passed to another page's functions must be in WRAM.
#ifndef FATPAK_GIT_MODULE_H
#define FATPAK_GIT_MODULE_H
#include "../../build/modules/sdk.h"
#include "../../src/fatfs/file_api.h"
#include "../lib/stream.h"
#include "../lib/command.h"
#include "../lib/psram.h"
#include "git_core.h"
#include "git_inflate.h"

#define GIT_ARGS 8
#define GIT_NAME_SIZE (PATH_SIZE + 24)
extern char* git_arg[GIT_ARGS]; // the typed line's words (git_arg[1] is the command)
extern unsigned char git_args;
extern char git_dir[GIT_NAME_SIZE]; // the repository's .git (GitRepository)
extern char git_other[GIT_NAME_SIZE]; // a file in it, an object's name
extern char git_lock[GIT_NAME_SIZE]; // a .lock or temporary file
extern FileEntry* git_entry; // the host's, for ModDirectory
extern ModuleStream git_in, git_out; // reading: a file, an object; writing
extern unsigned char git_io_error; // a read or write failed since it was cleared
extern char git_text[136]; // a line to print, a config line
extern unsigned char git_id[GIT_ID_SIZE];
extern char git_hex[GIT_HEX_SIZE + 1];

// Page 1: the console and the repository.
void GitPrint(const char* text); // a console line
void GitSay(unsigned int id); // a string's line
void GitFail(unsigned int id); // and the command failed
void GitStatus(unsigned char status); // the command's status (COMMAND_SUCCESS, ...)
char* GitResolve(const char* name); // a typed path, absolute (/a/b, "" the root), or 0
unsigned char GitRepository(void); // git_dir from the shell's folder up: 1 when found
char* GitConfigGet(const char* key); // key "section.name" in WRAM: its value, or 0

// Page 2: making an object. GitWriteStart, GitWriteData any number of times (size bytes in all),
// GitWriteEnd. With write, the object goes to objects/tmp_obj (git_lock) as stored zlib and End
// gives it its name (git_other); without, it's only hashed. Start returns 1 if the file won't
// open; End sets git_id and git_hex and returns git_io_error (the size not met counts).
// Its buffers are the first bytes of the inflater's tables, free while nothing inflates.
typedef struct {
  GitSha1 sha;
  GitU32 adler, remaining;
  unsigned int block_left;
  unsigned char header[GIT_HEADER_MAX], zlib[GIT_ZLIB_END];
} GitWriteBuffers;
unsigned char GitWriteStart(unsigned char type, GitU32 size, unsigned char write);
void GitWriteData(const unsigned char* data, unsigned int n);
unsigned char GitWriteEnd(void);
// objects/xx/yyyy... for git_hex, into git_other.
char* GitObjectName(void);
#define GIT_IGNORE_LINE 96 // longer lines of a .gitignore are skipped
void GitIgnoreLoad(const char* file, unsigned char base); // a .gitignore's patterns; base: its folder's path length from the repository (with its /)
unsigned char GitIgnored(void); // the walk's item matches the patterns
extern unsigned int git_fresh, *git_kept_end; // status's refresh records start; its untracked lines' end
void GitFresh(void); // the walk's item's entry (git_work.in.entry_at) to get the item's time
void GitRefresh(void); // those times into the index

// Page 3: a loose object (git_other's file): inflated, its header taken. mode: what's wanted.
#define GIT_OBJECT_TYPE 0 // the header only
#define GIT_OBJECT_SIZE 1
#define GIT_OBJECT_EXISTS 2
#define GIT_OBJECT_PRINT 3 // and its contents to GitPrint: text by lines, trees as Git lists them
#define GIT_OBJECT_RAW 4 // all of it into the arena from git_raw_at, up to git_raw_end
#define GIT_OBJECT_MISSING 1 // results: no such file
#define GIT_OBJECT_BAD 2 // not zlib, not "<type> <size>\0", a size that differs, the checksum, too big
extern unsigned char git_object_type; // GIT_BLOB, GIT_TREE, GIT_COMMIT, GIT_TAG
extern GitU32 git_object_size;
extern unsigned int git_raw_at, git_raw_end, git_object_body; // GIT_OBJECT_RAW: where, the limit, where its contents start
unsigned char GitObjectRead(const char* path, unsigned char mode);
unsigned char GitFindObject(const char* id); // 4-40 hex digits: 1 one object (git_other, git_hex), 2 ambiguous, 0 none
void GitCatFile(void);
#define GIT_MESSAGE_AT GIT_IGNORE_AT // commit's message, to git_message_end (commit doesn't walk)
extern unsigned int git_message_end;
unsigned int GitMessage(const char* typed, unsigned char file); // -m's text or -F's file (path), cleaned up: 0, or S_* why not

// PSRAM: 112 blocks from GIT_WINDOW_BLOCK (56 KiB, to SGB_FILE_BLOCK), addressed by offset.
// Inflating a blob keeps its last 32 KiB at 0; the folder walk's listings are there too; status
// keeps HEAD's files from GIT_LIST_AT.
#define GIT_ARENA_BLOCKS 112
#define GIT_ARENA_END 0xE000U
#define GIT_LIST_AT 0x8000U
#define GIT_IGNORE_AT 0xC000U // the walk's ignore patterns, to GIT_ARENA_END
#define GIT_LIST_END GIT_IGNORE_AT

// Page 4: the index (.git/index, version 2, streamed), the folder walk, and the commands.
// One command runs at a time, so these share the inflater's tables (GitWork) after the writer's
// buffers; status inflates HEAD's trees before it uses them.
typedef struct {
  ModuleStream s;
  unsigned char chunk[64], at, got, open;
  GitU32 left, used, entry_at; // entries still to read; bytes read; where the last entry starts
} GitIndexIn;
typedef struct {
  unsigned char stat[40]; // ctime, mtime, dev, ino, mode, uid, gid, size: 32-bit big-endian
  unsigned char id[GIT_ID_SIZE], flags[2];
  char path[PATH_SIZE];
} GitIndexEntry;
#define GIT_STAT_MTIME 8
#define GIT_STAT_MODE 24
#define GIT_STAT_SIZE 36
typedef struct {
  ModuleStream s;
  unsigned char chunk[64], n;
  GitU32 count;
} GitIndexOut;
#define GIT_WALK_DEPTH 12
typedef struct { unsigned int cur, top, pats; unsigned char n, ignored; } GitWalkFrame; // next record, free record, the ignore patterns' end before the folder's .gitignore, path length, the folder is ignored
typedef struct {
  GitWalkFrame frame[GIT_WALK_DEPTH];
  unsigned char depth, root, dir, nested, ignored; // root: where the repository's paths start in path; nested: the last folder listed has a .git; ignored: the item (or a folder it's in)
  unsigned int pats; // the ignore patterns' end (git_ignore.c)
  GitU32 size;
  unsigned int date, time; // FAT's
  char path[PATH_SIZE + FS_NAME_SIZE]; // the item, absolute
} GitWalk;
typedef struct {
  GitWriteBuffers write;
  GitIndexIn in;
  GitIndexEntry entry;
  GitWalk walker;
  union {
    struct { GitIndexOut out; unsigned char stat[40]; } add;
    struct { unsigned char mode[2], id[GIT_ID_SIZE]; char path[PATH_SIZE]; } head; // status: HEAD's file
  } u;
} GitWork;
#define git_work (*(GitWork*)&git_inflate_tables)
typedef char GitWorkFits[sizeof(GitWork) <= sizeof(GitInflateTables) ? 1 : -1];

#define GIT_INDEX_BAD 2 // results past 1: unsupported or damaged
#define GIT_INDEX_READ 3
unsigned char GitIndexOpen(void); // 0 (no index is an empty one), or why not
unsigned char GitIndexNext(void); // 1: an entry in git_work.entry; 0: the end (extensions checked); or why not
void GitIndexClose(void);
#define GIT_WALK_FULL 2 // results past 1: too many names, too deep, too long
#define GIT_WALK_ERROR 3
// From folder (absolute; only: its last name, the walk lists the folder that's in for that name
// alone, any case). Items come in the index's order,
// a folder before its contents (as name/); Descend lists the folder just returned.
unsigned char GitWalkStart(const char* folder, const char* only);
unsigned char GitWalkNext(void); // 1: git_work.walk has an item; 0: no more; or why not
unsigned char GitWalkDescend(void);
#define GitWalkPath() (git_work.walker.path + git_work.walker.root) // the item, from the repository
void GitWalkUp(unsigned char depth); // back out to depth's folder (its next item comes next)
signed char GitAgainst(const char* t); // a path against the walk's item (a folder as name/): -1 the path first, 0 the same, 1 the item first, 2 the path is in the item's folder
GitU32 GitFatTime(unsigned int date, unsigned int time); // FAT's local time as Unix seconds (no zone)
unsigned char GitStatChanged(void);
void GitStatSet(unsigned char* stat, unsigned char keep); // an entry's times and size from the walk's item (mode 100644 unless keep) // the walk's item and the index entry: 0 same size and time, 1 the size differs, 2 the time
unsigned char GitBlob(unsigned char write); // the walk's item's blob (git_id): 0, or 1 when it fails
char* GitCopy(char* d, const char* s); // returns d's end
unsigned char GitLength(const char* s);
unsigned char GitEqual(const char* a, const char* b);
unsigned char GitMore(void); // the commands past page 1's: 0 when it isn't one

// Page 5: refs (git_refs.c), status, commit.
extern char git_ref[64]; // HEAD's branch ("refs/heads/master"), "" when detached
unsigned char GitHead(void); // HEAD's commit: 1 (git_id, git_hex), 0 none yet, GIT_INDEX_BAD
const char* GitBranch(void); // git_ref less refs/heads/
unsigned char GitSetHead(void); // git_hex as HEAD's (branch's) commit: 0, or 1 when it fails
void GitLog(const char* name, const char* line, unsigned int n); // a line on logs/<name>
char* GitPaste(char* d, const char* s); // page 5's GitCopy
void GitStatusCommand(void);
void GitCommit(void);

#endif
