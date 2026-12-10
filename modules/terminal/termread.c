// Read-only terminal commands. The host opens the exact file before this module
// runs; ModRead streams it without touching the editor document or loading it whole.
#define TERMINAL_READER
#define TERMINAL_LINES_NONE
#include "terminal_console.h"
#include "../lib/text.h"
#include "../../build/modules/catalog.h"

static char chunk[64];

static unsigned char Message(unsigned int id) {
  ModString(line, id);
  return Print(line);
}
// The command's result; a cancelled page overrides it.
static unsigned char status;
static void Fail(unsigned int id, unsigned char code) {
  status = code;
  Message(id);
}

static void Listing(void) {
  unsigned char n, found = 0;
  char* end;
  if (ModDirectory(FS_DIR_OPEN, c->path, c->entry)) { Fail(S_TERMINAL_DIRECTORY_ERROR, COMMAND_FAILURE); return; }
  while (1) {
    if (ModDirectory(state.options & TERMINAL_ALL ? FS_DIR_NEXT : FS_DIR_VISIBLE, 0, c->entry)) { Fail(S_TERMINAL_ENTRY_ERROR, COMMAND_IO); break; }
    if (!c->entry->name[0]) { if (!found) Message(S_TERMINAL_EMPTY); break; }
    found = 1;
    // Narrow screens get a metadata row followed by the complete wrapped name.
    if (state.options & TERMINAL_LONG) {
      line[0] = c->entry->dir ? 'd' : '-'; line[1] = ' ';
      end = PutNumber(line + 2, c->entry->size); *end++ = ' ';
      if (c->entry->date) {
        end = PutNumber(end, 1980 + (c->entry->date >> 9)); *end++ = '-';
        end = PutNumber2(end, (c->entry->date >> 5) & 15); *end++ = '-';
        end = PutNumber2(end, c->entry->date & 31); *end++ = ' ';
        end = PutNumber2(end, c->entry->time >> 11); *end++ = ':';
        end = PutNumber2(end, (c->entry->time >> 5) & 63);
      }
      *end = 0;
      if (!Print(line)) break;
    }
    Copy(line, c->entry->name);
    n = Length(line);
    // Keep room for the directory marker even at the component length limit.
    if (c->entry->dir && n == WIDTH) {
      if (!Print(line)) break;
      n = 0;
    }
    if (c->entry->dir) line[n++] = '/';
    line[n] = 0;
    if (!Print(line)) break;
  }
  ModDirectory(FS_DIR_CLOSE, 0, 0);
}

static void Stat(void) {
  char* end;
  FileEntry* entry = c->entry;
  unsigned int date = entry->date, time = entry->time;
  if (!Message(entry->dir ? S_TERMINAL_DIRECTORY : S_TERMINAL_FILE)) return;
  end = ModString(line, S_TERMINAL_SIZE);
  *PutNumber(end, entry->size) = 0;
  if (!Print(line) || !date) return; // the root directory has no FAT timestamp
  end = ModString(line, S_TERMINAL_MODIFIED);
  end = PutNumber(end, 1980 + (date >> 9)); *end++ = '-';
  end = PutNumber2(end, (date >> 5) & 15); *end++ = '-';
  end = PutNumber2(end, date & 31); *end++ = ' ';
  end = PutNumber2(end, time >> 11); *end++ = ':';
  *PutNumber2(end, (time >> 5) & 63) = 0;
  Print(line);
}

// Keep the partial visual row across read chunks and tabs. Measure a host-stack
// copy because ModWidth temporarily maps the font page over this module's data.
static unsigned char Append(unsigned char n, unsigned char ch) {
  char measured[WIDTH];
  unsigned char limit = c->stride > 32 ? 30 : c->stride - 2;
  line[n++] = ch;
  line[n] = 0;
  Copy(measured, line);
  if (n > limit || ModWidth(measured) > TB_WIDTH - 8) {
    line[--n] = 0;
    if (!Print(line)) return 0xFF;
    line[0] = ch;
    n = 1;
  }
  return n;
}

