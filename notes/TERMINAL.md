# Terminal and local version control

[Architecture](ARCHITECTURE.md) · [Modules](MODULES.md) ·
[Assembler](ASSEMBLER.md) · [Compiler](COMPILER.md) ·
[Game development](GAME_ENGINE.md)

Proposal: a UNIX-style command environment inside FatPak for managing files,
invoking development tools and keeping local version history. It should work
on DMG and CGB, with buttons/on-screen keyboard or a physical keyboard. It is
an alternative interface to the same project and file services used by the
browser/editor, not a requirement to build a UNIX kernel.

## Starter implementation

The modules' sources are in `modules/terminal/` (`terminal.c`, `termcmd.c`,
`termread.c`, `termedit.c`, `termtool.c` with its `termhistory.c`,
`termredirect.c` and `termasm.c` pages, and their `terminal_*.h` headers).
The command protocol and stream headers shared with the host stay in `modules/lib/`.

Select (or Tab on a keyboard) opens `TERMINAL.MOD` from the browser.
In the terminal, Start opens its menu; CLOSE returns to the browser.
File details remain under FILE > INFO. The terminal starts in the browser's
folder but keeps its own cwd thereafter; returning preserves the browser's
folder, selection and filter. Its state lasts for the current browser session.

The commands are `help`, `pwd`, `cd [directory]`, `ls [-al] [--] [directory]`,
`stat path`, `cat path`, `more path`, `head path`, `hexdump path`, `clear`,
`history`, `modules`, `mkdir [--] directory`, `rmdir [--] directory`,
`cp [--] source destination`, `mv [--] source destination`, `rm [--] file`,
`touch [--] file`, `edit [--] [file]`, `open [--] path`, `run [--] application`,
`find [--] [text]`, `grep [--] [text]`, `build [--] [project.gbp]` and
`asm source.asm [-o output.gb]`. Commands accept a path word with quotes and backslash
escapes; `ls` additionally accepts `-a`, `-l`, `-al`/`-la` and `--` (end of
options). Up to five words fit within the forty-byte input limit. Unsupported
options, composition and excess arguments are rejected before directory I/O.
`cd` without an argument goes to SD root. Paths are checked and cannot climb
above root. `ls` streams entries in filesystem order through the raw directory
service, independently of browser sorting, filtering and hidden-file settings.
Plain `ls` omits hidden/system/dot names; `-a` includes every real entry, including
`.git` and `.gitignore`, but does not synthesize `.` or `..`. `-l` prints a metadata
row (type `d`/`-`, bytes, FAT date/time when available) followed by the complete
wrapped name. `--` permits a directory whose name begins with `-`. The browser's
directory state is rebuilt after returning from the terminal. Names that cannot
be represented exactly within filesystem limits produce an error, never an alias.

`mkdir` creates one directory, and `rmdir` removes one empty directory. Neither
accepts recursive/parent flags. Use `--` before a name beginning with `-`.
Successful writes are silent; failures return to the prompt with an error.
`rmdir` refuses files, SD root, and the cwd, browser return folder, document
folder or their ancestors (including an unsaved document's folder). Write paths
require actual entry names, accepting ASCII case differences; FAT short-name
aliases and trailing-dot/space variants cannot bypass these checks. Existing
parent components and all occupied paths are verified with the raw iterator,
including hidden entries. Missing/unrepresentable entries or read/close errors
refuse the write. `mkdir` permits a new final component. A session entered through
an alias must return to an actual directory spelling before removing folders.

`cp` copies one regular file to an exact destination path, using the browser's
host copy service. It refuses existing files/directories, the source itself,
missing parents, directory sources without `-r`, and other flags (`-f`, etc.).
`cp -r` (or `-R`, before `--` and the paths) copies a folder and everything in
it, hidden entries and empty folders included, with the same service the
browser's paste uses. The destination must not exist either: `cp -r src dst`
creates `dst` as the copy, never `dst/src`. A destination inside the source is
refused ("Cannot copy into itself"); `-r` on a file copies the file. The copy
isn't rolled back: if a file fails, the files and folders already copied stay
(the failing file is removed), and the command reports the failure. It runs in
the host without progress or cancellation, like the browser's paste; a big tree
holds the screen until it's done. The tree may be at most 64 folders deep, its paths within the usual length.
There is no implicit insertion of the source basename into a destination
folder. Quotes and `--` work for both arguments; the forty-byte input limit
still applies to the complete command. Both argument positions support path
completion. Source components and existing destination parents must use actual
entry names; hidden entries are included in validation. Copies preserve bytes,
including empty and binary files beyond 64 KB. The copy reads disk contents,
without auto-saving a pending editor document. It runs synchronously; progress
and cooperative cancellation are future work. The shared copy service checks
short writes and output close failures and attempts to remove incomplete output
on a write failure. Success is silent; existing destinations and other failures
produce localized messages. No overwrite flag is accepted.

`mv` moves or renames one file or directory to an exact destination path.
It refuses existing destinations, including directories; there is no implicit
basename insertion or overwrite option. Moving a directory preserves its
contents. The source cannot be the destination or its ancestor. Moving the cwd,
browser return folder, document folder or their ancestors is refused.

`rm` permanently deletes one regular file. There is no trash, confirmation,
recursive removal or force flag; use `rmdir` for an empty directory. `touch`
creates an empty file if missing, or updates an existing regular file's FAT
modification timestamp without changing its bytes. The timestamp uses the OS
clock and FAT's two-second resolution. Existing directories are refused.

All three commands support quotes, escapes, `--` and path completion. They
require existing parents and actual entry names, with the same raw-iterator,
case and alias checks as other write commands. They refuse changes to the
open document, including a named unsaved document that does not yet exist on
card. Their host operations finish synchronously before returning to the
prompt; success is silent and errors are localized. The shared append writer's
zero-byte write implements `touch`, checks write/close failures, and uses an
independent handle so the editor's pending changes remain intact.

`stat` opens the same full file-info page as FILE > INFO: type, size, timestamps,
text counts and cartridge metadata where available. B returns to the terminal;
A and the menu's OPEN AS use the existing browser actions. The SD root has a
synthetic folder entry without timestamps.

`edit` returns to the current document; `edit file` opens an existing regular
file directly in the text editor, including files that normally use viewers.
`open file` uses the browser's normal type detection (text, binary and asset
viewers, or Game Boy applications). Closing a viewer returns to the terminal.
A viewer's OPEN AS lists the file's folder without the browser's previous sort
or filter. `open directory` navigates the browser to that folder. File replacement checks
for unsaved editor changes at the time of loading; cancelling returns to the
terminal with the document intact.

`run application` launches a `.gb` or `.gbc` through the normal cartridge loader,
including its swap/save and large-document checks. Other file types are refused.
A failed launch returns to the terminal. These are Game Boy applications; OS
feature modules have their own host contexts and are not generic executables.

`build` builds `project.gbp` in the terminal cwd; `build path/project.gbp`
selects another project explicitly. It requires the actual manifest name
(ASCII case aside), quotes and `--` work, and Tab completes its path. It reads
saved project inputs using the existing PREP/CC/ASM/LINK pipeline and project
options. It does not save, replace or move the cursor in the editor's pending
document. Relative names resolve from the selected project root; a missing input cannot
fall back to a parent project or a same-named basename elsewhere. Explicit
relative paths keep the project's normal rules. Absolute paths and the compiler's
reserved `GBCSYS/` runtime/include namespace resolve from SD root. Output, `build.log`, `build.cache`
and `build.obj` use the selected project's folder, as in FILE > BUILD.
Large-document mode is refused because the assembler borrows its PSRAM.
Progress and error boxes use the existing build UI; the terminal records a
completion summary and keeps cwd/scrollback. `build` does not launch the ROM;
use `run` afterwards. Existing menu BUILD/RUN retain their document/save rules.

