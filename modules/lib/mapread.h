#ifndef FATPAK_MODULE_MAPREAD_H
#define FATPAK_MODULE_MAPREAD_H
// Reading text into the map editor's document (mapdoc.h): MAPLOAD.MOD's map and MAPIMG.MOD's
// map_stamps.gbstamp, a line at a time from a file read whole into MAP_CHK (MapRead's scratch), and the
// strings kept once (a hash table at MAP_HASH: a field naming a stamp or a chunk is the same ref as that one's
// own name). The document's state is theirs too.
#include "mapdoc.h"

#define MAP_READ_TABLES (MAP_CHK + MAP_CHK_BLOCKS - 2) // MAP_CHK's last 2 blocks aren't read into (MAPIMG.MOD's)

extern MapDoc doc;         // at MAP_DOC while neither runs
extern char line[256];     // the line read (or a string, MAPIMG.MOD's Text), NUL ended
extern unsigned char len;  // its length
extern unsigned char ended; // it ended in LF
extern unsigned int crs;    // lines that ended CR LF
extern unsigned int number; // the line's (from 1), 0 when not reading

// a file from the map's folder (or above it) into MAP_CHK, from its start (up to MAP_READ_TABLES); 0 if it was read.
// No name: the size bytes already there (MAPCHUNK.MOD's template)
unsigned char MapLoad(const char* name, unsigned int size);
// the next line into line (len, ended); 0 at the end. A line over 255 characters fails
unsigned char MapReadLine(void);
// n characters from s as a string, its ref: the one there is if it's there (MAP_HASH cleared first: MapHashClear)
unsigned int Intern(const char* s, unsigned char n);
void MapHashClear(void);
// a name's character
unsigned char IsName(char c);
// which of a NUL separated list (ending in an empty one) the n characters at s are, or 0xFF
unsigned char Which(const char* list, const char* s, unsigned char n);
// a box until a key: id (with the line's number first if it's not 0), then leaves the module, the view closed
void Fail(unsigned int id);
#endif
