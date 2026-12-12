# C compiler

[Architecture](ARCHITECTURE.md) · [Assembler](ASSEMBLER.md) · [Modules](MODULES.md) ·
[TODO](../TODO.md)

An on-device C compiler for Game Boy programs (status below). It produces readable,
RGBDS-compatible SM83 assembly that `ASM.MOD` can assemble. The compiler runs on DMG as
well as CGB; its output runs on Game Boy hardware without FatPak services. SGB programs
still execute Game Boy code; a SNES compiler is outside this project.

This is a small, freestanding compiler with one target, a documented C subset, and a
small runtime. It is not a portable compiler framework, a replacement for all of SDCC,
or initially a way to rebuild FatPak itself. Correct code without peephole definitions
is a requirement, including when optimization is disabled.

## Status (2026-11-21)

FILE > BUILD and RUN work on a `.c` file on the Game Boy (Gearboy, DMG and CGB; not
tried on hardware yet): three modules compile it, `ASM.MOD` and `LINK.MOD` build the ROM
beside it. The same code runs on a PC for the tests: `make test-cc`
(`tests/test_cc.py`), and `tests/run_cc_build.sh` in Gearboy. Error messages on the
device are numbers: [CC_ERRORS.md](CC_ERRORS.md).

### Using it

Open a `.c` file and BUILD (or RUN). Outside a project the compiled unit is one file: it
can `#include` headers (`"name"` from the file's folder and those above it, `<name>`
from `/GBCSYS/CC/include`). The runtime (`/GBCSYS/CC/crt0.asm`, `ccrt.asm`,
`crtend.asm`) is `INCLUDE`d around the unit: `main` runs with interrupts off; its `int`
result is at `$C000` and `$C002` becomes `$A5` when it returns. An error shows the file,
`Line <n>`, `C ERROR <n>` and the name it's about, and moves the cursor to the line (in
the document). The shell's `cc file.c` builds the same ROM from a saved file (`cc -S`
writes the assembly; [TERMINAL.md](TERMINAL.md#standalone-compiler-implemented)). `make
assemble` copies the runtime and headers to the card with the modules.

**In a project** (2026-11-22; ASSEMBLER.md's `project.gbp`), a C unit is the assembly it
compiles to, `_name.asm` beside `name.c`, as a Makefile would hand it to `rgbasm`:
listed on a `main` line, or `INCLUDE`d by an assembly unit (beisbol's `play_ball.asm`
includes `src/baseball/_announcer.asm`). BUILD, from any file of the project (a `.c` one
too), first has PREP.MOD look for C units whose assembly is missing, older than the
`.c`, or either without a clock's time: the `main` lines' files, then every file
`build.obj` says the last build's units read (so an included one is seen from the second
build on). For each, the host (`CompileUnit`, `src/editor/build.c`) runs CCA to CCC with
`CcContext.source`, the unit read from the card, and writes `_name.asm`, then asks
PREP.MOD again from the next one; the build then goes on as for assembly.

A project's unit is compiled as SDCC places it (`CC_SDCC`), so it can replace SDCC's
output: code and constants in `SECTION FRAGMENT "<path>_CODE", ROMX`, data in
`"<path>_DATA"` and zero-initialized data in `"<path>_BSS"` (`WRAMX`), `<path>` as
project.gbp's folder names it (`src/baseball/announcer.c`). The runtime's helpers it
calls come in its code fragment (`copy_runtime`: `rt/ccrt.asm`'s text, every `__cc_`
name as `__<unit>_cc_`), so the file needs nothing else and `rgbasm` on a PC assembles
it as SDCC's. The unit gets project.gbp's `rgbasm` line's `-D NAME[=VALUE]` defines too
(`project_defines`, as beisbol's Makefile hands the same `DEFINES` to rgbasm and sdcc:
its strings need `LANG_EN`). A quoted `#include` is found beside the file that includes
it (`../` folded), then as before. Initialized data (not `const`) still uses the
`cc_init` records: list `GBCSYS/CC/cchead.asm` before the C units and
`GBCSYS/CC/crtend.asm` after them, and call `_cc_init` once from the start-up after
clearing WRAM. Calls between C and assembly use SDCC's convention (below). A header's
change isn't seen yet (edit the `.c` or delete its `_name.asm`); without a clock, every
C unit compiles at every BUILD. An error shows the unit's file and line; the cursor
stays. Where the assembly goes isn't configurable yet. beisbol's announcer: 3,472 bytes
from SDCC, 5,719 from CC (the whole runtime is copied in: a copy of only what's called
would save most of the difference). Test: `tests/ccproj`, the device test's
`ProjectCase` (listed units, an included one first stale, a header chain with `../`).

Historical Gearboy timings for an 80-line arithmetic fixture were about 90 seconds on
CGB and three minutes on DMG. Module loading, cross-page calls, parsing generated
assembly and stack-based locals dominate small builds. Use `CC_PROFILE=<file>
tests/run_cc_build.sh <fixture>` for a current profile.

While a pass runs, the box shows `Compiling n/3`, the document's name and the line, like
the assembler's: every 16 lines `CC_TICK` (cc.h) calls `cc_progress`, which writes the
pass (6 to 8) and the line into the AsmContext's `pass` and `progress` (clear of the
CcContext's fields) and calls `ModProgress(0)` on the OS's stack; BuildStart sets
`BuildProgress` for each run of the chain.

### Pieces

| Part | Where |
| --- | --- |
| Pass A, preprocessing: CCA.MOD, 4 pages | `modules/cc/cc_pre_*.c`, `cc_pre.h`; `cc_dev_pre.c` (ModSource, ModLoad) |
| Pass B, parsing: CCB.MOD, 5 pages | `modules/cc/cc_parse_*.c`, `cc_parse.h`; `cc_dev_parse.c` |
| Pass C, code generation: CCC.MOD, 4 pages | `modules/cc/cc_gen_*.c`, `cc_gen.h`, `cc_ops.h`; `cc_dev_gen.c` |
| The error box: CCERR.MOD | `modules/cc/cc_err.c` |
| In every pass, A and B, B and C | `cc_core.c`, `cc_arith.c`, `cc_types.c` |
| Page-local accessors (`CC_NEED_*`, `scripts/cc_pages.py`) | `cc_acc.h` |
| Layouts, PSRAM map, host interface; tables; context and state | `cc.h`, `cc_int.h`, `cc_ctx.h` |
| Codes and their English | `cc_msg.h`, `cc_msgs.c` (`scripts/cc_errors.py` writes CC_ERRORS.md) |
| Start-up, helpers, end of data records | `modules/cc/rt/crt0.asm`, `ccrt.asm`, `crtend.asm` |
| `hardware.h`, `stdint.h`, `stddef.h`, `stdbool.h`, `limits.h` | `modules/cc/include/` |
| Host (`BuildStart`, assembly) | `src/editor/build.c` |
| PC harness: `cc_host [-I dir] [-D n[=v]] [-u unit] [-M deps] in.c -o out.asm` | `tests/cc_host.c` |
| Gearboy runner: prints `main`'s result | `tests/cc_run.cpp` |

Supported: everything in "Start with" below, plus structs/unions (members, nesting,
copies, initializers), `switch`, `goto`, enums, function pointers, static locals, `long`
through runtime helpers, function-like macros and `#if` arithmetic. `#` and `##` in
macros, designated initializers, compound literals, struct arguments/returns, variadic
functions, bitfields, floating point, `long long`, `#pragma` and inline assembly are
rejected with an error. `f()` declares a function without parameters, as `f(void)` does.

### The passes

Each pass is a wide module, and they hand over only through PSRAM (`cc.h`'s map, in
`ASM.MOD`'s areas, free until it runs):

- **A** (`cc_pre_*`) lexes and preprocesses into a token stream (8 bytes a token,
  `TK_LINE` markers for lines and files). Names (64-byte records, hash chains), macros,
  macro bodies and expansions, string literals (a heap) are in PSRAM.
- **B** (`cc_parse_*`) parses the stream. Symbols (never removed: a name's visible
  symbol heads a `shadow` chain), types, fields and expression trees (16-byte records,
  kept for C) go to PSRAM, and each statement becomes ops in the statement stream
  (`IR_*`, `cc_int.h`), static data too (`IR_D*`). Its `gen_*` are stream writers that
  mirror the stack depth.
- **C** (`cc_gen_*`) replays the stream through the code generator, writes the text
  sinks, and joins them at `CC_OUT_BLOCK` (64 KiB at most: `ASM.MOD`'s document limit),
  with the runtime's `INCLUDE`s on the device (`CC_WRAP`).

Every table is read and written by value through small functions (`SY_KIND(i)`,
`ND_A(n)`...): no pointer into the PSRAM window survives the next select. On the PC the
window is one 512-byte buffer written back and reloaded at every select, so a stale
pointer fails the tests there too; PSRAM starts out as `$A5`s.

The host (`BuildStart`) runs CCA.MOD; each module names the next in the context
(`cc_chain`): CCB, CCC, or CCERR.MOD after an error, which writes the box's text and the
cursor's place. An error ends a pass through `ModAbort` (ABI 14, `ModuleAbort`'s second
label), which also resets the far-call depth; on the PC, `longjmp`. CCC.MOD fills in the
`AsmContext` (sharing the context's storage) for `ASM.MOD`'s `ASM_TEXT`.

### Fitting the modules

What the module rules required:

- Pages: each page is one or more whole sources, mapped alone at `$A000`. A recursive
  cycle stays on one page (expressions on `cc_b_expr`, the code generator's on
  `cc_c_gen`), since each call between pages takes one of the OS's 16 far-call frames
  (Gearboy: 9 at the deepest). A pointer to a page's constants can't cross pages: the
  generator emits instruction codes (`cc_ops.h`, 113 templates on `cc_c_emit`),
  `out_str` copies a literal to the stack first, and the hot accessors are copied into
  each page (renamed by `CC_PAGE`).
- No SDCC helpers (`cc_mul32`, `cc_divmod32`...), no `memcpy` from struct assignments
  (`tok_copy`), no initialized data, no struct returns, no libc.
- Stacks: each pass runs on its own stack in its BSS (1,792, 2,560 and 2,560 bytes;
  `cc_dev_*.c` switch to it in `ModuleMain`): the OS's 1 KiB also holds BuildFile's
  frames, and FatFs under `ModLoad`. `ModLoad` (which may hold the BSS elsewhere while
  it draws progress) runs on the OS's stack. Gearboy: the OS stack 804 bytes deep at
  most (FatFs reading an `#include`), the passes' own up to 679, 524 and 435 bytes
  (`preproc.c`, `calls.c`). BSS in all: 2,922, 2,768 and 2,709 bytes (of 3,072). Scratch
  arrays (cases, labels, initializer items, declarator operations, struct members) are
  in PSRAM.
- SDCC 4.2.0 miscompiled two places silently (the PC build was right): `store_to` lost a
  register across a spill, and `local_declaration`'s address-taken struct shared its
  stack slot with a later local. Both are rewritten around it. `run_cc_build.sh`
  compares the assembly the modules write with the PC's byte for byte, which is how they
  were found: trust that, not the PC.
- Size: CCB's five pages are 6,720 + 6,915 + 6,300 + 6,824 + 6,634 bytes of 7,424; CCC's
  `cc_c_gen` is 7,283. Growth needs care.
- The OS has almost no room: `BuildStart` is assembly, `NameChar` moved to page 4 and
  `BuildModule` to page 6 to make space (every page is at 98-99%).

The PC harness builds each pass as its own object, only its entries global, so the
passes share nothing but the emulated PSRAM.

### Tests

`test_cc.py` compiles each `tests/cc/*.c` (the address sanitizer watches the compiler),
links it with the runtime through RGBDS, and runs it in Gearboy as CGB and DMG; `main`
returns 0 or the line of its first failed `CHECK`. The same units built through
`ASM.MOD` and `LINK.MOD` (`build/asm_host`) must give the same ROM byte for byte.
`abi.c` links with `tests/cc/sdcc/abi_peer.c`, compiled by SDCC 4.2.0 (`--sdcccall 1`),
and calls both ways. `hardware.c` polls `LY`, writes VRAM with the LCD off and reads it
back. 27 bad programs check the error messages and lines. `run_cc_build.sh` does FILE >
BUILD on the fixtures on a fresh card in Gearboy (CGB and DMG), runs each ROM built
there, checks an error's box and cursor, and records the far-call depth and stack.

How the code differs from the plan below:

- No per-function IR: statements are generated as they're parsed (in pass B, as stream
  ops). Each full expression is a typed tree, constants folded and every promotion and
  conversion explicit. Locals are allocated on the stack at their declaration and freed
  at the end of their block. `cg_depth` tracks every push, so each `break`, `continue`,
  `goto`, `case` and `return` moves SP by a known amount; a `goto` or `case` into a
  block at another depth goes through a stub that adjusts SP.
- Code generation: a value is in HL, extended to 16 bits by its type, or in DEHL for 32
  bits. Binary operators take the left operand in DE and the right in HL; stores go
  through BC. Constant operands, short shifts and comparisons are inline.
  Multiplication, division, variable shifts, 32-bit operations, struct copies and
  indirect calls (`__cc_jphl`) call `ccrt.asm`. All branches are `jp`. Locals all live
  on the stack: correct, but slow and big.
- Output goes to six sinks, each one section per unit: code, rodata (`const` objects),
  strings (literals, as numeric `DB`s), data, init records (`SECTION FRAGMENT
  "cc_init"`: `DW dest, end` and the bytes) and bss. Link `crt0.asm` first and
  `crtend.asm` last: crtend ends the records.
- Names: `_name` for external symbols, `__unit_name` for statics, `__unit__s<n>` for
  static locals, `__unit__<n>` for literals and record ends, `.L<n>` for local labels.

## Build contract

```text
C + headers -> CCA -> CCB -> CCC -> generated .asm -> ASM -> LINK -> .gb
handwritten .asm ------------------------------------^
```

The host runs each stage after the previous module returns. One C translation unit
produces one assembly translation unit; project builds mix it with handwritten RGBDS
units. Menu BUILD saves its document as needed; terminal `cc` and `build` use saved
files. See [TERMINAL.md](TERMINAL.md).

## Language and data model

Use familiar C syntax and C99 integer semantics for the supported features. Do not call
the result a complete C99 implementation. Unsupported constructs produce explicit
errors.

| Property | Contract |
| --- | --- |
| Bytes and byte order | 8-bit bytes, little-endian |
| `char` | 8 bits; plain `char` unsigned; explicit `signed char` supported |
| `short`, `int` | 16 bits, signed unless qualified |
| `long` | 32 bits, using runtime helpers |
| `_Bool` | Stored in one byte, normalized to 0 or 1 |
| Object/function pointers | 16-bit near addresses; null is zero |
| `size_t`, `ptrdiff_t` | Unsigned and signed 16-bit integers respectively |
| Alignment | Byte alignment, including aggregate members; no implicit padding |
| Signed representation | Two's complement; signed right shift is arithmetic |
| Execution environment | Freestanding; no implicit hosted library or OS |

Apply integer promotions and usual arithmetic conversions before selecting instructions.
In particular, two `unsigned char` operands generally promote to signed 16-bit `int`;
they do not automatically perform byte arithmetic. Unsigned arithmetic wraps at its
type's width. Signed division truncates toward zero and the remainder follows the
dividend's sign. RGBDS expressions have different division/remainder rules, so evaluate
C constant expressions in the compiler. Signed overflow, invalid shifts and invalid
pointer arithmetic retain C's undefined behavior; diagnose these when evident in a
constant expression.

Structs/unions, enums, switch, goto, function pointers, static locals and 32-bit
integers are implemented. Aggregate arguments/returns, designated initializers, compound
literals, variadics, bitfields, floating point, `long long`, pragmas and inline assembly
remain unsupported. `f()` means no parameters.

Preprocessing includes quoted/system headers, object/function macros, include guards,
conditional arithmetic, `#error`, `__FILE__` and `__LINE__`. Stringification, token
pasting and variadic macros are not implemented.

## Calling convention

What SDCC 4.2.0 #13081 (`-msm83 --sdcccall 1`) does, as `tests/cc/abi.c` checks both
ways:

| Argument | 8 bits | 16 bits (and pointers) | 32 bits |
| --- | --- | --- | --- |
| first | `a` | `de` | `debc` (`bc` low) |
| second, after one in `a` | `e` | `de` | stack |
| second, after one in `de` | `a` | `bc` | stack |
| second, after one in `debc`; third and later | stack | stack | stack |

Stack arguments are pushed last first, packed by size (a byte takes one byte: `push hl`
/ `inc sp` with the value in `h`), and the callee removes them (`pop hl` / `add sp, n` /
`jp hl`). Results are in `a`, `bc` or `debc`. Every register is clobbered by a call. CC
passes `a` arguments by pushing them with the value in the high byte and popping them
with `pop af`, so HL can hold the target of an indirect call.

Near pointers contain no bank. Interrupt and banked entry points require assembly
wrappers. Stack-depth accounting covers locals, temporaries, arguments and every
control-flow edge; recursion prevents a general total-stack bound.

## Remaining work

- Confirm compiler builds and mixed SDCC calls on DMG/CGB hardware.
- Track header changes, compiler/runtime version and flags in project rebuild decisions;
  changing only a header does not currently recompile a C unit.
- Improve generated-code size and speed with measured changes. Retain volatile accesses,
  short-circuit behavior and correct spills without peephole fixes.
- Improve diagnostics beyond numeric errors: macro/include context, columns and mapping
  assembler/link errors back to C source.
- Relax the generated-assembly capacity only with an explicit streamed handoff; source
  and output sizes need independent limits.

Use defined-behavior fixtures against SDCC, boundary-value arithmetic tests and
ASM/RGBDS byte comparisons. Device tests are essential: native tests cannot catch SDCC
miscompilation of the compiler or pointers crossing borrowed pages.
