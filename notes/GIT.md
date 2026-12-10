# Git on the Game Boy

A Git subset that reads and writes real repositories (the plan and its scope:
[TERMINAL.md](TERMINAL.md#git-recommended-scope)). This file records what is built and the
decisions made along the way.

## Status

| Piece | State |
| --- | --- |
| Formats core (`modules/git/git_core.c`) | SHA-1, loose-object zlib writer (stored blocks), blob/tree/commit encoding, Unix time. Checked against desktop Git by `bash tests/run_git_core.sh` |
| Inflater (`modules/git/git_inflate.c`) | Reads any zlib stream desktop Git writes. Checked by `bash tests/run_git_inflate.sh` |
| `GIT.MOD` and the `git` command (`modules/git/git.c`) | `git init`, `git config` (get, set, `-l`), `git hash-object [-w]`, `git cat-file -t/-s/-e/-p` with abbreviated IDs. Checked against desktop Git by `bash tests/run_git.sh` and, on the device, `FATPAK_ONLY=terminal_git bash tests/run_browser_menu.sh` |

## Formats core

`git_core.c` is plain C shared by the module and the native test, with no card or screen
access:

- **SHA-1** streams (`GitSha1Start/Add/End`), with a rolling 16-word schedule (84 bytes of
  state). Object sizes stay under 512 MiB, so the length's high word is always 0.
- **Loose objects** are zlib streams. The writer stores, it doesn't compress: a 2-byte header,
  stored deflate blocks of up to 65,535 bytes (a 5-byte header each, the bytes as they are), an
  empty final block and the Adler-32 (`GitZlibStart`, `GitStoredHeader` and `GitAdler` per block, `GitZlibEnd`). Desktop
  Git reads these like any other object; they cost card space, not correctness. `git gc` on a
  desktop recompresses them.
- **Object IDs** hash the header (`blob 12\0`, `GitHeader`) and then the bytes.
- **Trees**: `GitTreeEntry` writes `<mode> <name>\0` (the 20-byte ID follows); Git's modes are
  `100644`, `100755`, `40000`, `120000` and `160000`. `GitTreeOrder` is Git's order: bytes, with
  a tree's name compared as if it ended in `/` (`foo-bar`, `foo.c`, `foo/`, `foo0`).
- **Commits**: `GitPerson` writes an `author`/`committer` line with the time zone as minutes east
  of UTC; `GitUnixTime` turns the RTC's date into seconds.

Module constraints this already follows:

- No division, modulo or 32-bit multiply: modules can't link SDCC's helper routines for them
  (`__divulong`, `__mullong`, ...). Decimal output subtracts powers of ten; dates count days a
  year at a time and multiply by shifts. A leap year is any fourth one but 2100: 32-bit Unix time
  ends in 2106.
- No function pointers either (they need `___sdcc_call_hl`): the card and PSRAM side will be
  plain functions the module and the test each provide.

On the device `Sha1Block` is SM83 assembly (the C one, 1.6 KB and slower, is what the native
tests run; the device test checks the assembly's IDs against desktop Git's). The
core is about 3.6 KB.

The test makes a scratch repository and checks against `git`: SHA-1 vectors and every length
across the padding's edges (against `sha1sum`); blob IDs (`git hash-object`) for empty, binary
and multi-block contents; the objects written with stored blocks (`git cat-file`); a tree with
the tricky orderings (`git mktree`); two commits with time zones (`git commit-tree`); dates from
1970 to 2106 (`date -u`); and `git fsck --strict` over all of it. It runs Git without the
user's or system's config.

## Inflater

`GitInflate` decodes one zlib stream: stored, fixed and dynamic Huffman blocks, distances across
the whole 32 KiB window, the header's checks and the Adler-32. Modules can't call through
function pointers, so the caller links three plain functions: `GitInByte` (the next compressed
byte), `GitOutByte` (an inflated one) and `GitOutBack` (the byte n back, up to 32,768). On the
Game Boy these will read the card in chunks and keep the last 32 KiB of output in PSRAM. Any of
them can stop it by setting `git_inflate_error` (3 and up are the caller's reasons: input ended,
output too long); missing input reads as zero bits, so that error wins over any "bad data" it
causes.

Codes are canonical Huffman decoded a bit at a time from per-length counts (no lookup tables):
2.8 KB of code and about 1 KB of tables in BSS. It's slow by design: about 2.3 KB of output a
second on a GBC, reading included. A table-driven or asm decoder is the upgrade if reading
large blobs drags.

`tests/run_git_inflate.sh` inflates the outputs of Python's zlib at levels 0, 1, 6 and 9, with
the fixed, Huffman-only and run-length strategies and a 512-byte window, over empty, one-byte,
text, random, run-heavy and 200 KB inputs; inflates objects `git hash-object -w` wrote and checks
their IDs; and flips every bit of a stream (each result is an error, or the same bytes: a flip in
a distance into a run, or in the final byte's padding, can decode identically), cuts it at many
lengths, limits its output, and feeds bad headers, a bad stored length, a reserved block type and
a distance before the start.

## The `git` command

TERMCMD knows `git` by name only: its words aren't checked (like `echo`), and it returns
`TERMINAL_GIT` when the host can write (`TERMINAL_WRITES`). The host runs `GIT.MOD` the way it
runs TERMREAD (`TerminalCommand`'s `.reader`), and the module splits the line TERMCMD left in
`state.history[0]` itself (quotes and backslashes as the shell does them). A typed line is at
most 40 characters (`FIELD_MAX`), which will matter for `commit -m`.

It's a wide module: it prints without paging and never waits for a frame (wide modules have no
VBlank or keys). Its pages (`git_module.h` declares what they share):

| Page | Sources | Holds |
| --- | --- | --- |
| 1 | `git.c` | the commands, the console, `config` (7,354 of 7,424 bytes: new commands go on 2 and 3) |
| 2 | `git_core.c`, `git_write.c` | SHA-1 (its block in SM83 assembly), the formats, making objects |
| 3 | `git_object.c`, `git_inflate.c` | reading loose objects: the inflater and its byte callbacks on one page |

A function on one page can't read another page's literals or code, only BSS (WRAMX, shared).
BSS is 2,824 of 3,072 bytes: the inflater's 1 KB of tables (`git_inflate_tables`) also hold
`config`'s and the object writer's buffers, since one command runs at a time. Inflate's 32 KiB
window is in PSRAM at `GIT_WINDOW_BLOCK` ($3A90, 64 blocks, free between the theme's text and
the SGB file blocks).

Card access is `ModStream`: two streams of its own in module BSS (one reading, one writing),
plus three operations added for Git: `STREAM_MKDIR`, `STREAM_UNLINK` and `STREAM_RENAME` (the
new name's address goes in the handle's first bytes, `StreamRenameTo`). FatFs's rename refuses
an existing name, so a file is replaced by writing `<name>.lock`, unlinking `<name>` and
renaming the lock: a power cut between the last two loses the file (the lock holds it).
FatFs's `f_mkdir`, `f_unlink`, `f_rename` and `dir_remove` were on page 13, which a running
module holds, so they moved to pages 8 and 11 (`src/fatfs/fatfs.banks`), and host-only code (the
game registry, `fs_GameFinish`, `fs_Session`) took their room on 13.

- **`git init [folder]`** makes the folder if needed, then `.git` with `objects/{info,pack}`,
  `refs/{heads,tags}`, `info`, `HEAD` (`ref: refs/heads/master`) and a `config` with FAT's
  settings (`filemode`, `symlinks` false, `ignorecase` true), so desktop Git behaves when the
  card is plugged in. In an existing repository it keeps `HEAD` and `config` (reinitialized).
- **`git config <key> [<value>]`, `git config -l`** use the repository found from the shell's
  folder upward (`.git/HEAD`). Keys are `section.name` (case ignored); subsections such as
  `remote.origin.url` aren't read or written yet (`-l` skips them). Get prints the last value
  (status 1 and nothing when missing; a bare name prints empty, like Git). Set replaces the last
  matching line, or adds the key after its section's last variable, or a new section at the
  end; values are quoted and escaped when Git would need it. Comments and everything else are
  copied as they are. Settings are the repository's own (`.git/config`): there is no global file.

- **`git hash-object [-w] [--] <file>`** prints the blob's ID (the file's size comes from FatFs's
  FIL: `StreamSize`). With `-w` it streams the object to `objects/tmp_obj` as stored zlib blocks
  (`GitWriteStart/Data/End`, a new block every 65,535 bytes), makes `objects/xx` and renames the
  file into it; an object already there is the same bytes, so the temporary file is deleted.
- **`git cat-file (-t | -s | -e | -p) <id>`** reads a loose object: inflated through
  `git_object.c`, header checked, contents printed (text by lines, a tree as `git ls-tree` shows
  it, the tab as a space). A typed line holds only part of an ID (`git cat-file -p ` leaves 25
  characters), so IDs may be abbreviated to 4-40 hex digits, any case: `FindObject` lists
  `objects/xx` for the one name that starts so (none: not valid; more: ambiguous). Damaged
  objects (zlib, the checksum, the header, a size that differs) are reported, not printed.

### Speed on the device

`FATPAK_ONLY=terminal_git` prints timings for a 3,893-byte file (frames, DMG / CGB):

| | DMG | CGB |
| --- | --- | --- |
| `cat-file -s`: inflate desktop Git's blob | 206 | 101 |
| `hash-object`: hash only | 655 | 320 |
| `hash-object -w`: hash and write | 861 | 422 |

With `GIT_PROFILE=1` the test steps the CPU through one `hash-object` and lists cycles by
function (GBCOS.sym, and GIT.MOD's own symbols for the pages it borrows). The C SHA-1 took
1,439 frames for the same file on DMG; the SM83 block and storing input bytes straight into the
block (`w[used ^ 3]`, no 32-bit shifts) brought it to 655. Now:

- `Sha1Block` is 64%: about 119k M-cycles a block. Its cost is memory: a,b,c,d,e shifted every
  round, rotates a bit at a time through `[hl]`, f a byte at a time through pointers. Keeping
  the round's sum in BCDE, rotating in registers, fixed addresses for a..e and a copy of the
  block's words should halve it.
- Loading GIT.MOD is about 20% (`mem_Copy`, `ModuleCompare`, `ModuleSum`, the card's reads):
  some 130 DMG frames before any command runs. Every wide module pays it.

A device bug the native tests couldn't see: Adler-32's sums are 16 bits on SDCC, and `a + byte`
and `b + a` can pass 65,535 (the host's 32-bit `unsigned int` never wraps). Desktop Git refused
the first objects written on the device. `GitAdlerStep` handles the wrap, and `GitU16` makes
the native tests wrap the same way.

## Next

- `add`, `status` and `commit`: the index (`.git/index`), trees from it, commit objects, refs.
- Typed lines longer than 40 characters (`FIELD_MAX`): commit messages and full IDs need them.
- The faster `Sha1Block`, then the wide modules' load time.

`tests/test_git.c` runs the module's `ModuleMain` on a scratch folder (a `ModStream` that
uses real files and FatFs's error codes) and reads the results with desktop Git: `status`,
`rev-parse`, `config --get`/`--get-all`/`-l` and `fsck --strict`, including configs desktop
Git wrote (comments, subsections, booleans, no final newline).
On the device, `FATPAK_ONLY=terminal_git bash tests/run_browser_menu.sh` types `git init`,
`git config`, `hash-object` and `cat-file` (on objects desktop Git compressed) into the terminal on a real FAT32 image (`mkfs.vfat` and mtools; Gearboy's
folder mirror doesn't rename or delete), then copies the repository out and checks it with
desktop Git.