static void Text(TerminalCommandContext* request) {
  unsigned long pos = 0;
  unsigned char got, i, ch, n = 0, logical = 0, cr = 0, spaces, column = 0;
  while (pos < request->size && !cancelled) {
    got = ModRead(pos, chunk, sizeof(chunk));
    if (!got) { Fail(S_TERMINAL_READ_ERROR, COMMAND_IO); return; }
    pos += got;
    for (i = 0; i < got; ++i) {
      ch = chunk[i];
      if (ch == '\n' && cr) { cr = 0; continue; }
      cr = ch == '\r';
      if (ch == '\r' || ch == '\n') {
        line[n] = 0;
        if (!Print(line)) return;
        n = column = 0;
        if (request->command == TERMINAL_HEAD && ++logical == 10) return;
      }
      else {
        spaces = ch == '\t' ? 4 - (column & 3) : 1;
        do {
          n = Append(n, ch == '\t' ? ' ' : ch < 32 || ch >= 127 ? '?' : ch);
          if (n == 0xFF) return;
          ++column;
        } while (--spaces);
      }
    }
  }
  if (n) { line[n] = 0; Print(line); }
}

static char* HexOffset(char* dest, unsigned long value) {
  unsigned char i, digit;
  for (i = 0; i < 8; ++i) {
    digit = (value >> 28) & 15;
    *dest++ = digit < 10 ? digit + '0' : digit - 10 + 'A';
    value <<= 4;
  }
  return dest;
}

static void Hex(TerminalCommandContext* request) {
  unsigned long pos = 0;
  unsigned char got, at, n, i, ch;
  char* end;
  while (pos < request->size && !cancelled) {
    got = ModRead(pos, chunk, sizeof(chunk));
    if (!got) { Fail(S_TERMINAL_READ_ERROR, COMMAND_IO); return; }
    for (at = 0; at < got; at += n) {
      n = got - at < 4 ? got - at : 4;
      end = HexOffset(line, pos + at); *end++ = ' '; *end++ = ' ';
      for (i = 0; i < 4; ++i) {
        if (i < n) end = PutHex(end, chunk[at + i]);
        else { *end++ = ' '; *end++ = ' '; }
        *end++ = ' ';
      }
      *end++ = ' ';
      for (i = 0; i < n; ++i) {
        ch = chunk[at + i];
        *end++ = ch >= 32 && ch < 127 ? ch : '.';
      }
      *end = 0;
      if (!Print(line)) return;
    }
    pos += got;
  }
}

// Presence is checked against the generated registry; unknown .MOD files are
// never advertised or loaded as registered tools. Loading still verifies CRC/ABI.
static unsigned char SameName(const char* a, const char* b) {
  unsigned char x, y;
  do {
    x = *a++; y = *b++;
    if (x >= 'a' && x <= 'z') x -= 32;
    if (y >= 'a' && y <= 'z') y -= 32;
    if (x != y) return 0;
  } while (x);
  return 1;
}
static void Modules(void) {
  unsigned int at, total;
  unsigned char i, found = 0;
  char* end;
  Copy(c->path, "/GBCSYS/MODULES");
  if (ModList(c->path, 0)) { Fail(S_TERMINAL_DIRECTORY_ERROR, COMMAND_FAILURE); return; }
  total = c->counts[0];
  for (at = 0; at < total; ++at) {
    if (ModEntry(at, c->entry)) { Fail(S_TERMINAL_ENTRY_ERROR, COMMAND_IO); return; }
    if (c->entry->dir) continue;
    for (i = 0; i < sizeof(module_catalog) / sizeof(module_catalog[0]); ++i) {
      if (!SameName(c->entry->name, module_catalog[i].name)) continue;
      end = PutNumber(line, module_catalog[i].id); *end++ = ' ';
      *PutText(end, module_catalog[i].name) = 0;
      found = 1;
      if (!Print(line)) return;
      break;
    }
  }
  if (!found) Fail(S_TERMINAL_NO_MODULES, COMMAND_FAILURE);
}

unsigned char ModuleMain(TerminalCommandContext* request) {
  c = request->browser;
  Save(1);
  rows = c->rows;
  remaining = rows > LINES ? LINES : rows - 1;
  ModPanel(1 | PANEL_INLINE | PANEL_VIEW); // reading uses the background, without opening the OSK
  ModSelect(0xFF, 0, 0xFF);
  if (request->error) Fail(S_TERMINAL_FILE_ERROR, COMMAND_FAILURE);
  else if (request->command == TERMINAL_LIST) Listing();
  else if (request->command == TERMINAL_MODULES) Modules();
  else if (request->command == TERMINAL_STAT) Stat();
  else if (request->command == TERMINAL_HEX) Hex(request);
  else Text(request);
  state.last_status = cancelled ? COMMAND_CANCELLED : status;
  Save(0);
  ModCaret(0xFF, 0);
  ModPanel(0);
  return 0;
}
