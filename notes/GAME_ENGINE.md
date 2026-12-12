# Building a game on a Game Boy

[Architecture](ARCHITECTURE.md) · [Modules](MODULES.md) · [Compiler](COMPILER.md) ·
[Assembler](ASSEMBLER.md) · [Image viewer](IMAGE_VIEWER.md) · [EverDrive](EVERDRIVE.md)

Goal: create, edit, build and play a game entirely from a Game Boy running FatPak, with
the SD card as the project disk. The reference is `~/Projects/beisbol/beisbolgb`.
Success means regenerating its assets from editable sources, compiling its C,
assembling/linking its units and running the result without a PC. Rebuilding checked-in
generated assembly is an intermediate milestone; it does not close the asset-authoring
loop.

This is a development suite around the game's existing engine. It does not require
replacing beisbolgb's renderer, map runtime, GBT Player, sound driver or game logic with
a new universal engine. Preserve their formats and behavior first; extract reusable
tools and libraries as experience warrants.

Status: plan (revised 2026-12-04). Names below are proposals, not installed tools or
reserved module IDs. Detailed plans: [map editor](MAP_EDITOR.md), [metasprite
animation](ANIMATION.md). Unity stays in use alongside the device: the editable formats
are shared, not replaced (see [Source
formats](#source-formats-and-desktop-interoperability)).

## What the reference actually builds

The inspected checkout has 267 PNGs, 44 GIFs, six music `.mod` files, three FX Hammer
`.sav` banks, sixteen CSV files and five `.gbmap` files. These counts are an inventory
snapshot, not limits. Images include indexed, grayscale, grayscale-with-alpha, RGB and
RGBA sources; handling only indexed PNG would not cover the reference.

| Editable source | Current producer/exporter | Required game outputs |
| --- | --- | --- |
| `img/**/*.png` | `img2rgbds.py` | `.tiles`, single `.tile`, `.tilemap`, `.propmap`, assembly labels/constants; shared tilesets for image folders |
| `img/**/*.gif` | `img2rgbds.py` | Shared animation tiles, per-frame tilemaps, assembly; special `_2x` expansion |
| Player portraits and batting/pitching animations | `roledex.py`, `asset_utils.py` after image conversion | Six player-image groups, default animation pack, player-animation pack, image constants and references |
| `img/**/*sgb_border.png` | `sgb_border.py` through image conversion | SNES-format border tiles/map/palettes and assembly/binary wrappers |
| `maps/*.gbmap` | Unity v1 exporter; v2 conversion/device loading built, Unity v2 pending ([MAP_EDITOR.md](MAP_EDITOR.md)) | Map headers, palettes, strings, doors, chunks, object references, items, areas, tile animations and graphics references |
| `.gbstamp`, `.gbavatar`, `.gbms` | Unity exporters; `.gbms` v2 is planned ([ANIMATION.md](ANIMATION.md)) | Reusable stamps, directional avatar animation references, initial sprite poses and subsequent frame changes |
| `music/*.mod` | `mod2gbt.py` invoking `mod2gbt.c` | GBT Player pattern/order data as `.asm` plus compact `.bin` |
| `sfx/*.sav` and optional `.txt` names | `fxhammer.py` | Named effects, priority/channel headers, timed CH2/CH4 entries and lookup macros |
| `roledex.csv`, `learned_moves.csv`, `taught_moves.csv` | `roledex.py` | Player stats, names/descriptions, learnsets, compatibility bits, graphics linkage and constants |
| `moves.csv`, `items.csv`, `teams.csv` | `moves.py`, `items.py`, `teams.py` | Data, strings, IDs, coach/team/lineup records and conditions |
| `data/strings/*_strings.*.csv`, `src/charmap.asm` | `translate.py` | Language-selecting assembly/includes and C headers with encoded/wrapped text |
| `src/constants.asm` | `build.py` | C constants header |
| C, handwritten assembly and project settings | SDCC, RGBDS, Makefile / `project.gbp` | Configured ROM and symbols |

`generate_assets.py` currently runs constants, music, SFX, images, moves, items,
roledex, translations and teams. **It does not run `maps.py` or Unity.** `maps.py`
constructs the map directory/include assembly; it does not turn a Unity scene into a
map. Replacing only the Python build scripts would leave world authoring dependent on a
PC.

The `.gbmap`, `.gbstamp`, `.gbavatar` and `.gbms` files inspected here are RGBDS text,
not opaque binary or JSON. `Overworld.gbmap` is about 245 KB of source describing about
7 KB of runtime data. An editor loads compact records into PSRAM, not the text into the
65,024-byte text buffer.

## Modules first, standalone applications only where needed

FatPak owns projects, SD access, source text, builds, diagnostics and saves. Visual
editors are **modules**. MAPVIEW and TILEVIEW already show the pieces work: a
full-screen canvas through `ModBackground` on DMG, GBC, SGB at 160×144 and SGB
fullscreen; PSRAM for documents and undo; the host's menus, OSK, help and file access;
and resuming after a menu or another module. A module is limited to 7,424-byte pages
(wide modules span several), runs one at a time, and has only a reserved cursor sprite
rather than a general sprite-composition API, so:

- editors split into a main module plus panel modules loaded on demand (as the text
  editor loads FIND and NAME);
- persistent state lives in the module's context and PSRAM, never BSS;
- canvases compose sprites into BG tiles and report hardware sprite limits instead of
  showing them.

| Proposed component | Form | Responsibility |
| --- | --- | --- |
| Project hub | Host orchestration, optional `PROJECT.MOD` UI | Asset browser, dependency status, editor launch, build/run, validation report |
| `TILEVIEW.MOD`, `HEXVIEW.MOD` | Existing modules | Quick inspection of generated graphics and binary data |
| `IMAGE.MOD` | Batch module(s) | PNG/GIF import/export and Game Boy graphics compilation; split codecs if needed |
| `WORLD.MOD` | Batch module(s) | v1 to v2 conversion and validation of maps, stamps, avatars and metasprites (or a PC script) |
| `MUSIC.MOD`, `SFX.MOD` | Batch modules | Tracker and FX Hammer saves to the game's formats (tabled) |
| `DATA.MOD`, `TEXT.MOD` | Modules, split by size | Game tables, constants, translations, charmap encoding and validation |
| `PACK.MOD` | Batch module | Packed graphics, pointer tables, assembly wrappers and bank-size checks |
| `PIXEL.MOD` | Editor module(s) | Pixels, tiles, palettes, fonts, image compositions and the SGB border workspace |
| `ANIM.MOD` | Editor module ([ANIMATION.md](ANIMATION.md)) | Metasprite clips first; later avatars, stamp and tile animations, GIF frames |
| `MAPVIEW.MOD` | Editor module ([MAP_EDITOR.md](MAP_EDITOR.md)) | Chunked maps, stamps, collisions, doors, objects, areas and events |
| Table/translation forms | Small modules | Record-oriented editing of CSV sources with reference pickers and text preview |
| `CCA.MOD`/`CCB.MOD`/`CCC.MOD`, `ASM.MOD`, `LINK.MOD` | Existing | Code compilation, assembly, placement and ROM finalization |

Share code between editors as `modules/lib` sources (the metasprite decoder, the tile
picker, palette widgets, the cursor/outline overlay), not as one large binary. Every
editor creates a new asset as well as opening an existing one, and saves through the
host's streaming write calls (temp file, commit with a `.bak`, abandon), which the map
editor now uses through `ModStream`.

Audio is authored in third-party tool ROMs whose saves FatPak converts, so it needs
converters, not editors ([Music and sound effects](#music-and-sound-effects)).

## Standalone applications (only if needed)

This section is about FatPak's *own* editors built as separate ROMs. Running third-party
tool ROMs (FX Hammer, a tracker) needs none of it: the game launcher already loads their
save and backs it up to the card on return.

A standalone `.gbc` of ours loses the OS's SD and PSRAM access and its SGB fullscreen
display, so it would need an exchange protocol through MBC5 cartridge SRAM. Build it
only when an editor proves it can't be a module:

1. FatPak saves its state and backs up the cartridge-RAM owner's save through the
   existing ownership machinery, and records a pending session on SD.
2. The host stages the asset and its dependencies into a bounded, versioned package in
   SRAM, in an order that keeps game-save loading from overwriting it. The launch path
   needs an explicit tool mode.
3. The application edits the package through normal MBC5 RAM banks.
4. Save marks a complete result in SRAM, then returns through the cartridge menu path or
   a tested return service.
5. On return or the next boot, FatPak recognizes the session before treating SRAM as a
   game save, validates the result, writes the files and updates dependency state.

The package carries magic/version, session ID, asset type, revision, offsets/lengths,
status, checksums and a double-buffered commit generation. Stale sessions, bad lengths
and partial commits are rejected. Tool sessions are insulated from cheats, save-state
loads and save-name collisions. Test power loss at every step. Plan on 128 KiB of SRAM
at most until it's verified on the EverDrive.

## Source formats and desktop interoperability

Keep original PNG/GIF, tracker MOD, FX Hammer SAV and CSV sources importable. The game
keeps consuming its existing runtime formats. Initially target equivalent output for the
checked-out reference, including established symbols, IDs, bank requirements and
ordering. Make ordering explicit: directory enumeration is not a stable ID or
tile-number scheme.

Unity stays. The world and sprite formats follow one rule, set by the map editor:

- **One shared v2 source per asset.** It is RGBDS that the game includes directly,
  written as one macro line per record (macros in `beisbolgb/src` produce today's
  bytes). Unity's exporters write it, new Unity importers read it, and the device
  editors read and write it. No file is generated from another file, so nothing can go
  stale.
- **Simple enough to read a line at a time.** Fixed field order, names in trailing
  comments, symbols kept as text. A line an editor doesn't recognize is kept and makes
  its part of the asset read-only.
- **Byte-identical round trips.** v1 and v2 assemble the same; load/save and Unity
  import/export reproduce v2 exactly.
- **No silent overwrites.** A revision line raised by every save lets each side refuse
  to overwrite a newer file.

Other assets get native compact documents only where the device needs them (indexed
pixel planes). Each asset has one declared source of truth recorded in the project,
never two representations that regenerate each other. Keep editable sources, preview
intermediates and generated outputs separate.

## Pixel, palette and font tools

`PIXEL.MOD` needs a zoomed pixel grid, full-image preview, pencil/eraser, fill,
line/rectangle, selection/copy/paste, flip/rotate, tile picker and undo. Support
multi-tile images and shared tilesets, not just individual 8×8 tiles. Fonts and small UI
graphics use the same editor with a glyph grid and game charmap labels.

Maintain palette indices explicitly. The current converter groups indexed PNG colors
into fours, reverses shade bits, reuses tiles, treats map/font/simulation graphics
specially, and shares tiles by folder. Match these rules through named import/export
profiles before offering alternative quantization. Preserve tile numbers for maps, fonts
and effects that refer to fixed indices. A tile deduplication or reorder operation must
update dependent maps/stamps/animations or be rejected.

Provide DMG shade preview and CGB color/attribute preview, including transparency, flips
and sprite priority where applicable. Game-specific palette storage may omit implicit
colors; use adapters instead of assuming every table stores four full RGB values. On
DMG, edit RGB channel values numerically and show labeled swatches/shades; color work
should not require owning a CGB.

The image importer must cover all PNG modes used by the reference and GIF frame
compositing/disposal. Use PSRAM-backed codec state in host converters where needed. CGB
does not provide a contiguous spare 32 KiB WRAM buffer for DEFLATE: do not assume a
general PNG decoder can fit its history there, especially on DMG. Port a bounded codec
and test the actual files before promising arbitrary image support. Export can start
with simple valid PNG encoding; JPEG/video and general photo editing are outside the
reference requirement.

## Animation

`ANIM.MOD` starts with metasprites ([ANIMATION.md](ANIMATION.md)): `.gbms` v2 holds full
poses and its macros compute the runtime's deltas. Later it covers:

- **Avatars and stamp animations:** directional poses and `.gbavatar`/ `.gbstamp`
  references matching the runtime.
- **Background tile animations:** linear, scroll, sine and texture types, four active at
  once; tile, type, speed and data fields with validation. Playing a GIF doesn't replace
  editing these tables.
- **Image animations:** batting/pitching frames with onion skin, a shared tile budget,
  all eight handedness/user/opponent variants, portrait linkage and the `_2x` expansion
  the exporters do.

Take timing from the game's consumers, not from GIF delays or Unity's preview rate.
Report sprite count and per-line pressure with the frame and line.

## Maps, stamps, areas and events

The map editor grows out of MAPVIEW ([MAP_EDITOR.md](MAP_EDITOR.md)): chunked maps with
explicit links, tile and stamp fills, collision and interaction types, doors, text,
script/item/team references, areas, and placed avatars and metasprites (edited in
`ANIM.MOD`). Cross-map doors need a project reference catalog even when the destination
map isn't loaded.

The built game stays the authority for scripts, transitions and game state. Event fields
set existing runtime values; logic is written in FatPak's assembly/C editor. No
scripting VM is needed to recreate this game.

## Music and sound effects

Status: tabled (2026-12-04). Audio is made in third-party tools and played by
third-party code: music in a tracker with GBT Player in the game, effects in FX Hammer.
FatPak doesn't need its own tracker or effect editor.

Both use the workflow SFX already has: open the tool ROM (`hammered.gb` for effects; a
Game Boy tracker such as LSDj for music), edit, save, then convert its save file into
the game's format. On the device, the game launcher already does the SRAM half: it loads
the tool's `.srm` battery-save file into cart RAM at launch and backs it up to the card
on return. What's missing is the conversion, `MUSIC.MOD`/`SFX.MOD`:

- **SFX:** FX Hammer `.sav` (plus the `.txt` names) to the game's macros, as
  `fxhammer.py` does now: zero-tick entries chained within a row and a positive duration
  on the last, channel-disable/mute transitions, priorities. Its panning TODO stays a
  documented gap.
- **Music:** a tracker save to a format the game's player reads. Today that's MOD
  through `mod2gbt` to GBT Player; switching to a Game Boy tracker means choosing its
  save format and either converting it to GBT data or changing the game's player. Decide
  when this is picked up.

Open later: running the converter on the tool's `.sav` after return (by hand from the
browser, or automatically as a project build step), checking the launcher's save round
trip with FX Hammer and the chosen tracker on hardware, and whether an audition of music
plus SFX together is needed for channel stealing and priorities.

## Game data, dialogue and localization

Use reusable record/table UI widgets with beisbolgb-specific schemas. A universal
spreadsheet alone would miss `teams.csv`'s mixed record rows and the transposed
learned/taught-move matrices. The forms need:

- Player IDs, names, stats, type/version flags, portrait/sprite references,
  descriptions, learnsets and taught-move compatibility.
- Moves/items with enumerated categories, numerical bounds, descriptions and referenced
  effects; teams/coaches with lineup, positions, handedness, innings, money,
  restrictions, flags and rewards.
- Translation labels/comments and language columns, fallback behavior, escaped controls,
  placeholders and text-box preview using the game's font/charmap.

Keep CSV quoting, embedded newlines and UTF-8 intact. Keep IDs stable on record
reorder/rename and validate references across tables and maps. Define intentional ID
migration rather than silently changing a save game's meaning. Japanese and accented
text need glyph selection/input and actual font coverage, not only a language-column
selector. Buttons must suffice; keyboards/mice improve speed when available but are not
mandatory dependencies.

`DATA.MOD`/`TEXT.MOD` reproduce the current packing, bitfields, string terminators,
language selectors, C headers and constant definitions. Text wrapping must use the
game's current contract and placeholder widths; more sophisticated wrapping can be a
later format/profile revision. Keep C-string byte encoding explicit so the compiler's
literal rules do not conflict with game charmap substitutions.

## SGB borders

Make border mode part of `PIXEL.MOD`, with a separate export profile. The current
`sgb_border.py` expects 256×256 source images, up to 256 unique tiles and four 16-color
palettes, with a reserved transparent color/tile. Preserve its layout, palette
allocation and emitted data conventions first. The workspace needs 4bpp indexed pixels,
palette-per-tile assignment, deduplication and visible overflow diagnostics; ordinary
2bpp Game Boy tile editing is insufficient.

Allow pan/zoom and a marked Game Boy viewport on DMG/CGB. Previewing the actual border
on an SGB is a later hardware test via a generated preview ROM or the built game.
Editing a border on a Game Boy does not require compiling SNES code; the existing
game-side SGB transfer logic remains responsible for displaying it.

## Project builds and packing

The project hub needs an asset dependency graph alongside code units. Each job declares
inputs, conversion profile/version, outputs and symbolic dependencies. Use declarative
registered jobs rather than requiring Python, Unity, a desktop C compiler or arbitrary
shell scripts on the Game Boy. Extend project syntax with the compiler/assembler work
after those interfaces settle.

```text
PNG/GIF/native art -> graphics conversion -----+
map/stamp/avatar/metasprite docs -> world ------+-> packs + RGBDS wrappers --+
tracker save -> GBT ----------------------------+                           |
FX Hammer SAV + names -> game SFX --------------+                           |
CSV + charmap -> tables/strings/headers ------------------------------------+
constants.asm -> C header -> C compiler ------------------------------------+
handwritten assembly ------------------------------------------------------+-> ASM -> LINK -> ROM -> RUN
```

Preserve Makefile unit order, prelude, selected DEMO/HOME/AWAY configuration, language
defines and header/fix options. Current `project.gbp` selects DEMO/EN; do not treat that
as the only long-term build configuration. Keep directly read graphics with their
scene's banking assumptions. Preserve the existing player packing policy initially
(`roledex.py` groups 27 players per image group), and diagnose actual bank overflow
rather than assuming the count always fits.

`PACK.MOD` should reproduce compact literal-data runs and graphics packs while leaving
labels, `BANK(label)`, pointers and other relocation-dependent expressions in assembly.
It must not become a second assembler. Regenerate include indexes, image constants, map
directory and cross-reference tables in dependency order. Write changed outputs only,
keep generated outputs distinguishable from sources, and validate multi-file output sets
before making them current.

Cache identity includes source/dependency content or verified metadata, converter
version, profile, configuration and language. Report stale/missing outputs and allow a
full rebuild. Do not infer correctness from timestamp alone. Preserve the last
successful ROM on a failure. Build progress should identify asset, stage and error
location; logs and bank/RAM reports remain inspectable in FatPak.

Project creation also needs folder/file creation, duplicate/rename with reference
updates, import/export, backups and recovery. Reuse the browser/text editor and extend
their missing workflows instead of building a separate filesystem UI in every tool.
Final RUN must commit pending edits before building and use the existing
game-save/return path. Testing must not overwrite a development save without an explicit
choice of test save slot.

## Delivery order and proof of completion

1. **Inventory and golden outputs.** Freeze a reference revision, configuration and
   desktop tool versions; record every source/output edge, symbols, ordering and
   checksums. Audit Unity exports and runtime decoders together. Import all reference
   assets, not only those presently selected by DEMO.
2. **Prove the editor loop.** The map editor's first milestones: a v2 format, Unity both
   ways, the streaming write calls, and an edit saved, imported into Unity and built
   into the game. Every later editor reuses that path.
3. **Regenerate assets on device.** Implement converters incrementally: tables/
   text/constants, graphics and player packs, music/SFX, world formats and SGB borders.
   Each converter uses shared host/device core tests. Rebuild the reference with
   generated assets deleted from a disposable project copy.
4. **Close visual authoring.** Ship map, metasprite and pixel/palette/font editing on
   shared v2 or compact formats. Verify saves survive reopening and a trip through
   Unity.
5. **Close audio/data authoring.** Audio converters from the third-party tools' saves,
   then schema forms and translation previews. Create a song/effect/
   player/move/team/text entry from scratch and integrate each into the game.
6. **Build the whole game.** Integrate compiler, assembler/linker, dependency jobs,
   configuration selection and test saves. Edit `announcer.c`, regenerate its assembly
   on device and test it; checked-in `_announcer.asm` cannot stand in for this
   milestone. Build/run the reference entirely on hardware.

For format-compatible exports, compare generated binary payloads and resolved ROM
sections against the frozen desktop pipeline. Assembly text may differ in whitespace or
compactness. If an improved packer changes layout, separately prove equivalent decoded
assets and correct relocated references; never waive a byte difference without
explanation. Round-trip tests must compare editable fields, including retained unknown
data, rather than just successful parsing.

The final demonstration starts from editable sources and removes generated outputs in a
disposable project. On the Game Boy, alter a portrait/palette, a batting animation, a
map collision/door, a music pattern, a sound effect, a team record, a translated string,
an SGB border and C code. Regenerate, build, run, inspect each change and return to
continue editing. Test large maps/pattern sets through workspace paging and repeated
power-cycle recovery. Record DMG/CGB timings, peak workspace/WRAM use and remaining
restrictions.

This completes the reference workflow when no required asset edit or generation step
needs the PC. General image manipulation, other music engines, arbitrary Unity projects,
version-control hosting and a universal visual scripting system can follow without
blocking that goal.
