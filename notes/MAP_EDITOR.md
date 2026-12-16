# Map editor

Status: milestones 1, 3 and 4 done (2026-12-11); 2 (Unity imports a .gbmap and saves the v2 format)
done 2026-12-15; 5 and 6 built and tested on the PC and in Gearboy (DMG, CGB, SGB fullscreen;
2026-12-15), not yet on hardware or round-tripped through Unity; 7 under way (collision done); see
[Progress](#progress). MAPVIEW becomes a map
editor for building Beisbol maps on a Game Boy with the joypad alone, using the existing
tiles and stamps. Unity stays: most of the game is still made there, so maps must move
freely between Unity and the device. Drawing tiles and writing game scripts are separate
tasks.

It follows the [module controls](MODULES.md#controls) and runs on DMG, GBC and SGB.
160×144 is the baseline screen.

## What exists

**The v1 viewer path** ([mapview.c](../modules/mapview.c),
[mapview.h](../modules/mapview.h), `ViewMap` in [viewer.c](../src/browser/viewer.c)).
MAPLOAD writes a wrapper. The host builds that wrapper with `ASM.MOD`/`LINK.MOD`
(`ASM_LOOSE`: unknown names become 0) and caches the image at
`/GBCSYS/CACHE/<path>.cache`. The cache key is the map's directory entry plus the
tileset path; a changed `map_stamps.gbstamp` needs FILE > REBUILD. The viewer draws each
32×32 chunk's background objects into PSRAM the same way `DrawMapChunk` does (2 KiB per
chunk, 52 kept slots plus nine scratch slots from `$0248`) and scrolls across chunk
links. It moves 1 px a frame, 4 with B. It doesn't draw sprites. Start returns
`VIEW_MENU` and the host draws the menu. Select is already kept free for map tools.

**The binary format** (`beisbolgb/src/map_loader.inc`). The map header points to
palettes, text, doors, chunks, script addresses, items, areas, tile animations, the
tileset and the sprite tileset. Each chunk has a default tile, palette and area, then
four neighbour indices, then a background object list and a sprite object list, each
ending in 0. An object's low nibble is its type: none/none-fill (collision only), tile,
tile fill, stamp, stamp fill, avatar or metasprite. Its high nibble is its collision:
none, solid, water, door, text, ledge, grass, script, team or item. Background door,
text, ledge and script objects carry one extra byte; sprite objects carry it for
collision types WATER and above. Background coordinates are tiles; sprite-list
coordinates are pixels. Fills use exclusive right and bottom bounds. Chunk links are
explicit, and an unconnected side links back to its own chunk. Stamps
(`map_stamps.gbstamp`) are a width, a height, the tiles, and either one palette or one
per cell.

**The v1 source Unity exports** (`GBMapUtils.cs` in `gbmapeditor`) is one `DB` per
field, with comments and `IF ... WARN "... expected N bytes"` size checks for every
chunk, list and map:

| Map | Source | Binary | Chunks | Objects |
| --- | ---: | ---: | ---: | ---: |
| Overworld | 245 KB | 7,018 B | 75 | 934 |
| Mountains | 122 KB | 3,728 B | 31 | 505 |
| VeteranPark | 64 KB | 1,681 B | 20 | 191 |
| Houses | 29 KB | 998 B | 12 | 88 |
| Businesses | 9 KB | 341 B | 2 | 29 |

Object names exist only in comments (`;Trash, 6 bytes`). Door destinations use constants
from *other* maps (`MAP_OVERWORLD_CHUNK_BILLETTOWNNE`). Scripts, items and areas use
game symbols (`BANK(RivalHouseSign)`, `NUM_PIDGE`).

## Design

The device and Unity will share one v2 macro source per map. RGBDS and ASM.MOD assemble
that source to the existing runtime format; object names stay in trailing comments and
symbolic fields stay as text. Unity import/export is still pending.

The current document is a line table, not the runtime binary: one 32-byte record per
source line, plus interned strings. MAPIMG generates a separate runtime image for
MAPVIEW to draw. Unknown lines are kept verbatim and make their chunk read-only (or the
map, outside a chunk). Canonical records round-trip except for the saved revision;
arbitrary record whitespace is normalized.

The host retains the menu and runs companion modules sequentially. Context and PSRAM
survive returns; BSS does not. Save streams through `ModStream` (ABI 22), using a temp
file and backup. v1 maps remain read-only cache views.

Planned placement tools keep the MAPVIEW association. Metasprite editing belongs in the
proposed [ANIM.MOD](ANIMATION.md), with a host handoff and map resume rather than nested
module calls. Avatars can follow the same pattern.

## The v2 format

The definition is `beisbolgb/src/map_format.inc`. Records follow binary order: header
and palettes, texts, doors, chunks, scripts, items, areas, tile animations. An
abbreviated example (supply the palette records in a real map):

```text
INCLUDE "src/map_format.inc"
  MAP_BEGIN Houses, _HousesTiles, _WorldSpritesTiles
  MAP_REVISION 1
  ; eight BG_PALETTE and eight SPRITE_PALETTE records
  TEXTS
  TEXT TRASH, "It's just a bunch\nof trash."
  DOORS
  DOOR MAP_HOUSES, MAP_HOUSES_CHUNK_PLAYERS_ROOM, 12, 4, 128 ;Stairs
  CHUNKS 1
  CHUNK PLAYERS_ROOM, 252, 1, 0, PLAYERS_ROOM, PLAYERS_ROOM, PLAYERS_ROOM, PLAYERS_ROOM
  COLLISION_FILL SOLID, 8, 11, 10, 12
  STAMP TEXT, 22, 22, GBStampTrashCan, MAP_HOUSES_TEXT_TRASH ;Trash
  SPRITES
  CHUNK_END
  SCRIPTS
  ITEMS
  AREAS 0
  TILE_ANIMS
  MAP_END
```

- Trailing comments name objects. Symbolic fields remain text in the document.
- `TEXT`, `CHUNK` and `AREA` define numbered constants. Door/script/item lists use
  positional indices; a door's trailing name is not an extra argument.
- Chunk links use chunk names. Later constants are allowed in data expressions by rgbasm
  and ASM.MOD; counts needed for assembly layout must be known.
- `COLLISION`/`COLLISION_FILL` avoid conflicting with the game's `NONE` constant.
- `MAP_REVISION` emits no bytes. Saves increment it.
- The assembler supports 79-character names and 16 frame levels; measure macro-heavy
  build time separately from the direct document/image path.

## Unity (planned)

- **Exporter:** writes v2 instead of v1 (this replaces most of `GBMapUtils.cs`'s
  per-field output).
- **Importer:** reads v2 into the scene, keeping object order and names, and keeping
  symbolic fields as text. Unity's Y-flip stays inside Unity.
- **No overwriting by accident:** a `MAP_REVISION n` line is raised by every save, from
  either side. Unity remembers the revision it exported. It refuses to export over a
  newer file until it is imported again (or the user forces it). The device does the
  same check against the file's directory entry.
- **Converter (implemented):** `beisbolgb/convert_maps.py` converts v1 maps to v2. All
  five maps have binary-comparison coverage; Unity integration remains separate.

## Editing model (planned)

- Coordinates are in tiles from the chunk's top left, X right and Y down. The cursor,
  the camera and the current chunk are tracked separately. Crossing a chunk edge follows
  its link. At an edge that links to its own chunk, the cursor stops instead of
  wrapping.
- Chunk, table and object order stay stable; new entries go at the end. Deleting
  something still referenced needs a reassignment or is refused. Never renumber
  silently.
- Module BSS is cleared on every run, so edit state (document generation, cursor,
  camera, selection, tool, dirty flag, undo position, pending host request) lives in
  `MapContext` and PSRAM.
- PSRAM: the viewer's `$0200-$03FF` holds the records, strings, undo, clipboard and
  render cache. The current line/string tables already use much of this region; undo and
  clipboard need measured allocations before editing is implemented. Saving streams, so
  it needs no space in the `$0400`+ region the large-file add buffer and assembler use.
- Undo is command-based (before/after records). One placement, move, property change or
  compound operation is one undo step. A saved-revision mark drives the dirty marker.
  When undo space is full, say so before the edit; never truncate.
- Capacity: chunk indices are bytes. Support 128 chunks and 255 objects per chunk list
  at first.

## Planned controls

### Canvas

| Input | Action |
| --- | --- |
| D-pad | Moves the tile cursor (shared repeat timing); the camera follows. |
| B held + D-pad | Runs: 2 tiles (Beisbol's step) per repeat, as the viewer runs. |
| A | Picks the object under the cursor; pressing again cycles through overlapping objects in draw order. |
| Select | Opens the tool panel. |
| Start / Escape | Opens the menu. |
| B tapped | Cancels a pending selection or placement. Never leaves the editor. |

Releasing B after running must not count as a tap. Selecting something never changes the
map.

### Tool panel (Select)

The map's equivalent of the OSK. It shows the tool, a preview of the tile, stamp or
object, its palette and collision, and a one-line hint, on pages that fit 160×144. There
are two visible focuses:

- **Panel:** the D-pad moves between controls and A chooses one. *Place* moves focus to
  the canvas and keeps the tool. B goes back a page or closes the panel; Select closes
  it.
- **Canvas with a tool:** the D-pad moves the preview and A applies the tool. Rectangles
  take two A presses, one per corner. B cancels a pending operation, or returns to the
  panel if nothing is pending. A preview that isn't applied never becomes an edit,
  including when the tool changes or Start is pressed.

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

Rectangle fills come before flood fill: they match the format and keep the object order
predictable. Painting adds objects at the end of the list. Removing part of a fill needs
a split operation later; it must never flatten or delete the whole fill. Operations stay
within one chunk at first, with the chunk's boundary shown.

### Start menu (host-drawn)

| Menu | Entries |
| --- | --- |
| FILE | New, Save, Save As, Revert, Info |
| EDIT | Undo, Redo, Cut, Copy, Paste, Delete, Properties, Draw order |
| SETTINGS | Full screen, Resolution (SGB), Grid, Chunk edges, Collision overlay, Sprites |
| HELP | Controls, the current tool, validation messages |
| CLOSE | Back to the browser; Save / Discard / Cancel when the map has unsaved edits |

Menu items that can't run are greyed out with a reason. The header shows the file name
and a dirty marker. The footer keeps the clock and shows the chunk, cursor X/Y and a
short hint. All text goes through `strings.csv`.

## Display

The scrolling renderer and the DMG/GBC/SGB backends stay. Redraw only the changed cells.
DMG and SGB at 160×144 have no spare tiles, so a panel may replace the map and redraw it
on return. In SGB fullscreen, all drawing goes through `ModBackground`'s SNES commands.
The cursor, selection and collision overlays must never change saved tiles. Prototype
one cursor/outline style on every display mode before building the tools around it.

## Progress

**2026-12-11: milestones 1, 3 and 4.**

- **Format.** `beisbolgb/src/map_format.inc` and `beisbolgb/convert_maps.py` (v1 to v2,
  strict: it refuses what it doesn't recognise). All five maps converted; `make rom` is
  byte-identical, and so is ASM.MOD's code (`build/asm_host`). Overworld went from 245
  KB to 68 KB (1,296 lines). Where it differs from the sketch above:
  - Records stay in the binary's order (header, palettes, texts, doors, chunks, scripts,
    items, areas, tile animations), not tables first. Byte identity needs that order,
    and forward references work anyway: rgbasm and ASM.MOD both resolve constants
    defined later in `DB`. Counts the macros can't know yet (an area's encounters, the
    tile animations) are such forward constants.
  - `NONE` and `NONE_FILL` are `COLLISION` and `COLLISION_FILL`: the game defines
    `NONE`. `MAP_REVISION n` follows `MAP_BEGIN` and emits no bytes.
  - `CHUNK` links are the chunks' names (`CHUNK A, tile, pal, area, N, E, S, W`).
- **Model.** MAPLOAD.MOD reads a v2 map into a line table: one 32-byte record per line
  (macro, up to 12 16-bit fields, a mask of which are strings, the comment), with
  strings kept once in a string table. Lines it doesn't understand are kept verbatim and
  make their chunk read only (the whole map outside chunks). MAPIMG.MOD builds the image
  from the records: what ASM.MOD would build (`ASM_LOOSE`, names the map doesn't define
  are 0), so MAPVIEW.MOD draws it like a v1 map's cache. The PSRAM layout is in
  `modules/lib/mapdoc.h`: 52 kept drawn-chunk slots and nine scratch slots pay for the
  lines (2,048) and strings (32 KiB). `tests/test_map_doc.py` runs all three modules
  natively: round trips, the image against ASM.MOD's, malformed input.
- **Save.** MAPSAVE.MOD writes `<name>.tmp`, removes `<name>.bak`, renames the map to
  `.bak` and the `.tmp` to the map; write failures abandon the temp file; an install
  failure attempts to rename `.bak` back. The rename sequence is not power-failure
  atomic. It reuses `ModStream` (ABI 22) with rename and unlink, so no new ABI was
  needed. SAVE refuses when the map's directory entry changed since it was read or
  saved. SAVE AS saves under a new name, and from then on the map is that file. REVERT
  reads the file again. Every save raises a numeric `MAP_REVISION` when present. A v1
  map can't be saved. Tests cover failed opens, writes and renames, short writes (a full
  card), and on the device (Gearboy, a FAT32 image: `MapEdit` in
  `tests/test_browser_menu.cpp`) save, save again, revert and SAVE AS.
