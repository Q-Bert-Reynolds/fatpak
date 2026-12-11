# Map editor plan

Status: milestones 1, 3 and 4 done (2026-12-11): the v2 format, the document and its
save; see [Progress](#progress). Milestone 2 (Unity) is separate. MAPVIEW becomes a map editor for
building Beisbol maps on a Game Boy with the joypad alone, using the existing
tiles and stamps. Unity stays: most of the game is still made there, so maps
must move freely between Unity and the device. Drawing tiles and writing game
scripts are separate tasks.

It follows the [module controls](MODULES.md#controls) and runs on DMG, GBC and
SGB. 160×144 is the baseline screen.

## What exists

**The viewer** ([mapview.c](../modules/mapview.c), [mapview.h](../modules/mapview.h),
`ViewMap` in [viewer.c](../src/browser/viewer.c)). It writes a wrapper. The host
builds that wrapper with `ASM.MOD`/`LINK.MOD` (`ASM_LOOSE`: unknown names become 0)
and caches the image at `/GBCSYS/CACHE/<path>.cache`. The cache key is the map's
directory entry plus the tileset path; a changed `map_stamps.gbstamp` needs
FILE > REBUILD. The viewer draws each 32×32 chunk's background objects into
PSRAM the same way `DrawMapChunk` does (2 KiB per chunk, 100 kept slots in
`$0248-$03FF`) and scrolls across chunk links. It moves 1 px a frame, 4 with B.
It doesn't draw sprites. Start returns `VIEW_MENU` and the host draws the menu.
Select is already kept free for map tools.

**The binary format** (`beisbolgb/src/map_loader.inc`). The map header points
to palettes, text, doors, chunks, script addresses, items, areas, tile
animations, the tileset and the sprite tileset. Each chunk has a default tile,
palette and area, then four neighbour indices, then a background object list
and a sprite object list, each ending in 0. An object's low nibble is its type:
none/none-fill (collision only), tile, tile fill, stamp, stamp fill, avatar or
metasprite. Its high nibble is its collision: none, solid, water, door, text,
ledge, grass, script, team or item. Door, text, ledge and script objects carry
one extra byte. Fills use exclusive right and bottom bounds. Chunk links are
explicit, and an unconnected side links back to its own chunk. Stamps
(`map_stamps.gbstamp`) are a width, a height, the tiles, and either one palette
or one per cell.

**The source Unity writes today** (`GBMapUtils.cs` in `gbmapeditor`) is one
`DB` per field, with comments and `IF ... WARN "... expected N bytes"` size
checks for every chunk, list and map:

| Map | Source | Binary | Chunks | Objects |
| --- | ---: | ---: | ---: | ---: |
| Overworld | 245 KB | 7,018 B | 75 | 934 |
| Mountains | 122 KB | 3,728 B | 31 | 505 |
| VeteranPark | 64 KB | 1,681 B | 20 | 191 |
| Houses | 29 KB | 998 B | 12 | 88 |
| Businesses | 9 KB | 341 B | 2 | 29 |

Object names exist only in comments (`;Trash, 6 bytes`). Door destinations use
constants from *other* maps (`MAP_OVERWORLD_CHUNK_BILLETTOWNNE`). Scripts, items
and areas use game symbols (`BANK(RivalHouseSign)`, `NUM_PIDGE`).

## Decisions

1. **A new map source format, v2: one macro line per record.** It is still
   RGBDS, so Beisbol includes it directly (rgbasm on the PC, `ASM.MOD` on the
   device). Each record is a macro call with its fields in a fixed order, so a
   line-by-line reader is all the editor and Unity need. The macros go in a new
   file, `beisbolgb/src/map_format.inc`, next to `map_loader.inc`, and produce
   exactly today's bytes. That file is the format's definition; the editor and
   Unity follow it.
2. **Unity and the device read and write the same v2 file.** Unity's exporter
   writes v2, and a new Unity importer rebuilds the scene from it. Both keep
   the file's object order, names and symbols. No file is derived from another,
   so there's nothing to keep in sync.
3. **Records are edited in a compact form, not as text.** The editor parses v2
   into game-layout records in PSRAM (about the binary's size: under 8 KB
   today). Beside them it keeps a string table of names and the symbolic text
   of every field that isn't a plain number. Saving writes the whole file again.
   A line the editor doesn't recognize is kept as text at its place, and the
   editor makes the chunk it is in read-only.
4. **Byte-identical round trip is the test.** Load then save of an unedited v2
   file reproduces it byte for byte, in the editor (tested on the PC with
   `HOST_TEST`) and in Unity (import then export). The v1 to v2 converter is
   checked by assembling both versions and comparing the bytes.
5. **Render from the records.** They have the game's layout, so the viewer's
   chunk drawer works on them nearly as it is. Stamps are parsed the same way,
   and the tileset path already comes from the map label. This takes the
   assembler out of opening and editing a map, along with the cache, the
   loose-link zeros, the stale-stamp problem and the large-file limitation.
   v1 maps keep the current cache view, read-only.
6. **Saving streams through new ABI calls.** Add calls that mirror
   `FileViewOpen`/`ModRead`: open a temp file next to the map, append to it a
   buffer at a time, then commit (rename, keeping a `.bak`) or abandon. The host
   does the FatFs work, so the module never calls FatFs itself, and no
   whole-file staging is needed. A failed save leaves the document dirty and
   the records intact. Check that the writes' page use doesn't clash with
   module page borrowing ([MODULES.md](MODULES.md)).
7. **The host keeps drawing the Start menu.** Add a map-editor mode to the
   `VIEW_MENU` path, so menus stay the same everywhere and the menu code stays
   out of the module's page.
8. **Keep the `MAPVIEW` name and entry point.** The module ID, the `.gbmap`
   association and `MapContext` grow, and the module ABI can change freely
   (nothing is released).
9. **Metasprites are edited in their own editor.** Metasprites are used outside
   maps too, so clips belong to [`ANIM.MOD`](ANIMATION.md). The map editor
   places them by label, draws them with a decoder shared with `ANIM.MOD`
   (`modules/lib`), and can ask the host to open a clip in `ANIM.MOD`. The host
   runs `ANIM.MOD`, then runs this module again with `MAP_RESUME`, so the map's
   edit state must survive in `MapContext` and PSRAM. Avatars work the same way
   once `ANIM.MOD` handles `.gbavatar`.

## The v2 format

A sketch; the macro names and argument orders get settled while writing the
converter.

```text
INCLUDE "map_format.inc"
  MAP_BEGIN Houses, HousesTiles, WorldSpritesTiles

  BG_PALETTE 31,31,31, 30,28,19, 18,7,9
  SPRITE_PALETTE 30,25,25, 26,18,13, 0,0,0
  TEXT ITS_JUST_A_BUNCH_OF_TRASH, "It's just a bunch\nof trash."
  DOOR StairsDown, MAP_HOUSES, MAP_HOUSES_CHUNK_PLAYERS_HOUSE, 12, 4, 128
  SCRIPT RivalHouseSign
  ITEM POTION_ITEM, 0, %00000001
  AREA BilletTown           ; then ENCOUNTER lines
  TILE_ANIM_SINE 60, 1, 0, 1, 0

  CHUNK PlayersRoom, 252, 1, 0, PLAYERS_ROOM, RIVALS_HOUSE, PLAYERS_HOUSE, PLAYERS_ROOM
  NONE_FILL  SOLID, 8, 11, 10, 12
  TILE_FILL  SOLID, 12, 11, 22, 12, 196, 5
  STAMP_FILL NONE, 8, 12, 24, 24, GBStampFloor        ;Floor
  STAMP      TEXT, 22, 22, GBStampTrashCan, ITS_JUST_A_BUNCH_OF_TRASH ;Trash
  STAMP      DOOR, 22, 11, GBStampStairsDown, StairsDown ;StairsDown
  SPRITES
  AVATAR     ...
  CHUNK_END

  MAP_END
```

- Comment after a record = the object's name (Unity's GameObject name).
- Tables come before the chunks, because the assembler allows no forward
  references to constants. `TEXT`, `DOOR`, `CHUNK` and the rest number
  themselves and define their constants (`MAP_HOUSES_TEXT_...`,
  `MAP_HOUSES_CHUNK_PLAYERS_ROOM`).
- `CHUNK` also defines an index-numbered label (`MapHousesChunk{d:n}`), so
  `MAP_END` builds the chunk pointer table with `FOR`. This avoids a 75-name
  argument list, which is over the assembler's 256 bytes of macro arguments.
- The format needs no size checks: the macros make the sizes right.
- Overworld is about 1,100 lines and ~60 KB in v2 (estimate), against 245 KB in v1.
- Device limits to check against: 9 macro arguments before `SHIFT`, names up to
  79 characters, and nesting 10 deep. Also measure Overworld's build time on the
  device with ~1,000 macro calls.

## Unity

- **Exporter:** writes v2 instead of v1 (this replaces most of `GBMapUtils.cs`'s
  per-field output).
- **Importer:** reads v2 into the scene, keeping object order and names, and
  keeping symbolic fields as text. Unity's Y-flip stays inside Unity.
- **No overwriting by accident:** a `MAP_REVISION n` line is raised by every
  save, from either side. Unity remembers the revision it exported. It refuses
  to export over a newer file until it is imported again (or the user forces
  it). The device does the same check against the file's directory entry.
- **Converter:** a one-time v1 to v2 converter, as a Python script in
  `beisbolgb` or simply a re-export from Unity. All five maps move over once,
  with their binaries checked as unchanged.

## Model and memory

- Coordinates are in tiles from the chunk's top left, X right and Y down. The
  cursor, the camera and the current chunk are tracked separately. Crossing a
  chunk edge follows its link. At an edge that links to its own chunk, the
  cursor stops instead of wrapping.
- Chunk, table and object order stay stable; new entries go at the end.
  Deleting something still referenced needs a reassignment or is refused.
  Never renumber silently.
- Module BSS is cleared on every run, so edit state (document generation,
  cursor, camera, selection, tool, dirty flag, undo position, pending host
  request) lives in `MapContext` and PSRAM.
- PSRAM: the viewer's `$0200-$03FF` holds the records, strings, undo, clipboard
  and render cache. Using fewer render slots pays for the rest (100 slots is
  more than the 75 chunks of the largest map). Saving streams, so it needs no
  space in the `$0400`+ region the large-file add buffer and assembler use.
- Undo is command-based (before/after records). One placement, move, property
  change or compound operation is one undo step. A saved-revision mark drives
  the dirty marker. When undo space is full, say so before the edit; never
  truncate.
- Capacity: chunk indices are bytes. Support 128 chunks and 255 objects per
  chunk list at first.

## Controls

### Canvas

| Input | Action |
| --- | --- |
| D-pad | Moves the tile cursor (shared repeat timing); the camera follows. |
| B held + D-pad | Runs: 2 tiles (Beisbol's step) per repeat, as the viewer runs. |
| A | Picks the object under the cursor; pressing again cycles through overlapping objects in draw order. |
| Select | Opens the tool panel. |
| Start / Escape | Opens the menu. |
| B tapped | Cancels a pending selection or placement. Never leaves the editor. |

Releasing B after running must not count as a tap. Selecting something never
changes the map.

### Tool panel (Select)

The map's equivalent of the OSK. It shows the tool, a preview of the tile,
stamp or object, its palette and collision, and a one-line hint, on pages that
fit 160×144. There are two visible focuses:

- **Panel:** the D-pad moves between controls and A chooses one. *Place* moves
  focus to the canvas and keeps the tool. B goes back a page or closes the
  panel; Select closes it.
- **Canvas with a tool:** the D-pad moves the preview and A applies the tool.
  Rectangles take two A presses, one per corner. B cancels a pending operation,
  or returns to the panel if nothing is pending. A preview that isn't applied
  never becomes an edit, including when the tool changes or Start is pressed.

| Tool | Does |
| --- | --- |
| Select | Picks objects or a rectangle; shows properties and draw order. |
| Tile | Places a tile, or a rectangle fill, in a palette. |
| Stamp | Places a stamp from previews, or repeats it over a rectangle (partial repeats shown as the loader draws them). |
| Pick | Takes the tile and palette under the cursor, or the stamp object there. |
| Move | Moves or duplicates the selection to a new origin. |
| Delete | Removes the selection. |
| Collision | Places collision-only regions or changes an object's collision. |
| Chunk | Picks or adds a chunk; sets its default tile, palette and area and its links. |

Rectangle fills come before flood fill: they match the format and keep the
object order predictable. Painting adds objects at the end of the list.
Removing part of a fill needs a split operation later; it must never flatten or
delete the whole fill. Operations stay within one chunk at first, with the
chunk's boundary shown.

### Start menu (host-drawn)

| Menu | Entries |
| --- | --- |
| FILE | New, Save, Save As, Revert, Info |
| EDIT | Undo, Redo, Cut, Copy, Paste, Delete, Properties, Draw order |
| SETTINGS | Full screen, Resolution (SGB), Grid, Chunk edges, Collision overlay, Sprites |
| HELP | Controls, the current tool, validation messages |
| CLOSE | Back to the browser; Save / Discard / Cancel when the map has unsaved edits |

Menu items that can't run are greyed out with a reason. The header shows the
file name and a dirty marker. The footer keeps the clock and shows the chunk,
cursor X/Y and a short hint. All text goes through `strings.csv`.

## Display

The scrolling renderer and the DMG/GBC/SGB backends stay. Redraw only the
changed cells. DMG and SGB at 160×144 have no spare tiles, so a panel may
replace the map and redraw it on return. In SGB fullscreen, all drawing goes
through `ModBackground`'s SNES commands. The cursor, selection and collision
overlays must never change saved tiles. Prototype one cursor/outline style on
every display mode before building the tools around it.

## Progress

**2026-12-11: milestones 1, 3 and 4.**

- **Format.** `beisbolgb/src/map_format.inc` and `beisbolgb/convert_maps.py` (v1 to v2,
  strict: it refuses what it doesn't recognise). All five maps converted; `make rom`
  is byte-identical, and so is ASM.MOD's code (`build/asm_host`). Overworld went from
  245 KB to 68 KB (1,296 lines). Where it differs from the sketch above:
  - Records stay in the binary's order (header, palettes, texts, doors, chunks,
    scripts, items, areas, tile animations), not tables first. Byte identity needs
    that order, and forward references work anyway: rgbasm and ASM.MOD both resolve
    constants defined later in `DB`. Counts the macros can't know yet (an area's
    encounters, the tile animations) are such forward constants.
  - `NONE` and `NONE_FILL` are `COLLISION` and `COLLISION_FILL`: the game defines
    `NONE`. `MAP_REVISION n` follows `MAP_BEGIN` and emits no bytes.
  - `CHUNK` links are the chunks' names (`CHUNK A, tile, pal, area, N, E, S, W`).
- **Model.** MAPLOAD.MOD reads a v2 map into a line table: one 32-byte record per
  line (macro, up to 12 16-bit fields, a mask of which are strings, the comment),
  with strings kept once in a string table. Lines it doesn't understand are kept
  verbatim and make their chunk read only (the whole map outside chunks).
  MAPIMG.MOD builds the image from the records: what ASM.MOD would build
  (`ASM_LOOSE`, names the map doesn't define are 0), so MAPVIEW.MOD draws it like a
  v1 map's cache. The PSRAM layout is in `modules/lib/mapdoc.h`: 52 drawn-chunk
  slots (was 100) pay for the lines (2,048) and strings (32 KiB).
  `tests/test_map_doc.py` runs all three modules natively: round trips, the image
  against ASM.MOD's, malformed input.
- **Save.** MAPSAVE.MOD writes `<name>.tmp`, removes `<name>.bak`, renames the map to
  `.bak` and the `.tmp` to the map; any failure removes the `.tmp` and leaves the
  map. It reuses `ModStream` (ABI 22) with rename and unlink, so no new ABI was
  needed. SAVE refuses when the map's directory entry changed since it was read or
  saved. SAVE AS saves under a new name, and from then on the map is that file.
  REVERT reads the file again. Every save raises `MAP_REVISION`. A v1 map can't be
  saved. Tests cover failed opens, writes and renames, short writes (a full card),
  and on the device (Gearboy, a FAT32 image: `MapEdit` in
  `tests/test_browser_menu.cpp`) save, save again, revert and SAVE AS.
- **Device timing.** A v2 map opens through MAPLOAD.MOD and MAPIMG.MOD (no
  assembler, no cache): the test map in 191 frames on CGB, saved in 28. Overworld's
  device build time is **not measured yet**: `FATPAK_ONLY=maptiming` (MapTiming in
  `tests/test_browser_menu.cpp`: v1 and v2 through ASM.MOD, v2 through MAPLOAD.MOD)
  is unfinished. Its first run didn't see Overworld shown within 400,000 frames, and
  it isn't known whether its folder navigation or the device is at fault.
- **Modules.** MAPVIEW.MOD runs the others through the host (`MAP_RUN` and
  `MapContext.run`; `ViewMap` and `ViewerPath` in `src/browser/viewer.c`). MAPVIEW
  has 8 bytes left, so the editor shell (milestone 5) has to live in its own module.

## Milestones

1. **Format.** `map_format.inc` and the v1 to v2 converter. All five maps
   assemble to the same bytes with rgbasm and with `ASM.MOD` on the device, and
   Beisbol plays the same. Measure the device build time.
2. **Unity both ways.** v2 exporter and importer, plus the revision check.
   Import then export is byte-identical for all five maps.
3. **Model.** The editor's parser and emitter and the PSRAM layout, tested on
   the PC with `HOST_TEST` (byte-identical round trip, malformed lines). Then
   render v2 maps from the records on the device, compared with the cache
   renderer.
4. **Save.** The streaming write ABI (temp file, commit with `.bak`, abandon),
   Save As and Revert. Test failed and short writes and a full card.
5. **Editor shell.** Cursor, A-pick and cycling, B run, tool panel, editor menu,
   and resume after the menu and help. Bars, full screen and all display modes
   keep working.
6. **First real edits.** Tile and stamp placement and fills, move, duplicate,
   delete, draw order, undo/redo. Done when a map is edited with the joypad,
   saved, imported into Unity, exported again unchanged, and built into
   Beisbol.
7. **New spaces.** New map from a template (one chunk linked to itself), chunk
   creation and links (offering to fix the reverse link, but allowing one-way
   links), collision editing, and doors and text with symbolic references. Done
   when a new connected room is made on the device and walked into in Beisbol.
8. **Sprites.** Draw placed avatars and metasprites (the Sprites setting),
   place them from their libraries, edit their placement fields (direction,
   behaviour, frame), and open a clip in `ANIM.MOD` and come back
   ([ANIMATION.md](ANIMATION.md) milestone 5).
9. **The rest.** Visible text as stamps (the game's charmap), palette, area and
   background tile animation editors, multi-chunk selection, splitting fills,
   stamp library editing (saved to its own file), and zoom.

## Verification

- Byte-identical round trips: v1 and v2 assemble the same; the editor's
  load/save and Unity's import/export reproduce v2. Malformed input: truncated
  chunks, unknown macros, bad argument counts, missing names.
- Edited output assembles in the real Beisbol build, and the game's collision,
  door arrivals, text, sprites and draw order match what the editor shows.
- Device: joypad-only selection, overlap cycling, place/cancel, releasing B
  after running, panel and menu focus, undo/redo, the unsaved-edits prompt on
  close, and resume after the menu and help.
- Extend [test_sgb_map.cpp](../tests/test_sgb_map.cpp) and the SGB replay tests
  for edits and resume. Add DMG/GBC checks that the map's tiles and palettes
  come back after the panel closes.

## Open questions

- Should stamps move to a v2 macro format too? They're already easy to parse,
  so only if stamp editing on the device or in Unity needs it. (`.gbms` does
  move to v2: [ANIMATION.md](ANIMATION.md).)
