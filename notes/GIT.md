# Git on the Game Boy

A Git subset that reads and writes real repositories (the plan and its scope:
[TERMINAL.md](TERMINAL.md#git-recommended-scope)). This file records what is built and the
decisions made along the way.

## Status

| Piece | State |
| --- | --- |
| Formats core (`modules/git/git_core.c`) | SHA-1, loose-object zlib writer (stored blocks), blob/tree/commit encoding, Unix time. Checked against desktop Git by `bash tests/run_git_core.sh` |
| Inflater (`modules/git/git_inflate.c`) | Reads any zlib stream desktop Git writes. Checked by `bash tests/run_git_inflate.sh` |
| `GIT.MOD` and the `git` command (`modules/git/git.c`) | `git init`, `git config` (get, set, `-l`), `git hash-object [-w]`, `git cat-file -t/-s/-e/-p` with abbreviated IDs, `git add`, `git status`, `git commit -m`, `git ls-files`, `.gitignore` and `info/exclude`. Checked against desktop Git by `bash tests/run_git.sh` and, on the device, `FATPAK_ONLY=terminal_git bash tests/run_browser_menu.sh` |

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
| 1 | `git.c` | the console, `init`, `config`, finding the repository (5,836 of 7,424 bytes) |
| 2 | `git_core.c`, `git_write.c` | SHA-1 (its block in SM83 assembly), the formats, making objects, `.gitignore` patterns and matching (`git_ignore.c`), `status`'s index refresh (`git_refresh.c`) (7,386: full) |
| 3 | `git_object.c`, `git_inflate.c`, `git_cat.c`, `git_message.c` | reading loose objects: the inflater and its byte callbacks on one page; `cat-file`; commit messages (5,820) |
| 4 | `git_index.c`, `git_add.c` | the index, the walk of the working tree, `add`, `ls-files`, `hash-object`, the dispatch past page 1 (7,245: nearly full) |
| 5 | `git_refs.c`, `git_status.c`, `git_commit.c` | refs and reflogs, `status`, `commit` (7,317: nearly full) |

A function on one page can't read another page's literals or code, only BSS (WRAMX, shared):
strings passed across pages must be in WRAM (page 5 has its own `GitPaste` for its literals).
The native test includes every source in one translation unit, so static names must differ
across files and file-local macros are `#undef`'d at the end.
BSS is 3,036 of 3,072 bytes: the inflater's 1 KB of tables (`git_inflate_tables`) also hold
`config`'s and the object writer's buffers, the index's reader and writer, the walk and
`commit`'s folders (`GitWork`), since one command runs at a time.

PSRAM: 112 blocks (56 KiB) at `GIT_WINDOW_BLOCK` ($3A90, up to the SGB file blocks at $3B00),
addressed by a 16-bit offset. Below 32 KiB: inflate's window, the walk's folder records (256 of
128 bytes) and the trees `status` and `commit` read. From `GIT_LIST_AT` ($8000) to
`GIT_LIST_END` ($C000): `status`'s list of HEAD's files, then its untracked lines. From
`GIT_IGNORE_AT` ($C000) to `GIT_ARENA_END` ($E000): the ignore patterns.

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

- **`git add [-f] <path>... | --all`** merges the index with a walk of the path (a file, a folder,
  or the whole tree): entries outside it are copied, a file whose size and time match its entry
  keeps it, a changed or new one is hashed and written as a blob, an entry whose file is gone is
  dropped. Ignored files are left out unless they're tracked or `-f` (`--force`) is given;
  naming an ignored path is an error (`Path is ignored (add -f adds it)`). `-A` can't be typed
  (no uppercase keys), so the test uses `--all`.
- **`git status [-s|-sb]`** prints Git's short form with the branch line (`## master`, `## No
  commits yet on master`, `## HEAD (no branch)`): `XY path`, untracked files last as `?? path`,
  and a folder holding no tracked file as `?? folder/`. HEAD's tree is flattened into PSRAM, then
  one pass merges it, the index and the walk. A file whose size differs is `M`; one whose time
  alone differs is hashed, and if it's unchanged its entry gets the new time, as Git's `status`
  refreshes the index, so it isn't hashed again. The new times are written in place, over the
  entries' ctime and mtime, after the merge (`git_refresh.c`). The checksum is zeroed as `add`
  writes it, so a desktop index with a real checksum becomes a skipHash one. A power cut during
  those few writes can leave an entry's time half written, which only means it is hashed again.
- **`git commit -m <message>` or `-F <file>`** (`--message`, `--file`; the device's test
  types `--file`, having no capitals) builds the trees from the index in one pass (a folder sorts as
  `name/`), writes the commit with `user.name`/`user.email` from the repository's config and the
  RTC's time, moves the branch (or a detached HEAD) through a `.lock` and appends to
  `logs/HEAD` and `logs/refs/heads/<branch>`. It refuses an empty message, a missing identity
  and an unchanged tree (`nothing to commit`). It prints `[master (root-commit) 1a2b3c4] subject`.
  The message, typed or from the file (up to 8 KiB, in the arena where `.gitignore` patterns go
  during a walk), is cleaned up as Git does without an editor (`--cleanup=whitespace`, what
  `git stripspace` does): trailing whitespace off each line, blank lines at the start and the
  end dropped, runs of them kept as one. `#` lines stay. The subject, in the summary and the
  reflog, is the first paragraph with its lines joined by spaces, as Git takes it. `-F` is how to
  write a message longer than a typed line: write it in the editor, then commit it.
- **`git ls-files`** prints the index's paths.

Limits and choices:

- **The index** is version 2 (version 3 is read when no entry uses its extended flags). Merge
  stages and extended flags are refused. Optional extensions (`TREE`, `UNTR`, ...) are skipped
  and dropped when the index is rewritten; desktop Git rebuilds them.
- **The index's checksum is 20 zero bytes.** Hashing the whole index again after every `add`
  would cost seconds. Git 2.40 and later accept zeros as "not computed" (the `index.skipHash`
  setting writes them too), and the test's desktop Git reads these indexes. Older Git reports a
  bad index checksum. Computing a real checksum can be added later as an option, for example
  when `index.skipHash` is false in the config.
- **Times**: FAT's date and time go into the index as Unix seconds with no time zone, and
  commits use `+0000`. The RTC's year is 2000 plus its two digits.
- **The walk** skips the top `.git`. A folder holding its own `.git` is another repository: it
  lists as empty, so `status` shows it as `?? folder/` and `add` doesn't go in. Names compare
  case-insensitively (FAT).
- **Ignoring** (`git_ignore.c`, page 2): `.git/info/exclude` and every `.gitignore` from the
  repository's top down to the folder being walked. Patterns follow gitignore(5): `#` comments,
  `!` to negate, a trailing `/` for folders only, a leading or middle `/` to tie the pattern to
  its folder (otherwise it matches a name at any depth), `*`, `?`, `[...]` (with `!`/`^` and
  ranges), `**` as a whole segment, `\` escapes, trailing spaces trimmed unless escaped. Case is
  ignored (FAT). The last matching pattern wins, and a deeper `.gitignore` beats a shallower one.
  As in Git, nothing inside an ignored folder can be re-included. Untracked ignored files don't
  show in `status`, and ignored folders are only entered when a tracked path is in them.
  Patterns live in PSRAM as a stack ($C000-$E000, 8 KiB) that the walk pops as it leaves a
  folder. Lines longer than 96 characters are skipped. There's no `core.excludesFile`
  (there's no global config).
- Up to 12 folders deep, and 256 names in the folders open at once (a folder plus its parents' lists); paths up to 127 characters.

### Speed on the device

`FATPAK_ONLY=terminal_git` prints timings for a 3,893-byte file (frames, DMG / CGB):

| | DMG | CGB |
| --- | --- | --- |
| `cat-file -s`: inflate desktop Git's blob | 328 | 160 |
| `hash-object`: hash only | 532 | 259 |
| `hash-object -w`: hash and write | 741 | 362 |
| `status`: 4 untracked files / 4 added / clean after a commit | 359 / 369 / 424 | 175 / 180 / 207 |
| `add --all` (4 files, 2 ignored) | 650 | 318 |
| `commit` (4 files, 3 trees) | 649 | 317 |

Every command got about 110 DMG frames slower when GIT.MOD went from 3 pages to 5: that is
loading the module.

With `GIT_PROFILE=1` the test steps the CPU through one `hash-object` and lists cycles by
function (GBCOS.sym, and GIT.MOD's own symbols for the pages it borrows). The C SHA-1 took
1,439 frames for the same file on DMG; the SM83 block and storing input bytes straight into the
block (`w[used ^ 3]`, no 32-bit shifts) brought it to 655 (770 once GIT.MOD had 5 pages).

- `Sha1Block` was 64% of that, about 119k M-cycles a block: a..e shifted through memory every
  round, rotates a bit at a time through `[hl]`, f chosen a byte at a time. The rewrite keeps the
  new word in DEBC, makes rol5 a byte move and three rotates, unrolls f per kind with direct
  addresses (picked every 20 rounds through a jump table), inlines the schedule's pointers and
  does c's rol30 in registers while the words move down. `hash-object` went from 770 to 532 DMG
  frames, so the block is about 2.3 times faster (some 50k M-cycles). More would take unrolling
  five rounds to rename a..e instead of moving them, about 600 more bytes than page 2 has.
- Loading GIT.MOD is about 20% (`mem_Copy`, `ModuleCompare`, `ModuleSum`, the card's reads):
  some 130 DMG frames before any command runs. Every wide module pays it.

A device bug from `commit`: SDCC compiled `char* slash = work.dir + work.n[work.depth] - 1`
with the pointer's high byte zero, so `*slash = 0` wrote into ROM0 (the cart's PSRAM, which is
writable) and broke `FarCall`; the next far call returned to the wrong address. `CloseFolder`
uses an index instead. To find such writes, watch the ROM byte in the Gearboy test loop.

The native build has no pages, so it can't catch a page passing its own string literal to
another page's function: `commit` once called page 4's `GitEqual` with `"-F"` and saw garbage
on the device. Each page compares with its own code (`commit`'s `Option`).

Another device bug the native tests couldn't see: Adler-32's sums are 16 bits on SDCC, and `a + byte`
and `b + a` can pass 65,535 (the host's 32-bit `unsigned int` never wraps). Desktop Git refused
the first objects written on the device. `GitAdlerStep` handles the wrap, and `GitU16` makes
the native tests wrap the same way.

## Next

- A real index checksum as an option (see above).
- Typed lines longer than 40 characters (`FIELD_MAX`), a project of its own: TERMINAL's state
  block (PSRAM, 512 bytes, nearly full), HISTORY.DAT's records, scripts and five full terminal
  modules all assume 40. `-F` covers long commit messages meanwhile, and IDs can be abbreviated.
- The wide modules' load time (about 130 DMG frames before any command runs).
- Space: pages 2, 4 and 5 are nearly full; 1 and 3 have room (about 1.6 KB each).

`tests/test_git.c` runs the module's `ModuleMain` on a scratch folder (a `ModStream` that
uses real files and FatFs's error codes) and reads the results with desktop Git: `status`,
`rev-parse`, `config --get`/`--get-all`/`-l` and `fsck --strict`, including configs desktop
Git wrote (comments, subsections, booleans, no final newline).
`TestIgnore` compares `status` with desktop Git's over a tree of tricky patterns (negation, anchors,
`**`, classes, a deeper `.gitignore` re-including, `info/exclude`, case), then checks that
`add --all` leaves desktop Git nothing untracked and nothing ignored tracked, and that `-f`
adds an ignored file, which is then tracked like any other.
On the device, `FATPAK_ONLY=terminal_git bash tests/run_browser_menu.sh` types `git init`,
`git config`, `hash-object`, `cat-file` (on objects desktop Git compressed), `status` (with a `.gitignore`), `add --all`, `add` of an ignored file, two commits and `ls-files` into the terminal on a real FAT32 image (`mkfs.vfat` and mtools; Gearboy's
folder mirror doesn't rename or delete), then copies the repositories out and checks them with
desktop Git (`fsck`, `log`, a clean `status`, `show`, the reflog).