- **Device timing.** A v2 map opens through MAPLOAD.MOD and MAPIMG.MOD (no assembler, no
  cache): the test map in 191 frames on CGB, saved in 28. Overworld's device build time
  is **not measured yet**: `FATPAK_ONLY=maptiming` (MapTiming in
  `tests/test_browser_menu.cpp`: v1 and v2 through ASM.MOD, v2 through MAPLOAD.MOD) is
  unfinished. Its first run didn't see Overworld shown within 400,000 frames, and it
  isn't known whether its folder navigation or the device is at fault.
- **Modules.** MAPVIEW.MOD runs the others through the host (`MAP_RUN` and
  `MapContext.run`; `ViewMap` and `ViewerPath` in `src/browser/viewer.c`). Opening,
  format detection and cache/wrapper work are in MAPLOAD; the editor shell still needs
  to fit alongside drawing or in a companion module.

**2026-12-15: milestones 5 and 6.**

- **Modules.** MAPVIEW.MOD is now only the renderer and canvas: a v1 map's cache, wrapper and
  build report and the tile loading moved to MAPLOAD.MOD, which every state but `MAP_RESUME` and
  `MAP_PARSED` goes to first. Two new modules: MAPEDIT.MOD (35: the edits and undo) and
  MAPTOOL.MOD (36: the tool panel and the unsaved-edits question). One module couldn't hold both:
  SDCC's code for them was 13 KB against a 7.4 KB page.
