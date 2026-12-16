// MAPEDIT: the map editor's edits and undo (notes/MAP_EDITOR.md), run by the browser's ViewMap when
// MAPVIEW.MOD or MAPTOOL.MOD asks (MAP_RUN with MAP_EDIT and MapContext.request), with a v2 map's document
// (lib/mapdoc.h) and image (lib/mapobj.h) in PSRAM. It returns MAP_RUN with run 0 and state MAP_RESUME
// (MAPVIEW.MOD again: kept 1, the screen as it was; 2, its cells drawn again after an edit; request MAP_SAID:
// what went wrong in the footer), or run MAP_IMAGE when the image has no room for an edit's chunk (MAPIMG.MOD
// builds it again from the document). Requests:
// - MAP_ASK_APPLY: A with a tool at the cursor (a rectangle's from MapContext.anchor), in the cursor's chunk:
//   a tile, a rectangle of one, a stamp, one repeated over a rectangle (added at the end of the chunk's
//   background list: drawn last, on top); the selection moved or copied to the cursor; what's under it picked.
//   With the collision tool, a collision-only cell or rectangle of MapContext.coll (and extra).
// - MAP_ASK_DELETE, MAP_ASK_EARLIER, MAP_ASK_LATER: the selection deleted, or drawn before the object before it
//   or after the one after it. MAP_ASK_COLLIDE: the selection given MapContext.coll (its extra byte added,
//   changed or dropped as the collision has one).
// - MAP_ASK_UNDO, MAP_ASK_REDO.
//
// Each edit is one undo step (MAP_UNDO): an insert, delete or replace of one background object (its line in
// the document and its bytes in the image), or two swapped, with what it was and what it became. The
// document's lines change in place (each line its record: the file's order stays); the chunk's bytes are
// written again after the image's end (MapDoc.image_end) with its table entry pointing there. A chunk with a
// line the editor doesn't understand isn't edited.
#include "../build/modules/sdk.h"
#include "lib/mapobj.h"
#include "lib/text.h"
#include "mapview.h"

// an undo step (MAP_UNDO_SIZE bytes)
#define U_OP 0
#define U_CHUNK 1
#define U_K 2       // the object's index (a swap's: the first of the two)
#define U_PICK 3    // the selection after it's done, undone
#define U_UNPICK 4
#define U_OLD_N 5   // the object's bytes before and after
#define U_NEW_N 6
#define U_OLD 8
#define U_NEW 16
#define U_OLD_REC 32 // its line's record before and after
#define U_NEW_REC 64
#define OP_INSERT 0 // new at k
#define OP_DELETE 1 // old from k
#define OP_REPLACE 2 // old at k becomes new
#define OP_SWAP 3   // k and k + 1
#define U_SIZE 96   // (what's used of MAP_UNDO_SIZE)

static MapContext* m;
static MapDoc doc;
static unsigned char said;
static unsigned char u[U_SIZE]; // the step being made, done or undone
static unsigned char line_buf[MAP_LINE_SIZE];
static unsigned int put; // Rebuild's next image address

static void Say(unsigned int id) {
  ModText(MOD_STATUS, 1, Str(id));
  said = 1;
}

// --- The document's lines -----------------------------------------------------------------------------------

static void LineGet(unsigned int i, unsigned char* to) {
  unsigned char k, *p = MapLine(i);
  for (k = 0; k < MAP_LINE_SIZE; ++k) to[k] = p[k];
}
static void LineSet(unsigned int i, const unsigned char* from) {
  unsigned char k, *p = MapLine(i);
  for (k = 0; k < MAP_LINE_SIZE; ++k) p[k] = from[k];
}

// chunk c's CHUNK line, or (k below 255) its kth background object's, or the line after its last (SPRITES)
static unsigned int Line(unsigned char c, unsigned char k) {
  unsigned int i = 0;
  unsigned char kind, n = 0;
  for (; i < doc.lines; ++i) if (MapLine(i)[LINE_KIND] == K_CHUNK && n++ == c) break;
  if (k == MAP_NONE) return i;
  while (++i < doc.lines) {
    kind = MapLine(i)[LINE_KIND];
    if (kind == K_SPRITES || kind == K_CHUNK_END || (kind >= K_OBJ && !k--)) break;
  }
  return i;
}