`find [text]` opens the browser's filename-search panel in the terminal cwd,
prefilled when text is supplied. Its directory filter, recursive/all-files
search and result navigation remain available. It returns to the browser.
`grep [text]` returns to the current editor document and opens its Find panel,
searching the live buffer, including unsaved changes. Optional text seeds the
find field without replacing it with the editor selection. Without text it
uses the usual editor Find behavior. Search, replace and replace-all behave
as in the editor; a large document is searched in its current window. These
commands use the existing literal, case-insensitive matching, without shell
wildcards or regular expressions. Quote text containing spaces. Completion
works for command names and file paths; search text is left untouched.

All six adapters require `TERMINAL_TOOLS_HOST`. `TERMCMD` records the command
once, then the host runs `TERMTOOL.MOD` (ID 28), which checks exact paths through
the raw directory iterator and prepares the browser/editor request. It returns
before any viewer, info, search or application runs. Search text is staged in
the existing search scratch blocks; no new persistent working buffer is used.
The browser/search/editor companion modules must be installed from the same
build for their seeded search modes. The host follows existing browser actions
and preserves terminal scrollback when returning from a viewer or info page.
Editing, browser navigation and editor Find transfer focus to the requested
interface. Viewers and file info
share their transient scratch row to keep viewer/menu handoffs within the
1 KB host stack.

`cat` and `more` stream text in 64-byte chunks, wrap at the console width, expand tabs to four-character stops, and
accept CRLF, LF and CR line endings. Control/non-ASCII bytes display as `?`.
`head` emits the first ten logical lines; a long logical line can wrap across
several display rows. `hexdump` shows 32-bit offsets, four raw bytes and their
printable ASCII per row. Empty files return to the prompt without extra output.
File arguments use exact canonical paths: missing files never fall back to a
parent folder or a matching basename.

Output pauses before a page would be lost. A, Enter, Space, Down or Page Down
continues; B, `q` or Ctrl+C cancels the current command. Start cancels output
and opens the terminal menu. Paging is forward-only while producing output; all produced rows remain in
the session spool, with sixteen rows cached in RAM. The OSK stays hidden while reading. Cancellation keeps the
output already produced, the command history and the browser session intact.

`TERMINAL.MOD` saves its state and returns before the host runs `TERMCMD.MOD`
(module ID 27) to parse/execute a command and update history. It then returns a
host action; write operations run in the host after the module returns, then
invoke `TERMCMD.MOD` again to report the result without duplicating history.
The host advertises this private write protocol in `BrowseContext.terminal`;
new command modules refuse writes on older hosts. A separate
`TERMINAL_COPY_HOST` bit advertises the appended host-owned destination pointer;
`cp` checks it before accessing that field. `TERMINAL_FILES_HOST` advertises
`mv/rm/touch` and the appended document-filename pointer; these commands require
that bit before reading the filename or destination. The 128-byte destination buffer
borrows the console's WRAMX text cache while `TERMCMD` is active. This helper
writes PSRAM output without drawing rows or paging; single-page loading and
panel layout leave that cache intact. The UI redraws every row on return.
Keeping this buffer off the 1 KB CPU stack avoids overflowing at FatFs cluster
allocation, verified by a >64 KB binary copy and a stack canary. The request's
document-folder pointer is read only when `TERMINAL_WRITES` is present. No filesystem mutation
runs while a module owns page 13. Read commands open the exact file before
`TERMREAD.MOD` (ID 25) runs. The reader uses `ModRead` for files and `ModDirectory` (ABI 21) for sequential
directory iteration. Both return before another module loads. The foreground
iterator borrows the browser's DIR, preserving document/file handles; it closes
on EOF, error, cancellation and loader failure. Directory calls must not overlap
browser listings or another iterator. All five terminal modules share the same
three PSRAM blocks. No module calls another module.

Tab or EDIT > COMPLETE completes the command or its path argument. Completion
requires the caret at the end of the input with no selection. A shared prefix
is expanded; another invocation lists ambiguous matches through the pager.
Directory matches end in `/`; `cd`, `ls`, `mkdir` and `rmdir` offer only
directories. Completion accepts a path after `ls` options or the directory-write
commands' `--`; it does not complete option names.
Completion still uses browser listing visibility; `-a` changes listing output.
FAT filename
matching ignores ASCII case. Quotes and escapes are understood, and completed
names are rewritten with backslash escapes so spaces and shell punctuation stay
literal. The entire edit must fit the forty-byte input limit; otherwise input
is preserved. `TERMEDIT.MOD` (module ID 26) performs this work after the console
yields, using the same saved state and directory service.

`modules` lists IDs and filenames present in `/GBCSYS/MODULES` that belong to
the generated module registry. Unknown files and directories are ignored. This
reports presence; module CRC and ABI validation still happen when loading.
Ctrl+C with no input selection cancels the pending command and clears the input,
leaving a `^C` marker. With selected input it retains the editor's Copy behavior.