- **Canvas.** A cursor sprite; the d-pad moves it a tile (two with B held), and the view follows
  a tile a frame, keeping it two tiles from the edges. The view stops at a chunk side that links to
  the chunk itself, and so does the cursor. A with SELECT picks the object on top; A again cycles
  down through the ones under it. The selection's corners are four sprites. A B tap (not a B let
  go after running) drops a rectangle's first corner, then goes back to the panel from a tool, then
  drops the selection. The header shows `*` while there are unsaved edits; the footer has the
  chunk, the cursor's tile and the tool. SGB fullscreen still only scrolls. Picking is a "hit"
  mode of `DrawChunk`, so it walks objects exactly as they're drawn.
- **Panel** (Select). Row 1: tile, previous, next, tile rectangle | stamp, previous, next, stamp
  rectangle | palette. Row 2: select, pick, move, duplicate | delete, draw earlier, draw later |
  undo, redo. The tile button is the tile at twice its size, the stamp button its top-left 2x2
  tiles, the palette button its four colours (the panel's cells take that palette on GBC). Four new
  icons in `lib/tool_icons.png`: select, rectangle, move, delete.
- **Edits.** Each edit changes the document's line(s) and that chunk's bytes in the image together.
  The chunk is written again after the image's end, and its table entry is repointed; the image key
  now holds the chunk count (byte 14), since a moved chunk breaks "the table ends at the first
  chunk". When the image has no room, MAPIMG.MOD builds it again from the document. Undo steps
  (124, 128 bytes each, in the image's unused blocks 1-31) hold the op, chunk, index, the record and
  bytes before and after, and the selection either way. A full undo refuses the edit and says so;
  SAVE clears undo (dirty = there are undo steps). New objects go at the end of the background
  list, with collision NONE and no name; moves and copies keep the rest of the record (its name
  too). Objects that would cross the chunk's right or bottom side are refused. Read-only chunks
  aren't edited.
- **Menus.** The map's EDIT menu is UNDO, REDO, DELETE (BROWSER.MOD). Its action goes through
  ShowFileView as a state (`MAP_UNDO_STATE` on), so the host needed no new code for it. CLOSE,
  OPEN AS or INFO with edits asks SAVE / DISCARD EDITS / KEEP EDITING (MAPTOOL.MOD; SAVE goes
  through MAPSAVE.MOD and then leaves).
- **Tests.** `tests/test_map_doc.py`'s `editing()` covers each tool, delete, draw order, pick,
  undo/redo, read-only chunks and dirty. Each case checks the saved file and that the patched
  image equals one MAPIMG.MOD builds again from the document. `MapEdit` in
  `tests/test_browser_menu.cpp` (`FATPAK_ONLY=mapedit`, DMG and CGB) covers it on the device:
  the cursor, picking, EDIT > DELETE and UNDO, the panel, a tile placed and saved (the file
  checked), and CLOSE's question. `FATPAK_ONLY=map` (a v1 map) now checks the cursor and the view
  following it instead of pixel scrolling; `tests/run_sgb_map.sh` still passes.
- **Device-only bugs found by those runs.** (1) While MAPEDIT.MOD or MAPTOOL.MOD runs, the
  host's text takes the GB's $8800 tiles, so after an edit MAPVIEW loads its tiles again (a full
  `Show`; only SGB fullscreen just redraws the cells). (2) The canvas loop called `Follow`, whose
  column writes switch VBK, before `ModBackground`, which waits for the host's footer to finish
  going by HBlank DMA: the footer's glyphs landed in the map's tiles on CGB. `ModBackground` now
  comes first. (3) MAPLOAD.MOD found the tileset's path only on a map's first open, so REVERT
  showed no tiles; it reads it on every load now, and a map that can't be read fails there.
  (4) The editor's state in MapContext (18 bytes) overflowed the host's stack under
  ShowFileView; it now shares a v1 map's `build` (a union, after SAVE AS's name), and MAPLOAD.MOD
  sets it again after a build (MAP_BUILT).
- **Space.** The OS's page 7 had no room for two more names in `ViewerPath`, so MAPEDIT.MOD and
  MAPTOOL.MOD are run by their paths in strings.csv (`MAPEDIT_PATH`, `MAPTOOL_PATH`) from
  `MapModule` (page 15). On a v1 map EDIT's UNDO, REDO and DELETE do nothing (BROWSER.MOD has 16
  bytes left, not enough to tell the two apart).