// a line inserted before i (from), or (from 0) line i deleted
static void Lines(unsigned int i, const unsigned char* from) {
  unsigned int j;
  if (from) {
    for (j = doc.lines++; j > i; --j) {
      LineGet(j - 1, line_buf);
      LineSet(j, line_buf);
    }
    LineSet(i, from);
  }
  else for (j = i, --doc.lines; j < doc.lines; ++j) {
    LineGet(j + 1, line_buf);
    LineSet(j, line_buf);
  }
  if (doc.revision != NO_STRING && doc.revision >= i) doc.revision += from ? 1 : -1;
}

// --- The image ----------------------------------------------------------------------------------------------

// a sprite list object's bytes (map_loader.inc's: the background's, an avatar's 6, a metasprite's 5; a byte
// more from WATER's collision on)
static const unsigned char sprite_sizes[8] = {3, 5, 5, 7, 5, 7, 6, 5};
static unsigned char SpriteSize(unsigned int a) {
  unsigned char t = ObjByte(a);
  return sprite_sizes[t & 7] + (t >= 2 << 4);
}

static void PutByte(unsigned char b) { ObjPut(put++, b); }
static void PutFrom(unsigned int a, unsigned char n) { while (n--) PutByte(ObjByte(a++)); }
static void PutBytes(const unsigned char* b, unsigned char n) { while (n--) PutByte(*b++); }

// chunk c's bytes again at the image's end, its kth background object: mode OP_INSERT, the n bytes at b before
// it (or at the end); OP_REPLACE, them for it (none: deleted); OP_SWAP: it after the one after it. 0 if
// there's no room
static unsigned char Rebuild(unsigned char c, unsigned char k, unsigned char mode, const unsigned char* b, unsigned char n) {
  unsigned int from = ObjChunk(c), a, start = doc.image_end;
  unsigned char j = 0, size, next;
  for (a = from + CHUNK_HEAD; (size = ObjSize(a)); a += size);
  for (++a; (size = ObjByte(a)) != 0; a += SpriteSize(a));
  if (start + (a + 1 - from) + n > MAP_BASE + 0x4000) return 0;
  put = start;
  PutFrom(from, CHUNK_HEAD);
  for (a = from + CHUNK_HEAD; (size = ObjSize(a)); a += size, ++j) {
    if (j != k) PutFrom(a, size);
    else if (mode == OP_SWAP) {
      next = ObjSize(a + size);
      PutFrom(a + size, next);
      PutFrom(a, size);
      a += next;
      ++j;
    }
    else {
      PutBytes(b, n);
      if (mode == OP_INSERT) PutFrom(a, size);
    }
  }
  if (j == k && mode == OP_INSERT) PutBytes(b, n);
  PutByte(0);
  for (++a; (size = ObjByte(a)) != 0; a += next) PutFrom(a, next = SpriteSize(a));
  PutByte(0);
  a = ObjTable() + ((unsigned int)c << 1);
  ObjPut(a, (unsigned char)start);
  ObjPut(a + 1, start >> 8);
  doc.image_end = put;
  return 1;
}

// --- Undo ---------------------------------------------------------------------------------------------------

static unsigned char* Step(unsigned char i) {
  Window(MAP_UNDO + (i >> 2));
  return WINDOW + ((i & 3) << 7);
}