The prompt starts at the left edge as `>` with an underline sprite cursor
one pixel below the character and no introduction.
Input wraps in the output background, with a forty-byte command limit.
Shift+Left/Right (or A held with the D-pad) selects one input range; Ctrl+A
selects the command. EDIT provides CUT, COPY, PASTE and SELECT ALL, also bound
to Ctrl+X/C/V/A. It shares the editor's text clipboard. Paste refuses oversized
or multiline contents without replacing any input. Multiple carets are disabled.
SETTINGS uses the host preferences menu and restores the console on return;
HELP shows terminal commands and controls.
Up/Down recall the newest 128 submitted commands, including previous sessions;
Page Up/Page Down scroll through the current session's complete output: a
keyboard's keys move a screen, keeping one row of context; the OSK's arrows
and B + Up/Down move one row.
With the OSK hidden, B + Up/Down scrolls output; B + Left/Right jumps
to the oldest/newest visible results. B alone leaves the command intact.
Full screen hides the bars and adds their rows to the console.
Pad entry opens the OSK automatically; keyboard entry keeps it hidden.
Select shows/hides the on-screen keyboard. Its bottom row replaces Menu with
Tab (completion), and Undo/Redo with Up/Down (output scrolling). These actions
keep the OSK visible. The text editor retains its own Menu and Undo/Redo keys;
the terminal layout is also sent to the SGB fullscreen keyboard.
Closing through the menu keeps pending input intact. Footer hints live in `strings.csv` in both languages.
The terminal reserves PSRAM `$3a05-$3a07`: one block for cwd, browser return
path and storage counters, then two for a sixteen-row output cache. A fourth,
`$3a89` (`TERMINAL_LINE_BLOCK`), holds the lines: the input field, the last
command (also the tools' argument arena) and the rest of a `;`/`&&`/`||` line,
each up to `TERMINAL_LINE` (120) characters. A module keeps in WRAM only the
part it edits (`TerminalHeld`: TERMTOOL all three, TERMREAD and GIT.MOD none,
the rest the input) and reads the others in place (`LineAt`). It does not
borrow document, sort or module scratch storage.

`/GBCSYS/TERM.TMP` holds the current browser/terminal session's scrollback as
64-byte NUL-terminated row records. The newest sixteen rows remain in PSRAM;
they are flushed before being overwritten and whenever a terminal module
yields. Scrolling reads older rows on demand using 32-bit positions, including
past 64 KB. `clear` hides the output at the prompt while retaining it for
scrollback. A new browser/terminal session truncates the temporary spool;
closing the terminal to the same browser preserves it. SD capacity and FAT's
file-size limit bound the session. Non-ASCII output still displays as `?`.

`/GBCSYS/HISTORY.DAT` stores the newest 128 nonempty submitted commands. Each
command is saved before execution, including commands that fail; completion,
recall and cancelled input do not add entries. A bounded ring replaces the
oldest record when full, so the file never grows beyond 15,498 bytes and needs
no whole-file compaction. Its format is `FTH2`, followed by little-endian
16-bit capacity, count and next-record index, then up to 128 fixed 121-byte
NUL-terminated command records. An `FTH1` file (40-character records) reads
as no history and is replaced by the next command. `history` prints this persistent history;
Up/Down navigate it, and Down past the newest command clears the prompt.
Install the updated OS and terminal modules together (ABI 26).

`ModStream` supplies independent caller-owned file handles: history/spool I/O
cannot replace the editor's or `cat`'s open file. Every read/write checks its
byte count and every handle is closed before yielding. A failed spool falls
back to the recent cache and the footer reports a storage error. History I/O
errors are also reported; an unreadable file is not silently truncated.
Filesystem names retain their bytes.

Tool handoffs, session storage and basic file/folder CRUD are implemented.
Build output redirection is implemented. `build` refuses a `.gb`/`.gbc` target
and `build.log`, `build.cache` or `build.obj` in the project's folder: the build
writes those after the sink opens, and installing the log would replace them.
Builtins that print text accept the same redirections, and every builtin sets
a command result ([below](#builtin-results-and-redirection-implemented)).
Git remains a future milestone. Command modules never invoke another module directly.

The useful first target is a foreground shell, streaming file commands, command
adapters for modules and a deliberately bounded Git-compatible implementation.
Processes, virtual memory, users/permissions, background jobs and networking are
not prerequisites. All names and new interfaces below are proposed; this file
does not change the current ABI or project syntax.

`FATPAK_ONLY=terminal_copy bash tests/run_browser_menu.sh` checks quoted,
hidden, empty and binary copies, duplicate/self/directory rejection, unsaved
document preservation and the host stack guard on DMG/CGB. The host allocator
no longer forces large-file state to one low-byte address; a link assertion
keeps it above interrupt/RST vectors. `bash tests/run_large_doc.sh` checks the
large-file editor's model-based edits and saves after this placement change.

Native regressions: `bash tests/run_terminal_storage.sh` (2,000 rows, 32-bit offsets,
persistent history, retention and short-write/close/read errors),
`bash tests/run_terminal.sh`,
`bash tests/run_terminal_read.sh` and `bash tests/run_terminal_complete.sh`.
Command record checks: `cc -std=c99 tests/test_command.c -o /tmp/fatpak-command-test && /tmp/fatpak-command-test`.
Emulator coverage:
`FATPAK_ONLY=terminal_build bash tests/run_browser_menu.sh` checks explicit/default
project builds, invalid manifests, missing source/assembler failures, compiler project handoff, loader failure,
file-clipboard and unsaved document preservation and stack bounds on DMG/CGB.
`FATPAK_ONLY=terminal_storage bash tests/run_browser_menu.sh` checks disk-backed
scrollback, OSK action glyphs/buttons, completion without a menu, persistent
recall across browser sessions, and stack bounds on DMG/CGB.
`FATPAK_ONLY=terminal_tools bash tests/run_browser_menu.sh` covers edit/open/run,
full info, browser/editor search, unsaved changes and stack bounds on DMG/CGB.
`FATPAK_ONLY=file_api bash tests/run_browser_menu.sh` checks the shared path and
file-language helpers as well as filesystem operations.
`FATPAK_ONLY=terminal_complete bash tests/run_browser_menu.sh` covers completion,
the gamepad Edit menu, module discovery and Ctrl+C on DMG/CGB. Also run
`FATPAK_ONLY=terminal_read bash tests/run_browser_menu.sh` (DMG/CGB file commands,
paging, cancellation, directory creation/removal, protected paths and
document/browser preservation), plus the existing `FATPAK_ONLY=terminal` UI regression. Gearboy currently mirrors new
folders to the host but leaves deleted host folders behind; removal assertions
query the card through FatFs `stat`, not the host directory. Verify persistence
on an SD card separately.

## What already exists

- FatPak has a renderer, keyboard/input paths, text editing and an SD filesystem.
  `src/fatfs/file_api.h` exposes host-side list, rename, delete, copy, load/save,
  inspection and viewer functions. Copy already supports folders without
  overwriting existing destinations; delete handles files/empty directories.
- `modules/abi.json` exposes display/input, source/file reads, PSRAM loading,
  progress and other selected services. It has no general command arguments,
  general redirected standard streams. `ModStream` (ABI 22) provides independent
  invocation-scoped read/write/seek handles; the current command record and
  output adapters require ABI 26.
- `RunModule` is synchronous and rejects nesting. Modules have fixed entry
  points/IDs; they are not arbitrary executable files with a C `main(argc,argv)`.
- The host already invokes `ASM.MOD`, then `LINK.MOD`, and writes build outputs.
  This is a useful model for command orchestration.
- `modules/assembler/asm_proj.c` parses `project.gbp`: `main`, `output`, `rgbasm` options
  and `rgbfix` options. These lines are declarative build settings, not shell
  invocations. They do not currently execute the desktop programs or provide
  pipes, general commands, variables or exit-status semantics.

The work is therefore mostly a command runtime, console and safe shared I/O
interfaces, followed by individual tools. Existing modules need explicit
adapters; adding a prompt does not give them command-line behavior automatically.

## Terminal, shell and command dispatcher

Keep these responsibilities separate:

| Component | Responsibility | Placement |
| --- | --- | --- |
| Console | Prompt, line editing, scrollback, pager, input and displayed output | Host-owned state and rendering path |
| Shell parser | Tokenize/parse a line or script into bounded command records | Small host helper or optional parser module |
| Dispatcher | Resolve commands, prepare arguments/I/O, run modules, collect results | Host code that remains usable between module calls |
| Built-ins | Shell state and simple host operations | Host adapters; page where ordinary host code is safe |
| Command modules | Substantial tool implementations | Existing/new `.MOD` files through the normal loader |

An entire shell in `SHELL.MOD` cannot call `ASM.MOD` or `GIT.MOD`: nesting is
forbidden. If parsing uses a module, it returns a command plan before execution.
If console UI code lives on a borrowed page, it resumes only after the command
returns. No module leaves live pointers into its borrowed code/BSS behind.

The permanently reachable dispatcher should be small. Do not place all commands
in already crowded ROM0. Ordinary host work can run from restored pages between
module invocations. Audit any service reachable while a command module is
mapped, including its interrupt handlers and FatFs callees.

Console state consists of a current directory, pending input, history, bounded
variables, last exit status and PSRAM-backed scrollback. Give scrollback an
explicit allocation/lifetime so builds and asset tools cannot overwrite it.
Use a row cache rather than retaining every line in WRAM. Support horizontal
viewing/wrapping and a pager for narrow screens. A compact font can improve
density, but every command must remain usable on the normal display.

Line editing needs cursor movement, history, path completion and cancel. Button
shortcuts should cover these without requiring Control keys. Start with plain
text, newline, carriage return and tabs. An ANSI/VT escape interpreter or serial
terminal endpoint can follow; neither is needed for local command execution.
Render untrusted file/filename control bytes visibly instead of interpreting
them as console commands.

## Initial shell language

Implement a documented subset rather than suggesting POSIX shell compatibility:

- Commands with words, single/double quotes, escapes, `--` and bounded arguments.
  Preserve an empty quoted argument; reject unterminated quotes and overlong input.
- Absolute and relative paths, `.`/`..`, `pwd` and `cd`; canonicalize without
  permitting traversal above the mounted root. The shell's cwd is separate from
  the editor's document folder.
- Newline/`;` sequencing and `&&`/`||` short-circuit execution. Later add bounded
  variables such as `$?` and `$NAME`, with precisely specified expansion rules.
- Input/output redirection, followed by sequential spooled pipes. Keep these
  behind their own delivery milestone rather than accepting syntax too early.
- A `source file` command for the same grammar, bounded script nesting and a
  stop-on-error batch mode. Interactive sessions retain the prompt after errors.

Use shell `#` comments and keep `;` as a command separator. Preserve
`project.gbp`'s existing `;` comments and quote rules in its own parser. Do not
silently reinterpret old project files as scripts. Globs (`*`, `?`) can be
added with bounded expansion, literal quoted words and documented no-match
behavior; keep shell globs distinct from Git pathspec/ignore syntax.

Defer command substitution, subshells, functions, job control, general loops,
signals and field-splitting rules. A script is a list of supported commands,
not an arbitrary executable shell file. Validate a command's syntax before
opening/truncating a redirection target.

## Filesystem commands and services

| Commands | Initial behavior |
| --- | --- |
| `pwd`, `cd`, `ls [-a] [-l]` | Navigation and paged metadata listing |
| `stat`, `cat`, `more`, `head` | Inspect metadata/text without loading the document |
| `hexdump` | Stream binary inspection; use the existing hex UI for interactive viewing |
| `mkdir`, `rmdir`, `touch` | Create folders, remove empty folders, create/update file times |
| `cp`, `mv`, `rm` | Shared host operations with explicit overwrite/removal policies |
| `find`, `grep`, `cmp` | Bounded directory walk, literal text search and streaming byte comparison initially |
| `edit`, `open`, `run` | Enter existing editor/viewer/application/game flows |
| `help`, `modules`, `clear`, `history` | Discover commands and inspect/reset console state |

Reuse host file operations where their semantics match; add missing operations
through shared services. Do not duplicate FatFs inside every command module.
The browser's list is sorted/filtered for UI and skips hidden/dot names. The
raw directory iterator used by `ls -a` sees `.git`, `.gitignore` and other real
files; future Git commands can use the same service.
Directory walking must not clobber an open editor document or another command's
file handle. `FF_FS_LOCK` is currently disabled, so enforce handle/ownership
rules in the host rather than assuming FatFs rejects conflicting operations.

Define one strict path resolver for commands: relative paths start at cwd,
absolute paths at SD root, with checked component and total lengths. The current
64-character LFN configuration and bounded UTF-8 buffers constrain what can be
addressed. Do not silently substitute an 8.3 alias or truncate a path. UTF-8
display fallback must not alter the bytes used to open a file. Module file
helpers that search parent folders or fall back to a basename are useful for
assembly includes, but unsuitable as shell `open` semantics.

File I/O needs bounded host-owned handles, offsets/lengths wider than 16 bits,
chunked read/write, seek, stat, directory iteration, flush/close and explicit
errors. Check short writes and close/flush failures. Keep sector buffers private
to the service; copy text/arguments before entering paged FatFs code. Begin with
a few audited handles, not a full POSIX descriptor subsystem.

New commands must coordinate with the editor: do not replace, delete or check
out over unsaved document contents silently. Reuse the existing move tracking,
but extend the document-busy rules to all mutations. Git stages disk bytes;
`git add` should identify an unsaved matching document and require saving it
first. Versioning never implies auto-saving every open file.

Default copies/moves refuse accidental replacement unless requested. `rm` can
use a recoverable project trash policy, with permanent/recursive removal as
explicit options. State those differences from UNIX in help. Redirection `>`
means replacement, `>>` append; initially implement `>` via a temporary output
and successful close before replacement. Protect `cat file > file` and equivalent
aliases. For cross-volume moves later, copy/verify before removal.

FAT is not a transactional filesystem. Use same-directory temporary files,
backups and recovery records for replacement; flush ordering and recovery must
be tested on the actual card. A rename alone is not a claim of power-fail atomicity.

## Command interfaces to modules

The first version is implemented in `modules/lib/command.h` and used by the
`build` adapter. `TERMINAL_COMMANDS_HOST` guards the appended record in the
host-owned `TerminalCommandContext`. The host retains it in borrowed browser scratch space across
sequential module returns; arguments and cwd survive in terminal-owned PSRAM.
`TERMTOOL` prepares a request and returns before the host builds, then runs again
to report the result. Its history phase is on its second page, with separate
buffers and PSRAM as the only shared state. No module invokes another module.

The v1 record is exactly 32 bytes, with little-endian descriptor/counter pairs:

| Byte offset | Fields |
| --- | --- |
| 0–3 | version (1), size (32), command ID, phase |
| 4–7 | argc, command status, loader error, filesystem error |
| 8–12 | argument block, offset and byte count |
| 13–17 | up to five argument offsets within that arena |
| 18–21 | cwd block and offset (NUL-terminated path) |
| 22–25 | invocation ID and continuation token |
| 26–31 | stdin, stdout, stderr, cancel request, capabilities, reserved zero |

The argument arena is at most 121 bytes (`COMMAND_ARENA_MAX`, the line and its NUL) and cannot cross a 512-byte PSRAM block.
asm/cc words also go to the asm block's 42 bytes at `A_WORDS`: a longer asm/cc line runs as a bare `asm`/`cc` (usage).
Words are copied after parsing; modules receive data and offsets. Empty quoted
arguments can be represented. `command_validate.h` checks versions, lengths,
handles, offsets and terminated words; callers additionally restrict descriptors
to their owned PSRAM allocations. Loader checks/approved module IDs still apply.
Phase values are ready (0), host service pending (1), and done (2). Build command
ID 1 requests continuation 1; the completed record retains that token.
Standalone assembler ID 2 uses host phase requests between ASM and LINK;
standalone compiler ID 3 adds one for each CC pass before them.

Handle 0 is disconnected and 1 is the console. The build adapter uses no stdin
and console output/diagnostics. Tool errors now enter scrollback before the result
summary, without requiring dismissal of an error box. Progress and loader/I/O
errors retain their existing UI. Both chunks and summaries honor disconnected
stdout/stderr. Handle 2 is a file sink, implemented for build and standalone
assembler output.
Cancellation is honored before a host build starts and at completed module
boundaries. Hold B during a terminal build to stop after the current PREP, C
compiler, assembler or linker phase; queued Escape and Ctrl+C events are also
recognized when the host decodes input at a checkpoint. Only the key at the
head of the queue is checked; other keys stay queued for the prompt (a plain `c`
there is consumed). The completed module's
pages, buffers and file handles are restored before input is read. A wide phase
cannot poll the keyboard itself, so holding B is the reliable way to request
cancellation during a long phase.

A cancelled build reports status 130, marks the command's cancel byte and skips
subsequent phases and the final output commit. Existing ROMs are preserved;
generated assembly from units already completed can remain. This is cooperative
cancellation, not rollback. Once output writes have started, they finish normally.
The menu's build/run flow keeps its existing input behavior.
Command status is 0 success, 1 tool failure, 2 usage error, 126 filesystem error,
127 unavailable module, or 130 cancelled. Raw loader/filesystem errors have
separate bytes. The project-build, standalone-assembler and compiler adapters populate these command results,
and so does every builtin (see below).

Build diagnostics and paths borrow the existing host buffer's two halves between
module calls. The build context temporarily uses the browser's idle file-clipboard
array; all 193 clipboard bytes are saved at `SORT_META + 256` in PSRAM and restored
before reporting the result. Sort/filter metadata below that region stays intact.
The 54-byte extended request similarly borrows the browser's 65-byte find buffer,
backed up at `SORT_META + 128`; ordinary commands retain the 14-byte base request.
This keeps browser/build nesting within the 1 KB stack without modifying the
editor's clipboard or document. The clock's complete FAT timestamp path is
outside all borrowed wide-module pages, and the ABI checker follows it for
writes rather than assuming all wide file access is read-only.

The optional eight-byte `ModuleCommandOutput` follows the command record in
`TerminalCommandContext`. Its little-endian block, offset and count pairs are
followed by a channel (1 stdout, 2 stderr) and flags (bit 0 ends the message).
The `TERMINAL_COMMAND_OUTPUT` entry consumes up to 256 bytes from the owned upper
half of `SORT_META` (offsets 256–511), then acknowledges by clearing count.
Invalid versions, channels, flags, unowned blocks or ranges leave count intact
and set `request.error` to 1; successful consumption sets it to 0.
The producer must finish the browser clipboard restoration before reusing this
backup area for output, and must wait for acknowledgement before replacing it.

Chunks may split logical lines and CRLF pairs. A bounded partial line and channel
are saved in the final 35 bytes of the terminal state block across reloads;
wrapping follows the ordinary console width. Only the consumer allocates a WRAM
copy of that tail; the parser and other modules retain their previous BSS size.
Newlines, tabs and CRLF are handled as text, while other control bytes are
made visible rather than interpreted as renderer markup. Switching channels
flushes an accepted partial line; end-of-message flushes the final partial line.
A disconnected channel is discarded and acknowledged without adding scrollback.
`TERMTOOL` performs consumption on its second page; the host re-enters it to print
the final command result only after output has been consumed.

Build uses one stderr chunk for the existing bounded compiler/assembler error
text. This is the diagnostic summary, not a stream of every line in `build.log`.
ABI 24 requires the OS and all terminal modules to be updated together for this
request extension and the saved partial-line state.

### Standalone assembler (implemented)

`asm source.asm` assembles the saved file to the same path with `.asm` replaced
by `.gb`. `asm source.asm -o output.gb` selects another output relative to the
terminal cwd. Both operands support quotes and escapes, within the normal
forty-byte input limit. `-o` is the only option; other assembler/linker switches
and object-file output are not implemented. Command and path completion work
for the source and explicit output operands.

The input must be an existing `.asm` file of at most 65,535 bytes. Its spelling
is checked against raw directory entries. The source is loaded at viewer scratch
`$0200-$027f`, then passed as `ASM_DOC | ASM_TEXT`, so the editor is never opened,
saved or substituted for the disk file. Nearby `project.gbp` files are ignored.
Relative INCLUDE/INCBIN paths resolve from the source folder, with the same
strict lookup and reserved `/GBCSYS/` runtime namespace as terminal builds.
A large document must be closed before the assembler can use its add-buffer
scratch; the host rejects the phase before loading ASM in that case.

This first adapter creates new outputs only. Existing outputs, directories and
FAT short aliases are refused before assembly; choose another `-o` path or remove
the old output explicitly. Output cannot coincide with the diagnostic destination
or its temporary/backup paths. Both phases must complete successfully before ROM
publication starts. Every write count and close is checked; an incomplete new
output is deleted through the restored host. A failed cleanup reports the retained
path. Existing output bytes are never truncated. Once writing begins it completes
before returning, as with project builds.

The command supports `>`, `>>`, `2>` and `2>>` for its result/diagnostics. Tool
failures report the source/include name, line and existing translated error text.
The assembler/linker status, loader error, filesystem error and cancellation
remain separate. Hold B, or queue Escape/Ctrl+C, to cancel at a completed phase;
cancellation after LINK still prevents ROM publication.

`TERMTOOL`'s fourth page prepares and resumes the adapter. Bounded arguments,
paths, stage and invocation ID live in the shared viewer state block `$03ff`.
Its `AsmContext` borrows the browser's WRAM0 clipboard only after all 193 bytes
are backed up, and restores them before the output arena is used. Service action
30 adds continuation operation 4: continuation byte 1 is 1 for ASM or 0 for LINK;
the host returns the raw loader/cancel result in `request.error` and the tool
status in continuation byte 1. No module invokes another module or retains a FIL
across entries. Completed ID-2 records reuse the existing chunk/result drain.
The request stays 54 bytes; this private host service requires ABI 26, with no
new SDK jump-table slot.

`bash tests/run_terminal_asm.sh` tests preparation, arguments, emitted bytes,
existing-file protection, loader/tool failures, cancellation, short writes, close
errors, cleanup and clipboard restoration. `FATPAK_ONLY=terminal_asm bash
tests/run_browser_menu.sh` tests the actual ASM/LINK modules on DMG/CGB, including
strict includes, ignored projects, quoted output, redirected diagnostics,
cancellation and pending-editor/clipboard/find-buffer ownership.

### Standalone compiler (implemented)

`cc source.c` compiles a saved C file and builds a ROM from it, `source.gb`
beside it; `cc -S source.c` stops after code generation and writes the
assembly, `source.asm`. `-o output` picks another output for either. The unit
is a whole program, as FILE > BUILD of a `.c` outside a project makes one: the
runtime (`/GBCSYS/CC/crt0.asm`, `ccrt.asm`, `crtend.asm`) is `INCLUDE`d around
it, so `-S` output assembles on its own with `asm`. Nearby `project.gbp` files
and their `-D` defines are ignored. Quoted `#include`s resolve from the source's
folder only (the strict roots `asm` uses), `<name>` from `/GBCSYS/CC/include`.

The source must be an existing `.c` file of at most 65,535 bytes, checked like
`asm`'s. CCA.MOD reads it from the card itself (the editor is never opened or
saved); the rule is that a `CcContext.source` is a project unit only when PREP.MOD
asked for it (`ASM_COMPILE` in the shared `AsmContext`'s kind). Outputs are new
files only, as for `asm`, and `>`, `>>`, `2>` and `2>>` work the same way.

The adapter is `asm`'s (`termasm.c`, command ID 3, mode byte 3 of the state
block, laid out in `terminal_asm.h`). Its page was full, so the shared `asm`/`cc`
parser and the stderr diagnostics are on TERMTOOL's second page (`termhistory.c`). Each CC pass is its own host phase: continuation operation 4 with
byte 1 = 3 asks the host to run the pass the `CcContext` names (`next`, `path`),
and the host runs only CCA, CCB or CCC (IDs 13–15), with BUILD's progress box.
The adapter also requires each pass to name a later one. After CCC.MOD it either
writes `CC_OUT_BLOCK`'s text (`-S`) or requests ASM and LINK as `asm` does. The
unit's name and source path (one string) follow the `AsmContext` in the borrowed
clipboard, which CCC.MOD doesn't touch. CCERR.MOD isn't run: on a failed pass the
adapter writes the unit or `#include` name, `Line n`, `C ERROR n` and the name it's
about from `CcState` to stderr. Hold B, or queue Escape/Ctrl+C, to stop at the end
of any pass.

`bash tests/run_terminal_asm.sh` covers the pass chain, ROM and `-S` output,
compile errors, pass order, cancellation and usage; `FATPAK_ONLY=terminal_asm`
builds and runs a C program with an include on DMG/CGB, writes `-S` output,
redirects a compile error and cancels between passes.

### Builtin results and redirection (implemented)

Every builtin leaves its result in the session's `last_status` (`TerminalState`):
0 success, 1 failure (missing or busy path, refused write, filesystem
operation failed), 2 usage (syntax, missing or extra argument, invalid path),
126 I/O (read or entry error, sink write), 127 unknown command or a host
without the service, 130 cancelled (B, Ctrl+C or Start while paging). Tool
handoffs (`edit`, `open`, `run`, `stat`'s info screen, `find`, `grep`) report 0
once launched. `&&` and `||` read it ([below](#command-sequences-implemented)); `$?` doesn't exist yet.

These builtins print text and accept `>`, `>>`, `1>`, `1>>`, `2>` and `2>>`:

| Command | Redirected stdout |
| --- | --- |
| `cat`, `more` | The file's bytes, unchanged |
| `head` | The bytes of the first ten lines (CR, LF or CRLF each) |
| `hexdump` | The console's rows |
| `ls [-al]` | One entry per line; `-l` puts size, date and name on one line |
| `stat` | `File`/`Directory`, `Bytes:`, `Modified:` (not the info screen) |
| `pwd`, `help`, `history`, `modules` | Their lines |

The others (`cd`, `clear`, the file writes and the tool handoffs) refuse a
redirection with a usage error. Syntax and argument errors are reported on the
console before the destination is created; a command that then fails (`cat
missing > out`) leaves an empty destination, as a shell does. With `2>` the
error lines go to the file and stdout stays on the console, without paging.
A redirected command can't be cancelled: a wide page can't poll input.

TERMCMD hands a redirected command, and `help`, to TERMTOOL as
`TERMINAL_BUILD`. Its first page checks the arguments and calls the shell page
(`termshell.c`, TERMTOOL's fifth page, page 15), which runs the command with
invocation ID `COMMAND_SHELL` (4). It opens the sink once through
`TerminalRedirectOpen` and the input with its own `ModuleStream`, writes
128-byte chunks, closes both, then reuses the build's replacement transaction
(`TerminalRedirectFinish`, without a summary line). `ls` leaves out the
replacement's own `~tHHHH.tmp`. The input path is the transaction's
"manifest", so `cat a > a` is refused. TERMTOOL's pages share one
`TerminalState` in their BSS (the first page defines it): five copies didn't
fit the 3 KB of WRAMX.

`bash tests/run_terminal_redirect.sh` covers each builtin's bytes, append,
aliases, refusals and a short write; `bash tests/run_terminal.sh` and
`run_terminal_read.sh` the results. `FATPAK_ONLY=terminal_shell bash
tests/run_browser_menu.sh` checks them on DMG/CGB through FAT.

### Command sequences (implemented)

A line may hold several commands: `a ; b` runs both, `a && b` runs `b` only if
`a` succeeded (result 0), `a || b` only if it failed. They chain left to right
with equal precedence, as in a shell: in `a && b || c`, a failed `a` skips `b`
and runs `c`. A skipped command leaves the result as it was. A cancelled
command (130: B, Ctrl+C or Start while paging, or a cancelled build) ends the
whole line. Quoted or escaped operators are ordinary text; a single `&` or `|`
is still a syntax error (no background jobs or pipes yet). Each command keeps
its own redirection (`pwd > a && cat a > b`).

The line is checked before anything runs: an empty command before or after an
operator refuses it with "Missing command near ; && ||" (usage, 2); a final `;`
is allowed. History keeps the whole line and it's echoed once.

TERMTOOL's history page splits off the first command and keeps the rest, from
its operator, in the line block's `sequence` (121 bytes; the redirection
record stays at offset 424 of the state block). When the command's modules have
finished and TERMINAL runs again, it sees the pending rest and asks for
`TERMINAL_EXECUTE` without waiting for a key; the history page then takes the
next command the result allows. `TERMINAL_QUIET` (options bit 6) stops
TERMCMD and the redirection/assembler parsers echoing it again. A command that
hands off to the editor or a viewer resumes the line when that returns to the
terminal. Tab completes the line's last command, after its last `;`, `&&` or `||`
(TERMEDIT's `Lex` starts the words again there); a line with a redirection
still refuses completion.

`bash tests/run_terminal.sh` covers each operator, skips, quoting, refused lines
and cancellation; `FATPAK_ONLY=terminal_shell` runs sequences on DMG/CGB.

### Scripts (implemented)

`source file` runs a file's lines as if each were typed, one line at a time,
in the terminal's cwd (a script's `cd` stays in effect). Blank lines and lines
whose first non-blank character is `#` are skipped; CR LF, a last line without
its newline, and `;`/`&&`/`||` within a line all work. Each line is echoed as
it runs (a sequence once, whole). Script lines are not added to history; the
typed `source` line is.

The script's result is its last command's (a skipped command keeps it, an
empty script leaves `source`'s 0). The rest of the typed line runs after the
script on that result: `source setup.sh && build`. A failing command doesn't
stop a script (no `set -e`). These do, with the line's rest still running on
their result: a line over the prompt's 120 characters ("Script line N is too
long", usage 2; comments may be any length), an empty command next to an
operator (2), or a read error (126). A cancelled command (130) ends the
script and the whole line. `source` refuses a missing file or a folder (1), a
redirection, and a `source` inside a running script (2: scripts don't nest, so
a script can't call itself).

The running script's record lives in `FIND_BLOCK` from offset 256, after
FIND.MOD's two texts: a flag, the line number, the next line's file offset, the
rest of the typed line, then the script's path. `TerminalState.sequence` holds
`SCRIPT_MARK` (a newline, which can't be typed) while the next line comes from
the file, so TERMINAL continues as it does for a sequence. The history page
asks the shell page (`TerminalScriptNext`) for each line, which reopens the
file, seeks to the offset and reads 64 bytes. A typed line clears a stale
record (a session that ended inside a script). Each script line costs a full
TERMTOOL/TERMCMD round, like a sequence's commands, and there are no
variables (but `$?`), arguments, `if` or loops.

Holding B, or Escape or Ctrl+C, stops a script or a `;`/`&&`/`||` line
before its next command: "Stopped", result 130, and the rest of the line
doesn't run, as after a cancelled command. TERMINAL asks
`ModStat(MODULE_STAT_STOP)` each time it hands a line's next command (or
script line) on, never for a single command, and sets the result to
`COMMAND_STOPPED` (255), which the history page reports and turns into 130.
TERMTOOL can't ask: a wide module runs with only the LCD interrupt (no
frames, no keys), so `ModStat` answers 0 there. The check is the host's build
one (`StopPoll`, BuildPoll's), which waits a frame, so each step costs one.
Only Escape or Ctrl+C at the head of the keyboard's queue counts; a key
typed ahead of it hides it (see TODO).

`bash tests/run_terminal_redirect.sh` covers scripts against a mock card;
`FATPAK_ONLY=terminal_shell` runs one on DMG/CGB.

### echo and $? (implemented)

`echo words...` prints its words with one space between them, after the usual
quote and escape rules (`echo 'a  b'` keeps both spaces; `echo` alone prints an
empty line). It takes any number of words, within the 120-character line, and
accepts `>`, `>>` and `2>`, so `echo text > file` writes a file and `>>`
appends a line. It runs on TERMTOOL's shell page like `help`; TERMCMD and
Prepare's parse let `echo` through with more than the usual two words.

`$?` is the last result (0-255), in any command: `cd x ; echo $?`,
`echo $? > status.txt`, `cd x || echo missing >> log`. It expands unquoted and
inside double quotes; single quotes and `\$` keep it literal, and any other
`$` is still a syntax error. Each command expands just before it runs (in a
sequence or script, after the previous command's result is in), so the
history and the echoed prompt line keep `$?` as typed. A command that the
numbers would lengthen past 120 characters keeps its `$?`, a syntax error.

The history page calls `TerminalExpand` (on the assembler adapter's page, the
only one with room) after taking a command; it rewrites the input, echoes the original line once and sets
`TERMINAL_QUIET`. There are no other variables, no `echo -n` or escapes like
`\n`, and no arithmetic or tests on the result (`&&`/`||` are the way to act on it).

### Build file redirection (implemented)

`build [project.gbp] > file` replaces stdout's destination; `>>` appends.
`2>` and `2>>` do the same for stderr (`1>` and `1>>` explicitly select stdout).
There is one destination per command, after its arguments. Quotes and escapes
follow the ordinary word rules, and paths resolve from the terminal cwd.
For example:

```text
build > build.txt
build ../project/project.gbp 2>> errors.txt
build > 'build output.txt'
```

`build`, `asm`, `cc` and the text builtins (next section) accept these
redirections; the other builtins refuse one before filesystem work. Input redirection,
combined stdout/stderr destinations and pipes are not implemented. Build stdout
contains its success result; stderr contains bounded tool diagnostics and a
failure/cancellation result. This does not capture every progress message or
all of `build.log`. Redirecting stdout on a failed build therefore produces an
empty file and leaves errors in the console. Command history and the echoed
command keep the original redirection syntax.

The destination is checked before building: directories, aliases, the active
editor document, the input manifest and the terminal's spool/history files are
refused. A read-only probe also rejects existing FAT short aliases before
creating a destination or either recovery file. Append opens/closes the destination up front and checks every write,
short write and close. An append failure can leave the bytes already appended.
Replacement first writes and closes a same-directory `~tHHHH.tmp` (the invocation
ID in hexadecimal). Existing recovery names are never overwritten. Only after
all output closes successfully does the host move the old destination to
`~tHHHH.bak`, install the temporary file and remove the backup. A failed install
rolls back the backup; a failed rollback retains both files and reports their
paths. Cleanup errors return an I/O failure. This protects the old destination
from write failures; the rename sequence is not power-failure atomic. Recovery
files after an interrupted session must be inspected before removing them.

The logical file handle is `COMMAND_FILE` (2). `TERMTOOL`'s third page owns the
sink and its bounded record at terminal-block offset 424, before the partial-line
tail. No file handle or module pointer survives a return. Each chunk opens,
appends, checks and closes its sink before acknowledgement. Invalid chunks and
I/O failures keep count intact, fail the command and prevent replacement.
`TERMINAL_COMMAND_FILE` (30) asks the restored host to rename or unlink between
module phases: source in browser WRAM0, destination in the owned output arena,
operation in `invocation.continuation[0]` (2 rename, 3 unlink), result in
`request.error`. The host copies the destination into its own WRAM before I/O.
The request remains 54 bytes. Install all terminal modules with an ABI 26 host;
there is no new SDK jump-table entry.

`bash tests/run_terminal_redirect.sh` exercises parsing, original history/echo,
full-size chunks, append/replacement, short writes, close errors, every rename
failure, rollback failure and protected destinations. The emulator's
`terminal_build` fixture covers actual FAT replacement and append, quoted paths,
redirected diagnostics, rejected output paths and preservation of pending edits.

The broader target remains a context with these logical fields:

```text
version, size, invocation ID, command/subcommand ID
argc + argument offsets into a bounded host/PSRAM argument arena
cwd descriptor, stdin/stdout/stderr handles
progress/cancel state, continuation token
command exit status, structured diagnostic/output descriptors
```

Extend the versioned byte layout deliberately as these services are implemented. Arguments are data, never a string re-parsed by the module.
Large arrays/output use PSRAM offsets or host handles; small strings can use
audited copying wrappers. Module-owned pointers cannot outlive the invocation.
The context and argument arena must survive BSS resets and page swaps.

Keep the loader's return code, `module_status` and command exit status distinct:
missing/wrong-ABI modules are loader failures; a syntax error in C is a tool
failure; `grep` finding no match is an ordinary nonzero command result. Define
adapter mappings and a separate internal state for pending/yielded work.
Shell status can follow familiar 0/success, 1/ordinary failure, 2/usage error
conventions, with named codes for unavailable commands and cancellation.

Register command names against approved module IDs, entry modes, minimum ABI,
usage/help and capabilities (streaming, interactive, mutating, resumable).
One module may handle multiple subcommands. Preserve the loader's ID/header/CRC
checks; do not execute any file with a `.MOD` extension found in cwd. A command
manifest is data, not code to evaluate. Existing module entry contexts remain
valid; use adapters or an explicit new entry mode instead of guessing which
context a module received.

Examples of adapters:

| Command | Dispatch |
| --- | --- |
| `build [project.gbp]` | Implemented: existing project pipeline with explicit project selection |
| `asm file.asm [-o game.gb]` | Implemented: saved-source ASM_TEXT context, ASM then LINK; new output only |
| `cc file.c -S -o file.asm` | Planned compiler with explicit arguments and diagnostics |
| `image inspect art.png` / `image export ...` | Planned image converter command modes |
| `edit-asset map world` | Planned application session handoff, then restoration of terminal state |
| `git status` | Version-control dispatcher and its sequential phases |

The spellings are proposed FatPak commands; they do not promise full desktop
`rgbasm`/`rgblink` options or compatible `.o` files. Build, menu actions and shell
commands should call the same normalized request/validation layer so options
and behavior cannot drift.

There are two viable ways to provide new I/O while modules run:

1. Small modules call audited resident wrappers whose full callees remain mapped.
   Output may use the ordinary renderer if its buffers/pages remain available.
2. Wide modules perform bounded computation, then **return** a host-service
   request or output chunk. The host restores pages, performs file/UI work and
   re-enters the module with a continuation. Store resumable state in a PSRAM
   arena and context; the loader zeros module BSS on each entry. Never preserve
   a C call stack across this yield.

Use the second pattern for services that cannot safely run under borrowed pages.
Batch requests/chunks to amortize module reloads. Progress/cancel polling must
respect the same rendering constraints; wide-module output can be spooled and
displayed between phases, with the audited progress path during a long phase.
No command is allowed to bypass loader checks or invoke a second module itself.

## Pipes and scripts without processes

Start with redirection and explicit temporary files. Later support
`find src | grep announcer` by executing the producer completely into a bounded
PSRAM/SD spool, closing it, then running the consumer with that spool as input.
This fits sequential modules and provides useful composition without concurrency.

Document the differences: no live producer/consumer backpressure, no `yes | head`,
and possibly delayed output. Spool limits/full-card errors must stop execution
and clean up temporary state. Preserve per-stage errors; expose the last stage's
status by default and optionally a defined pipefail mode. Keep diagnostics on
stderr separate from stdout so redirected build output remains useful.

An interactive viewer/editor/application is a top-level command, not a pipe
filter. The host suspends the console, uses the existing UI/launch flow and
restores cwd, input and scrollback on return. Ctrl-C/button cancel is a
cooperative request at safe checkpoints, not an asynchronous UNIX signal or a
forced module unload during an SD write.

## Relationship to project.gbp

Keep `project.gbp` as the reproducible build manifest. `build project.gbp` should
interpret its settings through the existing parser and normalized build request.
Later asset jobs can join the same orchestration described in `GAME_ENGINE.md`.
The terminal can show the equivalent phases and diagnostics without making the
manifest an executable script.

A separate script might contain:

```sh
cd /Projects/beisbol
git status
build project.gbp && run beisbol.gb
```

Paths/command spelling here are illustrative. `rgbasm -D _DEMO` inside the
manifest sets options for its listed units; it is not equivalent to typing that
line without an input file at a prompt. Preserve existing comment/quoting and
project-relative paths. Factor shared option parsing deliberately, coordinating
with the active assembler work. Do not have the shell rewrite project files
merely to run a command.

## Git: recommended scope

Prefer a small implementation of real Git storage over an unrelated snapshot
format named `git`. Local commits and branches do not need network access.
Use a SHA-1, loose-object repository profile first, with standard blob/tree/commit
objects and refs. Git stores snapshots as related objects; branches name commits
and `HEAD` identifies the current checkout. See the official
[object model](https://git-scm.com/book/en/v2/Git-Internals-Git-Objects) and
[repository layout](https://git-scm.com/docs/gitrepository-layout).

This is a new, modest implementation, not a port of the full Git executable or
an assumption that a desktop Git library fits the module budget. Call it a
Git subset and publish exact supported repository features. A separate custom
snapshot store could arrive sooner, but should use a different command/name
and explicit import/export rather than implying Git interoperability.

| Command | First useful implementation |
| --- | --- |
| `git init`, `git config user.name/user.email` | Create the supported repository profile and identity |
| `git status`, `git ls-files` | Compare HEAD, index and disk; tracked/deleted/untracked paths |
| `git add`, `git rm` | Stage whole files/deletions; `add -A` handles both recursively |
| `git diff`, `git diff --cached` | Worktree/index and index/HEAD text comparisons; binary change summaries |
| `git commit -m "..."` | Commit the index snapshot with parent, author/committer and message |
| `git log`, `git show` | Bounded/paged history, commit metadata and file contents |
| `git branch`, `git switch`, `git switch -c` | List/create branches and change a clean checkout |
| `git restore -- path` | Replace worktree file from index; explicit discard of unstaged changes |
| `git restore --staged -- path` | Unstage from HEAD without changing worktree |
| `git restore --source REV -- path` | Recover a file from a supported revision |
| `git revert HEAD` | Initially undo the latest single-parent commit by creating an inverse commit |

The index/staging area is essential: committing must use bytes staged by `add`,
even if the file is edited again before `commit`. A branch is a reference, not
a full copied project directory. Switch preflights affected files and refuses
dirty tracked state or untracked files that would be overwritten. No automatic
stash or destructive force mode is needed initially.

Distinguish undo operations in help. `restore` discards selected working changes;
`restore --staged` changes staging; `revert` records an undo in history. Restrict
initial `revert` to a clean index/worktree and the current single-parent tip,
where the parent tree supplies the inverse snapshot. Older-commit revert needs
three-way conflict handling and belongs with the merge milestone. Initial-commit
and merge-commit revert can be explicitly unsupported. History-rewriting reset,
rebase, merge and cherry-pick are later commands.

Support revision names first as branch names, full object IDs and a bounded
first-parent form such as `HEAD~2`. Resolve abbreviations only with ambiguity
checks if added. Do not pretend to implement Git's entire revision expression
language. Preserve binary assets exactly; pixel/audio/map editors can later
provide asset-aware diffs, but binary files already work as whole-file snapshots.

## Git storage and streaming implementation

Implement incrementally with a host test harness and official format fixtures:

- Hash object headers and bodies while streaming. Write standard zlib-compressed
  loose objects; an initial writer can use DEFLATE stored blocks to avoid a
  sophisticated compressor, trading card space for code size. Reading objects
  made by desktop Git still requires a general compatible inflater with bounded
  history storage. Reuse a proven image codec core where appropriate, not its
  PNG-specific framing. The object header/ID/compression relationship is described
  in [Git Objects](https://git-scm.com/book/en/v2/Git-Internals-Git-Objects).
- Generate trees with correct modes, byte ordering and tree-specific name sorting;
  serialize commits with exact parent/tree/identity/time/message fields. Keep
  author timezone offsets and handle an unset clock explicitly. Use known
  bytes/expected IDs to validate serialization before introducing CLI commands.
- Use the standard version-2 index, with checksums and sorted entries, rather
  than a private staging database that desktop Git cannot read. Stream merges
  of index records for `add`; retain the staged object ID and mode. Stat fields
  can be conservative; hash content when uncertain about change detection.
  Reject unknown required extensions and unmerged entries initially. Follow the
  [index specification](https://git-scm.com/docs/gitformat-index).
- Store loose refs, symbolic HEAD and recovery logs. Before updating a ref,
  verify its old value, acquire the relevant lock and publish objects first.
  Append reflogs where supported; never treat unreferenced objects from an
  interrupted command as committed history.

Do not load an entire large image, map, index or repository into WRAM. Use
chunked file I/O, PSRAM-backed scratch, external sorting/streamed walks where
needed, and explicit bounds for directory depth and history traversal. Build
diffs with bounded line tables; large/binary files may use a summary initially.
Check every referenced object's type, decoded size and content ID.

The loose-only profile must detect objects stored only in packs, packed refs,
SHA-256 repositories, linked worktrees, alternates, shallow/partial histories,
submodules and unsupported index/features before mutating anything. Some can
be supported independently later. A repository repacked by desktop Git may
therefore need conversion before this first client can use it. Packs involve
compressed and delta-based representations; they also underpin normal Git
transport and bundles. Neither `clone` nor bundle import is a small addition
to loose-object support. See the
[pack specification](https://git-scm.com/docs/gitformat-pack).

The baseline must initialize and use repositories on the Game Boy independently.
A documented desktop preparation/import tool is optional interoperability,
not a required step for every commit. Later read support for pack indexes,
REF/OFS deltas and bounded delta reconstruction would allow existing desktop
repositories more directly. Keep pack writing/GC separate; loose full snapshots
will consume card space quickly for changing binary art/music. Report usage and
never prune history automatically in the first version.

## FAT compatibility and repository recovery

Git stores path names and modes that FAT cannot always represent. Preflight
every checkout for case collisions, reserved/invalid names, trailing-dot/space
aliases, path/component limits and file/directory conflicts. Treat symlinks,
gitlinks and executable modes explicitly: reject unsupported checkout types or
preserve executable metadata in the index without inventing FAT permission bits.
Never silently rename tracked paths or normalize file contents.

Object filenames fit the current component budget, but nested branch refs,
temporary `.lock` suffixes and total repository paths need separate checks.
Git tree sorting remains byte-sensitive even though FAT lookup is not. Preserve
canonical tracked spelling and plan case-only renames through a temporary name.
Generic directory APIs must expose dot directories without recursing into
`.git` during worktree scans.

Use a plain-byte profile initially: no line-ending conversions, clean/smudge
filters, LFS, hooks, signing or arbitrary config execution. Detect attributes or
configuration that changes interpretation and report unsupported features.
Implement a documented `.gitignore` subset with tests before using it for
recursive add/status; reject unsupported patterns rather than silently selecting
unexpected files. Default templates should ignore generated builds, spools,
asset-session workspaces and recovery/trash files while retaining editable
sources. Existing repositories can intentionally track generated files.

A commit writes immutable objects before index/ref publication. A branch switch
or restore changes multiple worktree files, so it needs a separate recovery plan:
enumerate changes, check free space, retain original files, journal completion,
and update HEAD/index only at the appropriate commit point. On interruption,
finish or roll back deterministically before accepting another mutation. Retain
backups until the new checkout verifies. FAT sync/rename do not make an entire
checkout atomic; locking must cover both metadata and recovery transactions.

Run one repository mutation at a time. Refuse to steal unexplained lock files;
offer explicit recovery after validating the session/journal. Reflogs and local
backups aid recovery but are not a backup against SD-card failure. An offline
repository-copy/export workflow is sufficient initially; network fetch/push
requires hardware transport plus Git protocol, authentication and likely TLS,
which are separate work.

## Packaging the Git commands

Start with a logical `GIT.MOD` front end, measuring code size early. Split by
phase if necessary: object/hash/codec, index/tree work, history/diff and checkout
planning may require separate modules. One host dispatcher sequences them under
the single `git` command. Persist command state in a versioned PSRAM record;
no Git module calls another module or keeps pointers across invocations.

Filesystem mutations go through `ModStream` (mkdir, unlink and rename were added
for Git and moved off the borrowed pages: see [GIT.md](GIT.md#the-git-command)). Reuse
the command runtime's output/cancel/I/O protocol rather than creating a second
Git-specific filesystem ABI. Long hashes, inflates and scans need progress and
cooperative cancellation before any irreversible publication step.

## Delivery and validation

1. **Console and read-only shell (implemented).** Prompt, history, cwd, completion, paging,
   `ls/stat/cat/hexdump` and module discovery. Verify document/scrollback ownership.
2. **File operations and tool commands (in progress).** Strict paths and raw
   directory iteration, single-directory `mkdir/rmdir`, no-overwrite `cp` (files, and folders with `-r`), file/directory `mv`, permanent single-file `rm` and `touch` are implemented.
   Independent writable streaming handles, a versioned build command adapter,
   separate build results and cancellation between module phases are implemented.
   Build stdout/stderr redirection, append and safe replacement writes are implemented.
   Standalone `asm` is implemented with saved-source input, explicit output,
   result streams and cancellation; `cc` too. Every builtin sets a result, and
   the text builtins redirect; `;`/`&&`/`||`, `source` scripts and `cp -r` are
   implemented. Existing editor/viewer,
   application, info and search adapters are implemented.
   Keep existing menu/module callers working.
3. **Batch composition.** Redirection, short-circuit sequences, scripts, then
   bounded spooled pipes. Test cancellation, full cards, incomplete output,
   quoted paths, glob limits and input/output aliases.
4. **Git storage.** Implement object hashing/encoding, trees/commits, refs and
   standard staging/index in a host harness. Cross-check with desktop `git
   hash-object`, `cat-file`, `ls-tree`, `status` and `fsck` on disposable fixtures.
5. **Local history on hardware.** Initialize, stage, commit, inspect/diff, branch,
   switch, restore and restricted revert. Test staged-versus-edited bytes,
   additions/deletions, binary assets, first commit and multiple branches.
6. **Reference workflow.** On Game Boy, branch beisbolgb, edit code and assets,
   inspect/stage/commit, build/run, restore an edit and revert a committed tip.
   Switch back without touching untracked work or development saves. Verify the
   resulting repository with desktop Git as an interoperability test.

Inject failures around each file/object/index/ref/checkout publication step.
Test hidden files, case/path conflicts, unsupported packed repositories, bad
checksums, disk exhaustion and reboot recovery. Run loader/ABI/editor regression
tests and exercise both one-page and wide command modules. Record DMG/CGB
timings, module sizes, WRAM/stack high-water marks, spool/scratch use and card
space amplification before expanding to pack support or merging.

The first complete terminal is useful once a user can organize project files,
run the same tools as BUILD/RUN, and maintain honest local Git history without
leaving the Game Boy. Full UNIX compatibility and online hosting can remain
separate ambitions.
