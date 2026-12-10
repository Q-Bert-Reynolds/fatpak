// zlib/deflate decoding (RFC 1950/1951) for Git's objects, as desktop Git compresses them. The
// caller supplies the bytes in and out through plain functions (modules can't call through
// pointers): GIT.MOD's read the card and keep the last 32 KiB of output in PSRAM, the native
// test uses memory. See notes/GIT.md.
#ifndef FATPAK_GIT_INFLATE_H
#define FATPAK_GIT_INFLATE_H
#include "git_core.h"

#define GIT_INFLATE_OK 0
#define GIT_INFLATE_BAD 1 // not zlib/deflate as Git writes it, or a distance before the start
#define GIT_INFLATE_CHECK 2 // the Adler-32 differs
// The caller's own reasons to stop are 3 and up (the input ended, the output is too long, ...).

// Its tables (1 KB): the caller defines git_inflate_tables, so GIT.MOD can share the memory with
// its other commands' buffers.
#define GIT_LITERALS 288 // literal/length codes (286 used, the fixed table has 288)
#define GIT_DISTANCES 30
typedef struct {
  unsigned int literal_count[16], literal_symbol[GIT_LITERALS]; // how many patterns each length has,
  unsigned int distance_count[16], distance_symbol[GIT_DISTANCES]; // its symbols in pattern order
  unsigned char lengths[GIT_LITERALS + GIT_DISTANCES];
} GitInflateTables;
extern GitInflateTables git_inflate_tables;

// Set by the caller's functions to stop: GitInflate returns it at its next check.
extern unsigned char git_inflate_error;
// Provided by the caller:
unsigned char GitInByte(void); // the next compressed byte (past the end: set git_inflate_error)
void GitOutByte(unsigned char byte); // an inflated byte
unsigned char GitOutBack(unsigned int distance); // the inflated byte distance back, 1 to 32768

// One zlib stream: its bytes go to GitOutByte. GIT_INFLATE_OK, or why it stopped. *size gets the
// inflated length. The stream's last byte is the checksum's: GitInByte isn't called past it.
unsigned char GitInflate(GitU32* size);

#endif