// u done (forward) or undone, the selection as it leaves it; 0 if the image had no room (MAPIMG.MOD then)
static unsigned char Do(unsigned char forward) {
  unsigned char op = u[U_OP], c = u[U_CHUNK], k = u[U_K], room;
  unsigned int i = Line(c, k), j;
  if (op == OP_SWAP) {
    room = Rebuild(c, k, OP_SWAP, 0, 0);
    j = Line(c, k + 1);
    LineGet(i, u + U_OLD_REC); // (the records' room: a swap keeps none)
    LineGet(j, u + U_NEW_REC);
    LineSet(i, u + U_NEW_REC);
    LineSet(j, u + U_OLD_REC);
  }
  else if (op == OP_REPLACE) {
    room = Rebuild(c, k, OP_REPLACE, u + (forward ? U_NEW : U_OLD), u[forward ? U_NEW_N : U_OLD_N]);
    LineSet(i, u + (forward ? U_NEW_REC : U_OLD_REC));
  }
  else if ((op == OP_INSERT) == forward) { // put back or put
    room = Rebuild(c, k, OP_INSERT, u + (forward ? U_NEW : U_OLD), u[forward ? U_NEW_N : U_OLD_N]);
    Lines(i, u + (forward ? U_NEW_REC : U_OLD_REC));
  }
  else {
    room = Rebuild(c, k, OP_REPLACE, 0, 0);
    Lines(i, 0);
  }
  m->pick = u[forward ? U_PICK : U_UNPICK];
  m->pick_chunk = c;
  return room;
}

// --- The cursor and selection -------------------------------------------------------------------------------

// tile v (MapContext's: from the view's chunk) of its 2x2 chunks: its chunk, its place in it into xy
static unsigned char At(const unsigned char* v, unsigned char* xy) {
  unsigned char c = m->view[0];
  if (v[1] >= 32) c = ObjNeighbour(c, SIDE_SOUTH);
  if (v[0] >= 32) c = ObjNeighbour(c, SIDE_EAST);
  xy[0] = v[0] & 31;
  xy[1] = v[1] & 31;
  return c;
}

// the selection's corners for MAPVIEW.MOD (MapContext.box), none if it's not in the view's 2x2 chunks
static void Box(void) {
  unsigned char c = m->view[0], k, i, *p;
  ObjBox b;
  if (m->pick == MAP_NONE) return;
  for (k = 0; k < 4; ++k) {
    if (k == 2) c = ObjNeighbour(m->view[0], SIDE_SOUTH);
    else if (k) c = ObjNeighbour(c, SIDE_EAST);
    if (c == m->pick_chunk) {
      ObjBounds(ObjAt(c, m->pick), &b);
      p = (unsigned char*)&b;
      for (i = 0; i < 4; ++i) m->box[i] = p[i] + (k & (1 << (i & 1)) ? 32 : 0) - (i >> 1);
      return;
    }
  }
  m->pick = MAP_NONE;
}

// 0 with what's wrong said if chunk c can't be edited
static unsigned char Editable(unsigned char c) {
  if (!(MapLine(Line(c, MAP_NONE))[LINE_FLAGS] & LINE_READ_ONLY)) return 1;
  Say(S_MAP_READ_ONLY_CHUNK);
  return 0;
}

// the selection's record and bytes into u's old and new, its chunk's; 0 (said) if there's none to edit
static unsigned char Selected(void) {
  unsigned char c = m->pick_chunk, n, i;
  unsigned int a;
  if (m->pick == MAP_NONE) {
    Say(S_MAP_NO_SELECTION);
    return 0;
  }
  if (!Editable(c)) return 0;
  a = ObjAt(c, m->pick);
  u[U_OLD_N] = u[U_NEW_N] = n = ObjSize(a);
  for (i = 0; i < n; ++i) u[U_OLD + i] = u[U_NEW + i] = ObjByte(a + i);
  LineGet(Line(c, m->pick), u + U_OLD_REC);
  for (i = 0; i < MAP_LINE_SIZE; ++i) u[U_NEW_REC + i] = u[U_OLD_REC + i];
  u[U_CHUNK] = c;
  u[U_K] = u[U_UNPICK] = m->pick;
  return 1;
}

// the new record's field i a number
static void Field(unsigned char i, unsigned char value) {
  unsigned char* r = u + U_NEW_REC;
  r[LINE_FIELDS + (i << 1)] = value;
  r[LINE_FIELDS + (i << 1) + 1] = 0;
  r[LINE_STRINGS + (i >> 3)] &= ~(1 << (i & 7));
}