- **Fixed on the way.** On the GB, MAPVIEW passed the SNES's map-offset bits to ModBackground
  too. Once the view crossed into a neighbouring chunk, the mode was 8 or more, which the host
  takes as an SGB palette command, and the scroll stopped updating.
- **Not done yet.** Moving objects to another chunk, collision editing (milestone 7), and a cheaper
  redraw after an edit on the GB (MAPVIEW draws the visible chunks and loads the tiles again).
  Milestone 6's last step: a map edited here, round-tripped through Unity and built into Beisbol.
- **Unity's layout.** Unity's export lines up an area's ENCOUNTER levels after the longest
  species (`NUM_PIDGE,    3` above `NUM_RAT_TAIL, 3`); MAPSAVE.MOD now pads them the same way
  (per run of ENCOUNTER lines), so Unity's Overworld.gbmap round-trips byte for byte.

**2026-12-15: milestone 7, collision.** The plan for the rest of 7: doors and text next (their
numbers chosen by name), then the Chunk tool (chunks added, links with the reverse link offered),
then new maps: opening an empty .gbmap writes the template (one chunk linked to itself).

- **Panel pages.** The panel's top row has two pages (MapContext.page): the drawing tools, and
  collision and draw order. The bottom row is the same on both: select, pick, move, duplicate |
  delete, undo, redo | collision overlay, page. Page 2's top row: the collision tool (its button
  the collision's letter), previous and next collision, Set (the selection given that collision)
  | previous and next number (the extra byte for door, text, ledge and script) | draw earlier and
  later. Two icons added: OVERLAY and PAGE.
