#ifndef FATPAK_TERMINAL_SAY_H
#define FATPAK_TERMINAL_SAY_H
// A localized row (strings.csv): one call instead of a literal and two calls at each use.
// Per page; after terminal_console.h.
static void Say(unsigned int id) { ModString(line, id); Print(line); }
#endif