// u's new object moved to x, y (its bytes and record): 0 (said) if it would go past the chunk's sides
static unsigned char MoveTo(unsigned char x, unsigned char y) {
  unsigned char *b = u + U_NEW, t = b[0] & 15, dx = x - b[1], dy = y - b[2], at = t == OBJ_NONE_FILL ? 3 : 5;
  unsigned int a = ObjAt(u[U_CHUNK], u[U_K]);
  ObjBox box;
  ObjBounds(a, &box);
  if ((unsigned char)(box.x2 - box.x1 + x) > 32 || (unsigned char)(box.y2 - box.y1 + y) > 32) {
    Say(S_MAP_NO_ROOM);
    return 0;
  }
  b[1] = x;
  b[2] = y;
  Field(1, x);
  Field(2, y);
  if (t == OBJ_NONE_FILL || t == OBJ_TILE_FILL || t == OBJ_STAMP_FILL) {
    b[at] += dx;
    b[at + 1] += dy;
    Field(3, b[at]);
    Field(4, b[at + 1]);
  }
  return 1;
}

// --- Stamps ---------------------------------------------------------------------------------------------------

static unsigned int StampWord(unsigned char i, unsigned char half) {
  unsigned char* s;
  Window(MAP_DOC);
  s = WINDOW + MAP_DOC_STAMPS + (i << 2) + (half << 1);
  return s[0] | (unsigned int)s[1] << 8;
}
// stamp i has tiles (a label that isn't the one after it, its width not 0)
static unsigned char StampReal(unsigned char i) {
  unsigned int a = StampWord(i, 1);
  return i < doc.stamps && (i + 1 == doc.stamps || StampWord(i + 1, 1) != a) && ObjByte(a);
}
// --- The tools ------------------------------------------------------------------------------------------------

// a new object's record and bytes into u (new): type, collision none, at x, y; then its fields
static void New(unsigned char type, unsigned char args, unsigned char x, unsigned char y) {
  unsigned char i, *r = u + U_NEW_REC;
  for (i = 0; i < MAP_LINE_SIZE; ++i) r[i] = 0;
  r[LINE_KIND] = K_OBJ + type;
  r[LINE_ARGS] = args;
  r[LINE_COMMENT] = r[LINE_COMMENT + 1] = 0xFF;
  u[U_NEW] = type;
  u[U_NEW + 1] = x;
  u[U_NEW + 2] = y;
  Field(1, x);
  Field(2, y);
}
// collision c has an extra byte in the background list (map_format.inc's _MAP_EXTRA_BACKGROUND: door, text,
// ledge, script)
static const unsigned char has_extra[16] = {0, 0, 0, 1, 1, 1, 0, 1};
#define HAS_EXTRA(c) has_extra[c]
// u's new object given the panel's collision, and its number where that has one (its old one's dropped)
static void Collide(void) {
  unsigned char *b = u + U_NEW, *r = u + U_NEW_REC, n = u[U_NEW_N], a = r[LINE_ARGS];
  if (HAS_EXTRA(b[0] >> 4)) {
    --n;
    --a;
  }
  b[0] = (b[0] & 15) | m->coll << 4;
  Field(0, m->coll);
  if (HAS_EXTRA(m->coll)) {
    b[n] = m->extra;
    Field(a, m->extra);
    ++n;
    ++a;
  }
  u[U_NEW_N] = n;
  r[LINE_ARGS] = a;
}
static void Stamp(unsigned char i, unsigned char field, unsigned char* b) {
  unsigned int ref = StampWord(m->stamp, 0), a = StampWord(m->stamp, 1);
  unsigned char* r = u + U_NEW_REC + LINE_FIELDS + (field << 1);
  r[0] = (unsigned char)ref;
  r[1] = ref >> 8;
  u[U_NEW_REC + LINE_STRINGS] |= 1 << field;
  b[i] = (unsigned char)a;
  b[i + 1] = a >> 8;
}

