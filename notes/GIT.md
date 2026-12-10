# Git on the Game Boy

A Git subset that reads and writes real repositories (the plan and its scope:
[TERMINAL.md](TERMINAL.md#git-recommended-scope)). This file records what is built and the
decisions made along the way.

## Status

| Piece | State |
| --- | --- |
| Formats core (`modules/git/git_core.c`) | SHA-1, loose-object zlib writer (stored blocks), blob/tree/commit encoding, Unix time. Checked against desktop Git by `bash tests/run_git_core.sh` |
| Inflater (`modules/git/git_inflate.c`) | Reads any zlib stream desktop Git writes. Checked by `bash tests/run_git_inflate.sh` |
| `GIT.MOD` and the `git` command (`modules/git/git.c`) | `git init`, `git config` (get, set, `-l`). Checked against desktop Git by `bash tests/run_git.sh` |

## Formats core

`git_core.c` is plain C shared by the module and the native test, with no card or screen
access:

- **SHA-1** streams (`GitSha1Start/Add/End`), with a rolling 16-word schedule (84 bytes of
  state). Object sizes stay under 512 MiB, so the length's high word is always 0.
- **Loose objects** are zlib streams. The writer stores, it doesn't compress: a 2-byte header,
  stored deflate blocks of up to 65,535 bytes (a 5-byte header each, the bytes as they are), an
  empty final block and the Adler-32 (`GitZlibStart`, `GitStoredBlock`, `GitZlibEnd`). Desktop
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

Size with the module's SDCC flags: about 4.9 KB, of which `Sha1Block` is 1.6 KB. SHA-1 runs for
every byte hashed, so it's the first candidate for an asm version.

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
2.8 KB of code and about 1 KB of tables in BSS. It's slow by design; untimed on the device so
far. A table-driven or asm decoder is the upgrade if reading large blobs drags.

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

The module is wide-ready: it prints without paging and never waits for a frame (wide modules
have no VBlank or keys). It's one page for now; `git_core.c` and `git_inflate.c` join it on
pages of their own when `hash-object` and `cat-file` arrive, and then literals handed to them
must be copied to WRAM first.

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

`tests/test_git.c` runs the module's `ModuleMain` on a scratch folder (a `ModStream` that
uses real files and FatFs's error codes) and reads the results with desktop Git: `status`,
`rev-parse`, `config --get`/`--get-all`/`-l` and `fsck --strict`, including configs desktop
Git wrote (comments, subsections, booleans, no final newline).
On the device, `FATPAK_ONLY=terminal_git bash tests/run_browser_menu.sh` types `git init` and
`git config` into the terminal on a real FAT32 image (`mkfs.vfat` and mtools; Gearboy's
folder mirror doesn't rename or delete), then copies the repository out and checks it with
desktop Git.
