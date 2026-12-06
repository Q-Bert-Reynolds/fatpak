# Metasprite animation editor plan

Status: the viewer works (`ANIMVIEW.MOD`, 2026-12-05, [below](#viewer)); the
editor is design. `ANIM.MOD` creates and edits Beisbol
metasprite animations (`.gbms`) on a Game Boy with the joypad alone, using the
existing sprite tiles. It is its own editor, opened on a `.gbms` from the
browser, because metasprites are used outside maps (the baseball in
`play_ball.asm`). The [map editor](MAP_EDITOR.md) places metasprites and
previews them with the same decoder, and can hand a clip to this editor.

It follows the [module controls](MODULES.md#controls), runs on DMG, GBC and SGB,
and uses the same approach to formats as the map editor: a v2 macro source that
Unity and the device both read and write. Pixel editing belongs to a later
graphics editor. GIF and batting/pitching animations, avatars and background tile
animations are related formats that come later
([GAME_ENGINE.md](GAME_ENGINE.md#animation)).

## What exists

**The runtime** (`beisbolgb`): `CopyMetaSpriteToOAMBuffer` in `map_loader.asm`
draws a pose, `UpdateAnimations`/`UpdateSpriteObjects` in `interrupts.asm`
advance frames, and `src/baseball/play_ball.asm` uses the ball. The map
header's first byte is the metasprite bank.

**Unity** (`gbmapeditor/Assets/Scripts`): `GBMetaSprite.cs` builds a metasprite
from drawable children (`GBDrawable.cs`, `GBSpriteData.cs`, whose struct is
misspelled `GBSrpiteData`). Each animation clip is sampled into evenly spaced
poses (`ceil(length × frame rate)`) and exported as one labelled record per
clip. Curves, timing and the hierarchy aren't exported.

**The files** (`beisbolgb/maps`): `BaseballMetaSprites.gbms` (6 pitch clips of a
two-part ball, Laces over Leather, 235 B) and `WorldMetaSprites.gbms` (a static
pose and a 189-byte test animation with movement, negative offsets, palette
changes and flips). Each is a few KB of source.

### The binary record

| Field | Bytes |
| --- | --- |
| Width, height | 1 each (Unity's size; not derived from the parts) |
| Frame count | 1 (a static pose has 1) |
| Part count | 1, the same for every frame |
| Frame 0 | 4 per part: Y, X, tile, attributes |
| Each later frame | a change count, then (offset, value) pairs; offset = `4 × part + field` |

Each frame's changes apply to the previous pose. A frame with no changes repeats
the pose. When the counter reaches the frame count, the runtime goes back to
frame 0 (no last-to-first delta). The decoder rebuilds a frame by applying every
earlier delta, so long clips cost more to seek. Size = `4 + 4 × parts + Σ(1 + 2 ×
changes)`. Unity's size comments are one byte short per record (its tally starts
at `3 + 4 × parts`; the cutter clip is 35 B, commented 34).

X and Y are offsets from the placement origin, not OAM coordinates. Attributes
are GBC palette (bits 0-2), VRAM bank (3), DMG palette (4), X/Y flip (5/6) and
BG priority (7). The game uses 8×8 sprites.

**Timing:** the record has no durations or loop mode. Every clip advances at the
game's shared cadence (`anim_step_size`; baseball sets `PLAY_BALL_FRAME_STEP`).
Holding a pose means repeating it.

## Decisions

1. **A module, not a standalone `.gbc`.** It draws through `ModBackground` like
   MAPVIEW (a canvas on every display mode, SGB fullscreen included), reads and
   writes files through the host, and keeps its state in PSRAM. No SRAM exchange
   protocol is needed. It may be wide (several pages) and load panels as
   separate modules, the way the text editor loads FIND and NAME.
2. **`.gbms` v2: full poses, macros make the deltas.** Each frame lists every
   part's full pose. The `FRAME_END` macro compares the pose with the previous
   one (kept in `REDEF` symbols), then emits the change count and the pairs with
   `FOR`. This gives the editor, Unity and a human the same full-pose model.
   Changing frame 2 can't silently change frames 3 and later, and the size
   comment bug disappears with the comments. The macros go in a new
   `beisbolgb/src/metasprite_format.inc`, next to `map_format.inc`, and produce
   today's bytes.

   ```text
   METASPRITE_BEGIN BaseballObjcutter, 1, 1   ; label, width, height
     PART Laces
     PART Leather
     FRAME
       POSE 0, 0, 17, 5
       POSE 0, 0, 16, 20
     FRAME_END
     FRAME
       POSE 0, 0, 18, 5
       POSE 0, 0, 16, 20
     FRAME_END
     ...
   METASPRITE_END
   ```

3. **Unity both ways.** The exporter writes v2 (simpler than its delta code), and
   an importer rebuilds the clip's sampled poses as keyframes. The
   `MAP_REVISION`-style check from the map editor applies here too.
4. **Editing works on full poses in PSRAM.** Each pose is `4 × parts` bytes per
   frame: 8 frames of 2 parts is 64 B. Deltas exist only in the assembled output.
5. **The canvas draws parts into BG tiles, not OAM.** A module has no sprite
   layer of its own, and composing in software keeps the editor's cursor out of
   the sprite budget. OAM order, transparency and flips are drawn as the
   hardware would. The 10-per-line and 40-total limits are computed and reported
   with their frame and line, not shown as real dropout. The game stays the
   final check.

## Model

- Part count and order are the same in every frame. Adding, removing or
  reordering a part changes every frame in one undo step. A new part copies the
  current pose into every frame.
- Every edit has a visible scope, this frame or the whole clip. Moving the whole
  clip, swapping a tile everywhere and mirroring use the whole-clip scope.
  Mirroring reflects the parts' positions around the origin *and* toggles their
  flips.
- There is no per-frame visibility. Hiding a part needs a tested off-screen
  position; leave it out until the game needs it.
- Tiles come from the sprite tileset (`_WorldSpritesTiles` or the scene's), with
  their VRAM bank. Palettes come from a map or scene chosen for the preview. A
  missing tileset or palette shows placeholders and keeps the reference.
- Limits for the first version: 40 parts, 255 frames, a few clips loaded at
  once. Reject zero parts (the decoder's loop can't handle them).
- Coordinates keep their exact bytes and wrap at 8 bits the way the game does.
  Imported values are never clamped.

## Controls

| Input | Canvas | Timeline |
| --- | --- | --- |
| D-pad | Moves the cursor a pixel | Left/Right picks a frame |
| B held + D-pad | Moves a tile (8 px) | First / last frame |
| A | Picks the part under the cursor; again cycles overlapping parts in OAM order | Opens that frame |
| Select | Tool panel | Tool panel |
| Start / Escape | Menu | Menu |
| B tapped | Cancels a pending move; never leaves | Back to the canvas |

**Tool panel pages:**

| Page | Actions |
| --- | --- |
| Parts | Pick a tile, add, duplicate, remove, move, reorder (OAM order). |
| Frames | Insert, duplicate, delete, reorder; copy/paste a pose. |
| Properties | X/Y, tile, bank, GBC palette, DMG palette, flips, priority; scope. |
| Preview | Play/pause at the game's cadence, onion skin, zoom, background, sprite limits. |

Move and add put the canvas in tool focus: the D-pad moves a ghost, A places it
and B cancels. Selecting a part never changes it. The main workflow is to build
a pose, duplicate the frame, change one part, then play. A part list reaches
parts that overlap or sit off screen. Names and numbers use the OSK.

**Start menu** (host-drawn, as for the map editor):

| Menu | Entries |
| --- | --- |
| FILE | New clip, Save, Save As, Revert, Info |
| EDIT | Undo, Redo, Cut, Copy, Paste, Duplicate, Delete, Clip properties |
| SETTINGS | Full screen, Resolution (SGB), Grid, Zoom, Onion skin, Palette source |
| HELP | Controls, the current page, validation messages |
| CLOSE | Back to the browser (or the map editor); Save / Discard / Cancel when dirty |

A `.gbms` is a library of clips: a clip picker is the first screen, and New clip
asks for a unique label. Renaming a label that maps use is refused until the
reference updates exist.

## Saving

The same streaming write ABI as the map editor (temp file, commit with a
`.bak`, abandon). The whole library is written again in v2 form. A line the
reader doesn't recognize is kept as text at its place, and its clip becomes
read-only.

## Viewer

`ANIMVIEW.MOD` (`modules/animview.c`) opens a `.gbms` read only. It is the
first part of milestone 3, ahead of the v2 format:

- **Reading v1 directly.** The file is loaded whole into PSRAM and each global
  label's `DB` values (decimal, `-`, `$` hex) become its record, as rgbasm
  would assemble them. A label with no bytes (the library's) is skipped.
  `GBMetaSprite` is dropped from the names. A record whose counts, offsets or
  length don't hold together, or with a value that isn't a number, is listed
  as unreadable.
- **Tiles by name.** `img/maps/<name>_sprites.tiles`, `img/<name>_sprites.tiles`
  or `img/<name>_fx.tiles`, from the file's folder or one above it, where
  `<name>` is the file name without `MetaSprites`, in snake case. That finds
  both of Beisbol's libraries. Without a tileset each part is an outlined
  square. The VRAM bank bit is ignored.
- **Greys.** Colours are OBP0 `$E4` and OBP1 `$90` (Beisbol's
  `SET_DEFAULT_PALETTE`), in the raw rows' greys. The palette source (a map or
  scene) comes with the editor.
- **Drawing.** Each frame is composed into text rows of raw tiles
  (`ModTiles`): part 0 on top, colour 0 clear, flips. Zoom is 4x, 2x or 1x,
  whichever fits every frame's box with a tile's margin. The checkerboard has
  8-pixel squares aligned to the origin, in two dot densities so white
  pixels show. A step draws again only the rows its changed parts were or are
  on.
- **Speed.** A row costs about 3 frames on DMG, mostly the host's raw-row
  upload (`RenderBlockHash`, `RenderCopyTiles`). A step that moves a 4x part
  takes about 16 frames, so playback at 30 poses a second skips poses to keep
  time. Fewer rows (a smaller zoom) or a cheaper raw-row path would help.
- **Not yet:** SGB fullscreen (`ModTiles` is the GB's: the SNES map path
  TILEVIEW uses would need the module to go wide; 220 bytes of page 13 are
  left), the part list, onion skin, and any editing.

Controls: the list's Up/Down and A; in the view, A plays or pauses,
Left/Right step a frame (the last wraps to the first), Up/Down change the
animation, and B goes back to the list. Start opens the host's viewer menu,
and the view comes back on the same frame.

## Milestones

1. **Format.** v2 macros and a v1 to v2 converter. Both libraries assemble to
   the same bytes, and a PC decoder compares every pose with
   `CopyMetaSpriteToOAMBuffer`'s.
2. **Unity both ways.** Exporter and importer; import then export is
   byte-identical.
3. **Static pose.** Open a library, pick a clip, draw it on every display mode,
   select and move parts, edit attributes, undo, save a one-frame clip.
4. **Animation.** Frames, the timeline, play at the game's cadence, onion skin.
   Done when the ball's cutter clip is made from scratch on the joypad, saved,
   and thrown in Beisbol.
5. **Map link.** The map editor draws placed metasprites with the shared decoder
   and opens a clip here, coming back to where it was.
6. **Later.** Avatars (`.gbavatar`), stamp animations, background tile
   animations (linear, scroll, sine, texture; four active at once), and GIF
   batting/pitching animations, each with its own timing and layout.

## Verification

- Every pose of both libraries survives v1 to v2, the editor's load/save and
  Unity's import/export, including negative offsets, attribute-only changes and
  repeated poses.
- Editing an early frame leaves later frames as they were. Inserting, deleting
  or reordering frames and parts produces correct deltas. Frame wrap and random
  seeks match the runtime.
- Malformed input (bad counts, offsets past the parts, truncated records) is
  reported and never guessed.
- Device: joypad-only creation, overlap cycling, scope, cancelled moves,
  playback, undo/redo, the unsaved-edits prompt and resume after the menu.
- In Beisbol: palette, origin, overlap, cadence, looping and bank for the ball
  and a metasprite placed in a map, on DMG and GBC.