- **Collision tool.** A rectangle tool: one cell writes `COLLISION`, more `COLLISION_FILL`, with the
  panel's collision and (where it has one) its number. Set changes the selection's collision,
  adding, changing or dropping its extra byte; both are one undo step like any edit.
- **Overlay.** With it on, MAPVIEW draws each object's collision as a letter over what it covers
  (`COLLISION_GLYPHS`: S solid, W water, D door, T text, L ledge, G grass, ! script, @ team,
  I item), from the project's `img/ui_font.tiles` (tiles 0-127, ASCII in Beisbol's font too).
  Collision-only objects are visible only this way. The sprite list's collisions aren't drawn.
- **Space.** MAPTOOL.MOD no longer links lib/mapobj.c (only ObjByte was used: about 900 bytes).
  Left: MAPVIEW 147 bytes, MAPEDIT 209, MAPTOOL about 500, MAPLOAD 453.
- **Tests.** `editing()`: a cell, a rectangle, a door's number, Set with a number added and dropped,
  Set undone. The device test goes to page 2, places a SOLID cell, and turns the overlay on (its
  card now has FatPak's ui_font, so letters show).

**2026-12-15: milestone 7, doors and text by name.**

- **The number by its record.** With door, text or script collision, the panel's number buttons go round
  the map's DOOR, TEXT or SCRIPT records (lib/mapsym.c's `MapNth`). The footer names the record: a TEXT
  by its name, a door or script by its trailing comment (`Number 0 StairsDown`). Ledge's number is still
  a plain number.
