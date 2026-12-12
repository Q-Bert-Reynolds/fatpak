# PNG image viewer plan

[Architecture](ARCHITECTURE.md) · [Modules](MODULES.md) · [Game
development](GAME_ENGINE.md#pixel-palette-and-font-tools)

Status: proposed. FatPak edits raw 2bpp tiles and tilemaps, but has no PNG viewer or
decoder. The first target is the PNG/GIF assets used by Beisbol; general photo viewing
can follow.

## Implementation direction

Use modules and the existing host services first:

- `ModRead` streams the host's open file; `ModLoad` stages a bounded file in PSRAM;
  `ModStream` provides independent read/write handles.
- Wide modules span up to five 7,424-byte code pages. Batch decoding can run separately
  from the interactive viewer, which retains its state in PSRAM.
- `GIT.MOD` already has a zlib inflater (`modules/git/git_inflate.c`) with a 32 KiB
  history interface. It is a candidate for shared codec code, not yet a PNG decoder.
- `ModBackground` provides a canvas on DMG, CGB and SGB fullscreen. Decoded images still
  need tile allocation and palette conversion for each display.

A PNG implementation needs chunk validation, IDAT streaming, DEFLATE history, scanline
unfiltering, supported colour/depth handling and bounded image storage. Keep the history
in PSRAM: CGB's 32 KiB WRAM includes fixed bank 0 and seven switched 4 KiB banks, and
cannot also provide a spare 32 KiB history buffer. DMG has only 8 KiB WRAM.

Start with measured limits for dimensions, scanline length and decoded size. Reject
unsupported inputs before replacing a document. Test every PNG mode used by the
reference assets, all five filters, split IDAT chunks, truncated streams and
decompression limits. Compare decoded pixels against a desktop decoder.

## Standalone alternative

A separate viewer ROM could exchange data through MBC5 cartridge RAM, but it would lose
normal OS file access and need a dedicated launch/return protocol. The ordinary game
launcher loads saves, so staging an image in SRAM and then calling `LaunchGame` would
risk overwriting it. A tool session would also need ownership tracking, recovery and a
tested return path.

No `VIEWER.GBC`, SRAM container or direct jump to `WarmMain` is implemented. Use the
[standalone application plan](GAME_ENGINE.md#standalone-applications-only-if-needed)
only if a measured module limitation requires it.
