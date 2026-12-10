// Git's formats, independent of the card and the screen (GIT.MOD's core; tests/test_git_core.c checks
// them against desktop Git): SHA-1 object IDs, zlib-framed loose objects in stored (uncompressed)
// deflate blocks, and the blob/tree/commit encodings. See notes/GIT.md.
#ifndef FATPAK_GIT_CORE_H
#define FATPAK_GIT_CORE_H

#ifdef __SDCC
typedef unsigned long GitU32;
#else
#include <stdint.h>
typedef uint32_t GitU32;
#endif

#define GIT_ID_SIZE 20 // a SHA-1 object ID's bytes
#define GIT_HEX_SIZE 40 // and its hex digits

// SHA-1, streamed: Start, Add any number of times, End.
typedef struct {
  GitU32 h[5], w[16]; // the state, and the block's words (the schedule reuses them)
  GitU32 bytes; // added so far (objects stay under 512 MiB)
  unsigned char used; // bytes of the current block in w
} GitSha1;
void GitSha1Start(GitSha1* s);
void GitSha1Add(GitSha1* s, const unsigned char* data, unsigned int n);
void GitSha1End(GitSha1* s, unsigned char* id); // GIT_ID_SIZE bytes

// An ID as 40 lowercase hex digits and a 0; and back (1 if text is 40 hex digits).
void GitHex(char* text, const unsigned char* id);
unsigned char GitUnhex(unsigned char* id, const char* text);

// A loose object is zlib: a 2-byte header, deflate blocks, the Adler-32 of the inflated bytes.
// The writer only stores: each block is a 5-byte header (GitStoredBlock) and its bytes as they are,
// up to 65535; GitZlibEnd closes the stream with an empty final block and the checksum.
#define GIT_ZLIB_HEADER 2
#define GIT_STORED_HEADER 5
#define GIT_ZLIB_END 9 // the empty final block, then the checksum
void GitZlibStart(GitU32* adler, unsigned char* out);
void GitStoredBlock(GitU32* adler, const unsigned char* data, unsigned int n, unsigned char* out);
void GitZlibEnd(GitU32 adler, unsigned char* out);

// "blob 12\0": an object's header, with its 0; returns its length (the hashed bytes start with it).
#define GIT_BLOB 0
#define GIT_TREE 1
#define GIT_COMMIT 2
#define GIT_TAG 3
#define GIT_HEADER_MAX 18 // "commit 4294967295" and its 0
unsigned char GitHeader(char* out, unsigned char type, GitU32 size);

// Tree entries: "<mode> <name>\0" then the 20-byte ID. Modes as Git writes them.
#define GIT_MODE_FILE 0
#define GIT_MODE_EXEC 1
#define GIT_MODE_TREE 2
#define GIT_MODE_LINK 3
#define GIT_MODE_GITLINK 4
// The entry's text part into out (no ID); returns its length, the 0 included.
unsigned char GitTreeEntry(char* out, unsigned char mode, const char* name);
// Git's tree order: bytes, a tree's name as if it ended in '/'. <0, 0 or >0.
signed char GitTreeOrder(const char* a, unsigned char a_tree, const char* b, unsigned char b_tree);

// Seconds since 1970-01-01 00:00 UTC for a date in 1970-2106 (32-bit Unix time).
GitU32 GitUnixTime(unsigned int year, unsigned char month, unsigned char day,
  unsigned char hour, unsigned char minute, unsigned char second);
// A commit's "author"/"committer" line: "<role> <name> <<email>> <seconds> <+hhmm>\n" and a 0;
// tz is minutes east of UTC. Returns its length (no 0).
unsigned int GitPerson(char* out, const char* role, const char* name, const char* email, GitU32 seconds, int tz);
// Unsigned decimal, and a 0; returns the digits.
unsigned char GitDecimal(char* out, GitU32 n);

#endif