- **TEXT constants.** MAPEDIT.MOD stores a TEXT's number, and MAPSAVE.MOD writes a TEXT collision's number
  as the TEXT's constant, `MAP_<MAP>_TEXT_<NAME>`, as Unity does. A number with no TEXT stays a number.
  This also converts numeric TEXT references written by hand, the one exception to the byte-for-byte
  round trip. Unity's maps already use the constants, so they are unaffected. When TEXTs move to a strings
  file, only MAPSAVE's `EmitTextName` and the label's name need to change.
- **Why not in the document.** The first version made the constant a string in the document
  (MapContext.extra_ref: the string table searched, appended to). It cost MAPTOOL.MOD about 800 bytes,
  and the string goes stale on REVERT. Converting at save time costs MAPSAVE.MOD about 340 bytes, and it
  has room.
- **Space.** MAPTOOL.MOD 193 bytes free (Pick and Label gained stack frames from new locals; helpers
  `Record`, `RecordName` and `ExtraStep` won back about 550). MAPSAVE.MOD about 3,100. MAPEDIT.MOD unchanged.
- **Tests.** `editing()`: a TEXT cell saved as its constant, Set to a second TEXT. The device test's map
  has a TEXT: the panel goes to text collision, and its number shows `Number 0 HI` and goes round the one
  TEXT. The CLOSE box check now waits for its last line (the box is drawn over a few frames).

**2026-12-15: milestone 7, the chunk box (MAPCHUNK.MOD, id 37).**

- **Opening it.** Page 2's Chunk button (its last slot) opens a box for the cursor's chunk: its name, then
  Tile, Palette, N, E, S, W and New chunk. Left/Right change the line's value; a link goes round every
  chunk's name. A applies all of it, and B or Start cancels it (the footer is the clock's hint).
- **New chunk.** A on New chunk adds a pending chunk named `CHUNK_<n>` (the first n from the chunk count
  that no chunk has), which the link lines can then choose. Applying writes it after the last CHUNK_END in
  Unity's layout (a blank line, CHUNK, SPRITES, CHUNK_END) and raises CHUNKS' count. It has this chunk's
  tile, palette and area, and links only to itself. Its name is appended to the string table.
- **Link back.** Each link changed to another chunk asks LINK BACK or ONE WAY (the footer:
  `Link back: <name>`). It doesn't ask when that chunk's opposite side already points back.
- **Rebuilding.** MAPCHUNK.MOD edits only the document and returns run MAP_IMAGE, so MAPIMG.MOD builds
  the image again. New chunks go after all others, so the undo log's chunk numbers stay valid.
- **Not undone.** These edits aren't in MAPEDIT.MOD's undo. MapDoc.changed keeps the map dirty (MAPEDIT
  sets `dirty = undos || changed`) until a save clears it.
- **Host.** No change: MapModule runs MAP_CHUNK (16) from the string after MAPTOOL_PATH
  (`MAPCHUNK_PATH`) and module id MODULE_MAPEDIT + 2.