// the step in u (its op, chunk, k, selections) made and done: 1, or 0 (said) if there's no room for it
static unsigned char Push(void) {
  unsigned char i, *p;
  if (doc.undos == MAP_UNDO_MAX) {
    Say(S_MAP_UNDO_FULL);
    return 0;
  }
  if (u[U_OP] == OP_INSERT && (doc.lines == MAP_LINES_MAX || ObjCount(u[U_CHUNK]) == 254)) {
    Say(S_MAP_TOO_MANY);
    return 0;
  }
  p = Step(doc.undos++);
  for (i = 0; i < U_SIZE; ++i) p[i] = u[i];
  doc.redos = 0;
  return 1;
}

// A with a tool at the cursor: 1 if the map changed
static unsigned char Apply(void) {
  unsigned char xy[2], from[2], c = At(m->cursor, xy), t, k, x1, y1, x2, y2, *b = u + U_NEW;
  unsigned int a;
  t = m->tool;
  if (t == MAP_TOOL_PICK) { // the tile and palette, or the stamp, on top
    k = ObjHit(c, xy[0], xy[1], MAP_NONE);
    a = k == MAP_NONE ? ObjChunk(c) - 3 : ObjAt(c, k); // (none: the chunk's tile and palette, as a tile's)
    x1 = ObjByte(a) & 15;
    m->tool = MAP_TOOL_TILE;
    if (k == MAP_NONE || x1 == OBJ_TILE || x1 == OBJ_TILE_FILL) {
      m->tile = ObjByte(a + 3);
      m->pal = ObjByte(a + 4) & 7;
    }
    else if (x1 == OBJ_STAMP || x1 == OBJ_STAMP_FILL) {
      a = ObjWord(a + 3);
      for (k = 0; k < doc.stamps && (StampWord(k, 1) != a || !StampReal(k)); ++k); // (not GBStamps::, at the first's)
      if (k < doc.stamps) m->stamp = k;
      m->tool = MAP_TOOL_STAMP;
    }
    return 0;
  }
  if (!Editable(c)) return 0;
  if (t == MAP_TOOL_MOVE || t == MAP_TOOL_COPY) {
    if (!Selected()) return 0;
    if (u[U_CHUNK] != c) {
      Say(S_MAP_OTHER_CHUNK);
      return 0;
    }
    if (!MoveTo(xy[0], xy[1])) return 0;
    u[U_OP] = OP_REPLACE;
    u[U_PICK] = u[U_K];
    if (t == MAP_TOOL_COPY) {
      u[U_OP] = OP_INSERT;
      u[U_K] = u[U_PICK] = ObjCount(c);
      u[U_UNPICK] = m->pick;
    }
    return Push();
  }
  x1 = x2 = xy[0];
  y1 = y2 = xy[1];
  if (MAP_RECT_TOOL(t) && m->anchor[0] != MAP_NONE) { // the rectangle's corners, in this chunk (MAPVIEW.MOD's)
    At(m->anchor, from);
    if (from[0] < x1) x1 = from[0];
    else x2 = from[0];
    if (from[1] < y1) y1 = from[1];
    else y2 = from[1];
  }
  m->anchor[0] = MAP_NONE;
  ++x2;
  ++y2;
  if (t == MAP_TOOL_COLLIDE) { // a cell (COLLISION) or a rectangle (COLLISION_FILL)
    k = x2 - x1 == 1 && y2 - y1 == 1;
    New(k ? OBJ_NONE : OBJ_NONE_FILL, k ? 3 : 5, x1, y1);
    u[U_NEW_N] = 3;
    if (!k) {
      b[3] = x2;
      b[4] = y2;
      Field(3, x2);
      Field(4, y2);
      u[U_NEW_N] = 5;
    }
    Collide();
  }
  else if (t == MAP_TOOL_TILE || t == MAP_TOOL_TILES) {
    if (t == MAP_TOOL_TILE) {
      New(OBJ_TILE, 5, x1, y1);
      k = 3;
    }
    else {
      New(OBJ_TILE_FILL, 7, x1, y1);
      b[5] = x2;
      b[6] = y2;
      Field(3, x2);
      Field(4, y2);
      k = 5;
    }
    b[3] = m->tile;
    b[4] = m->pal;
    Field(k, m->tile);
    Field(k + 1, m->pal);
    u[U_NEW_N] = t == MAP_TOOL_TILE ? 5 : 7;
  }
  else { // a stamp, or repeated
    if (!StampReal(m->stamp)) {
      Say(S_MAP_NO_SELECTION);
      return 0;
    }
    if (t == MAP_TOOL_STAMP) {
      a = StampWord(m->stamp, 1);
      if (x1 + ObjByte(a) > 32 || y1 + ObjByte(a + 1) > 32) {
        Say(S_MAP_NO_ROOM);
        return 0;
      }
      New(OBJ_STAMP, 4, x1, y1);
      Stamp(3, 3, b);
      u[U_NEW_N] = 5;
    }
    else {
      New(OBJ_STAMP_FILL, 6, x1, y1);
      Stamp(3, 5, b);
      b[5] = x2;
      b[6] = y2;
      Field(3, x2);
      Field(4, y2);
      u[U_NEW_N] = 7;
    }
  }
  u[U_OP] = OP_INSERT;
  u[U_CHUNK] = c;
  u[U_K] = u[U_PICK] = ObjCount(c);
  u[U_UNPICK] = m->pick;
  return Push();
}