- **Not yet.** Renaming a chunk, its area, its comment. (Doors to it: the door box, below.)
- **Space.** MAPCHUNK.MOD 2,154 bytes free, MAPTOOL.MOD 127, MAPEDIT.MOD 199.
- **Tests.** The harness's `chunk KEYS` step (u d l r a b s) drives the box. The tests cover tile and
  palette, a link west with and without its link back, a new chunk north linked back, a cancelled box, and
  a chunk edit still dirty after an object edit is undone. The device test opens the box from the panel,
  adds CHUNK_2 north with its link back, and finds the link set when it opens the box again.

**2026-12-15: milestone 7, new maps.**

- **Opening an empty .gbmap.** The host now opens an empty .gbmap in MAPVIEW.MOD; any other empty file
  still opens as text (`ShowFileView`, page 12, which still fit). MAPLOAD.MOD's TilesPath finds no text and,
  at an open (MAP_NEW, not REVERT), runs MAPCHUNK.MOD. That module writes the template into MAPLOAD's buffer
  (MAP_CHK) and returns MAP_TEMPLATE (state 5) with its length in result and status. MAPLOAD then reads the
  template as if it were the file (TilesPath and `MapLoad(0, size)`) and marks the map unsaved
  (MapDoc.changed).
- **The template.** `MAP_BEGIN <Name>, _<Name>Tiles, _WorldSpritesTiles` (the file's name, with characters
  that can't be in a label made `_`). MAP_REVISION 0, so the first save writes 1. Grey palettes: BG
  `31,31,31, 21,21,21, 10,10,10`, sprite `31,31,31, 21,21,21, 0,0,0`. Empty TEXTS, DOORS, SCRIPTS, ITEMS,
  AREAS 0 and TILE_ANIMS. One chunk, `CHUNK CHUNK_0, 128, 0, 0` linked to itself.
- **File names with spaces (not handled).** Beisbol's maps.py takes `MAP_<FILE NAME>` and `Map<file name>`
  from the file name, so a map's file name must be its MAP_BEGIN name and a label. PascalCase names
  (`VeteranPark.gbmap`) are the convention. For `New Room.gbmap` the template writes `MAP_BEGIN New_Room`
  and the door box `MAP_NEW_ROOM`, but maps.py would write `MAP_NEW ROOM`, so Beisbol won't assemble.
  The editor neither refuses nor warns about such a name for now.
- **Tileset.** `img/maps/<name>.tiles` usually doesn't exist yet, so the map draws blank until it does. To
  use another tileset, change MAP_BEGIN's label in the text editor, then REVERT.
- **Not saved till SAVE.** CLOSE asks as with any edit, and DISCARD leaves the file empty. REVERT on a map
  never saved says it's unreadable, as for a deleted map: an empty file and a missing one can't be told apart
  there.
- **Space.** MAPCHUNK.MOD 1,316 bytes free, MAPLOAD.MOD 158, MAPIMG.MOD 277 (MapLoad's size argument).
- **Tests.** `template()`: an empty `New Room.gbmap` opened is the template and unsaved; SAVE writes it
  (MAP_BEGIN New_Room); then a chunk added north and linked back. The device test opens an empty New.gbmap
  from the browser, finds the template unsaved, discards it, and the file is still empty.

**2026-12-16: milestone 7, the door box (MAPDOOR.MOD, id 38) and going to a chunk.**

- **Opening it.** The chunk box's new last line, Doors, opens the door box. Its lines are Door, Map, Chunk,
  X, Y and Facing. Door goes round the map's DOOR lines and New door. A door is shown by its number and
  comment. It starts at the collision tool's door if a DOOR collision is set, else at New door. A sets the
  door and makes it the collision tool's door (`coll` DOOR, `extra` its number), so painting a DOOR cell
  leads there. B or Start lets it go.
- **Map.** The first map is this one. Its constant comes from MAP_BEGIN's name, because SAVE AS doesn't
  change that name. The others are the other `.gbmap` files in its folder, each `MAP_<NAME>` from the file
  name, as the template and Beisbol's maps have it. The open file is left out, and so is a file named like
  this map's MAP_BEGIN (the copy SAVE AS leaves, with the same constant).
- **Chunk.** For this map, the chunks come from the document, so new chunks are included. For another map,
  they come from the CHUNK lines in its file, which is read whole into MAP_CHK. Names go in MAP_CHK too,
  64 bytes each, at most 128. The field is written `MAP_<MAP>_CHUNK_<NAME>`. A door whose fields aren't
  constants like these shows them as written, and Map and Chunk can then set them.
- **New door.** A new door starts at this map's first chunk, at 16,16, facing down. It is added after the
  last DOOR line (or after DOORS if there are none), with the chunk's name as its comment (Unity's object
  name). Like the chunk box's edits it isn't undone (MapDoc.changed), and the image is built again.
- **Going to a chunk.** A on the chunk box's name line goes to the chosen chunk. Left/Right on that line
  choose which chunk the box edits. The view moves to that chunk alone, with the cursor at its middle, so
  a chunk that is reached only through a door can be edited.
- **The harness's window.** tests/map_doc_host.c now has one 512-byte window, as the device has, and copies
  it in and out on each Window. A pointer into WINDOW kept across another Window now fails on the PC too.
  MAPDOOR did that: it passed a name in NAMES to AddString, which moved the window, so the comment got
  string-table bytes. PutText writes no NUL, so the end must be written after it. Two missing ones made
  chunk names unmatchable after leftovers in `sym`.
- **Space.** MAPDOOR.MOD 1,420 bytes free, MAPCHUNK.MOD 1,075.
- **Tests.** The harness's `door KEYS` step covers several cases: door 0's chunk and x changed; a new door
  to Other.gbmap's ROOM facing left, then opened again with its map and chunk shown by name; a box let go;
  and a door to the template's new chunk. The device test makes a new door to CHUNK_2 from the chunk box and
  finds it as the panel's door when the box opens again. Then it goes to CHUNK_2 from the name line.
- **Still to do for milestone 7.** The end check: a new connected room made on the device and walked into
  in Beisbol.

## Milestones

1. **Format.** `map_format.inc` and the v1 to v2 converter. All five maps assemble to
   the same bytes with rgbasm and with `ASM.MOD` on the device, and Beisbol plays the
   same. Measure the device build time.
2. **Unity both ways (pending).** v2 exporter and importer, plus the revision check.
   Import then export is byte-identical for all five maps.
3. **Model.** The editor's parser and emitter and the PSRAM layout, tested on the PC
   with `HOST_TEST` (byte-identical round trip, malformed lines). Then render v2 maps
   from the records on the device, compared with the cache renderer.
4. **Save.** Existing streaming file services (temp file, commit with `.bak`, abandon),
   Save As and Revert. Test failed and short writes and a full card.
5. **Editor shell.** Cursor, A-pick and cycling, B run, tool panel, editor menu, and
   resume after the menu and help. Bars, full screen and all display modes keep working.
6. **First real edits.** Tile and stamp placement and fills, move, duplicate, delete,
   draw order, undo/redo. Done when a map is edited with the joypad, saved, imported
   into Unity, exported again unchanged, and built into Beisbol.
7. **New spaces.** New map from a template (one chunk linked to itself), chunk creation
   and links (offering to fix the reverse link, but allowing one-way links), collision
   editing, and doors and text with symbolic references. Done when a new connected room
   is made on the device and walked into in Beisbol.
8. **Sprites.** Draw placed avatars and metasprites (the Sprites setting), place them
   from their libraries, edit their placement fields (direction, behaviour, frame), and
   open a clip in `ANIM.MOD` and come back ([ANIMATION.md](ANIMATION.md) milestone 5).
9. **The rest.** Visible text as stamps (the game's charmap), palette, area and
   background tile animation editors, multi-chunk selection, splitting fills, stamp
   library editing (saved to its own file), and zoom.

## Verification

- Byte-identical round trips: v1 and v2 assemble the same; the editor's load/save and
  Unity's import/export reproduce v2. Malformed input: truncated chunks, unknown macros,
  bad argument counts, missing names.
- Edited output assembles in the real Beisbol build, and the game's collision, door
  arrivals, text, sprites and draw order match what the editor shows.
- Device: joypad-only selection, overlap cycling, place/cancel, releasing B after
  running, panel and menu focus, undo/redo, the unsaved-edits prompt on close, and
  resume after the menu and help.
- Extend [test_sgb_map.cpp](../tests/test_sgb_map.cpp) and the SGB replay tests for
  edits and resume. Add DMG/GBC checks that the map's tiles and palettes come back after
  the panel closes.

## Open questions

- Should stamps move to a v2 macro format too? They're already easy to parse, so only if
  stamp editing on the device or in Unity needs it. (`.gbms` does move to v2:
  [ANIMATION.md](ANIMATION.md).)