// the selection deleted (0), or drawn one earlier (1) or later (2): 1 if the map changed
static unsigned char Order(unsigned char how) {
  unsigned char k;
  if (!Selected()) return 0;
  k = m->pick;
  if (!how) {
    u[U_OP] = OP_DELETE;
    u[U_PICK] = MAP_NONE;
  }
  else {
    if (how == 1 ? !k : k + 1 >= ObjCount(u[U_CHUNK])) return 0;
    u[U_OP] = OP_SWAP;
    if (how == 1) u[U_K] = k - 1;
    u[U_PICK] = how == 1 ? k - 1 : k + 1;
  }
  return Push();
}

// the selection given the panel's collision: 1 if the map changed
static unsigned char SetCollision(void) {
  if (!Selected()) return 0;
  Collide();
  u[U_OP] = OP_REPLACE;
  u[U_PICK] = u[U_K];
  return Push();
}

unsigned char ModuleMain(MapContext* context) {
  unsigned char request, i, *d, edited = 0, room = 1;
  m = context;
  request = m->request;
  m->request = 0;
  m->run = 0;
  m->state = MAP_RESUME;
  m->kept = 1;
  Window(MAP_DOC);
  for (i = 0, d = (unsigned char*)&doc; i < sizeof(MapDoc); ++i) d[i] = WINDOW[i];
  if (request == MAP_ASK_UNDO || request == MAP_ASK_REDO) {
    if (request == MAP_ASK_UNDO ? !doc.undos : !doc.redos) Say(S_MAP_NOTHING);
    else {
      if (request == MAP_ASK_UNDO) --doc.undos;
      d = Step(doc.undos);
      for (i = 0; i < U_SIZE; ++i) u[i] = d[i];
      room = Do(request == MAP_ASK_REDO);
      if (request == MAP_ASK_REDO) {
        ++doc.undos;
        --doc.redos;
      }
      else ++doc.redos;
      edited = 2;
    }
  }
  else if (request == MAP_ASK_APPLY) edited = Apply();
  else if (request == MAP_ASK_COLLIDE) edited = SetCollision();
  else if (request == MAP_ASK_DELETE || request == MAP_ASK_EARLIER || request == MAP_ASK_LATER)
    edited = Order(request == MAP_ASK_DELETE ? 0 : request - MAP_ASK_EARLIER + 1);
  if (edited == 1) room = Do(1);
  if (edited) {
    m->kept = 2;
    m->dirty = doc.undos || doc.changed; // (MAPCHUNK.MOD's aren't undone)
  }
  Box();
  if (said) m->request = MAP_SAID;
  if (!room) m->run = MAP_IMAGE; // the image again, from the document
  Window(MAP_DOC);
  for (i = 0, d = (unsigned char*)&doc; i < sizeof(MapDoc); ++i) WINDOW[i] = d[i];
  return MAP_RUN;
}
