// modules/git/git_inflate.c against zlib's own output (Python's zlib: every level and strategy, so
// stored, fixed and dynamic blocks and long distances) and objects desktop Git wrote; damaged,
// truncated and over-long streams stop cleanly. Needs python3 and git.
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../modules/git/git_inflate.h"

#define LIMIT 400000
static unsigned char input[LIMIT], output[LIMIT];
static size_t input_size, input_at, output_size, output_limit;
#define STOP_TRUNCATED 3
#define STOP_TOO_LONG 4

GitInflateTables git_inflate_tables;
unsigned char GitInByte(void) {
  if (input_at < input_size) return input[input_at++];
  git_inflate_error = STOP_TRUNCATED;
  return 0;
}
void GitOutByte(unsigned char byte) {
  if (output_size == output_limit) { git_inflate_error = STOP_TOO_LONG; return; }
  output[output_size++] = byte;
}
unsigned char GitOutBack(unsigned int distance) {
  assert(distance >= 1 && distance <= 32768 && distance <= output_size);
  return output[output_size - distance];
}

static char folder[] = "/tmp/fatpak-git-inflate-XXXXXX";
static void Run(const char* command, char* out, size_t size) {
  FILE* p = popen(command, "r");
  size_t n;
  assert(p);
  n = fread(out, 1, size - 1, p);
  out[n] = 0;
  while (n && out[n - 1] == '\n') out[--n] = 0;
  assert(pclose(p) == 0);
}
static size_t Load(const char* path, unsigned char* data) {
  FILE* f = fopen(path, "rb");
  size_t n;
  assert(f);
  n = fread(data, 1, LIMIT, f);
  assert(n < LIMIT);
  fclose(f);
  return n;
}
static unsigned char Inflate(size_t limit, GitU32* size) {
  input_at = 0;
  output_size = 0;
  output_limit = limit;
  return GitInflate(size);
}

// The sample, compressed by zlib at a level and strategy, inflates back to it.
static void TestZlib(void) {
  static const char* const samples[] = {"empty", "one", "text", "random", "runs", "big"};
  static const char* const settings[] = {"0", "1", "6", "9", "9, strategy=zlib.Z_FIXED", "6, strategy=zlib.Z_HUFFMAN_ONLY",
    "6, strategy=zlib.Z_RLE", "9, wbits=9"};
  static unsigned char original[LIMIT];
  char command[2048], out[64], path[300];
  unsigned int s, k;
  size_t n;
  GitU32 size;
  for (s = 0; s < sizeof(samples) / sizeof(samples[0]); ++s) {
    snprintf(path, sizeof(path), "%s/%s", folder, samples[s]);
    // big: 200 KB of this project's sources, which repeat across the whole 32 KiB window.
    snprintf(command, sizeof(command), "python3 -c \"import random,glob\nr=random.Random(7)\nd={'empty':b'','one':b'x',"
      "'text':open('modules/git/git_inflate.c','rb').read(),'random':bytes(r.getrandbits(8) for _ in range(70000)),"
      "'runs':b''.join(bytes([r.getrandbits(8)])*r.randint(1,300) for _ in range(800)),"
      "'big':b''.join(open(f,'rb').read() for f in sorted(glob.glob('modules/terminal/*.[ch]')))[:200000]}['%s']\n"
      "open('%s','wb').write(d)\" && echo ok", samples[s], path);
    Run(command, out, sizeof(out));
    n = Load(path, original);
    for (k = 0; k < sizeof(settings) / sizeof(settings[0]); ++k) {
      snprintf(command, sizeof(command), "python3 -c \"import zlib\nc=zlib.compressobj(%s)\n"
        "open('%s.z','wb').write(c.compress(open('%s','rb').read())+c.flush())\" && echo ok", settings[k], path, path);
      Run(command, out, sizeof(out));
      snprintf(command, sizeof(command), "%s.z", path);
      input_size = Load(command, input);
      { unsigned char r = Inflate(LIMIT, &size); if (r) fprintf(stderr, "%s %s: %u after %zu in, %zu out\n", samples[s], settings[k], r, input_at, output_size); assert(!r); }
      assert(size == n && output_size == n && !memcmp(output, original, n) && input_at == input_size);
    }
  }
}

// Desktop Git's loose objects: the header, the bytes, and the ID that names the file.
static void TestGitObjects(void) {
  static const char* const files[] = {"modules/git/git_core.c", "notes/TERMINAL.md", "bin/GBCOS.BIN"};
  char command[1024], id[64], path[300], hex[GIT_HEX_SIZE + 1];
  unsigned char hash[GIT_ID_SIZE];
  unsigned int i;
  GitU32 size;
  GitSha1 s;
  snprintf(command, sizeof(command), "git init -q '%s/repo' && echo ok", folder);
  Run(command, id, sizeof(id));
  for (i = 0; i < sizeof(files) / sizeof(files[0]); ++i) {
    snprintf(command, sizeof(command), "git --git-dir='%s/repo/.git' hash-object -w '%s'", folder, files[i]);
    Run(command, id, sizeof(id));
    snprintf(path, sizeof(path), "%s/repo/.git/objects/%.2s/%s", folder, id, id + 2);
    input_size = Load(path, input);
    assert(Inflate(LIMIT, &size) == GIT_INFLATE_OK);
    assert(!memcmp(output, "blob ", 5) && strlen((char*)output) + 1 < output_size);
    GitSha1Start(&s);
    GitSha1Add(&s, output, (unsigned int)output_size);
    GitSha1End(&s, hash);
    GitHex(hex, hash);
    assert(!strcmp(hex, id));
  }
}

// Damage stops it: a flipped bit (bad data or the checksum), a cut stream (the caller's stop),
// output over the caller's limit, and headers that aren't Git's zlib.
static void TestDamage(void) {
  static unsigned char good[LIMIT], expected[LIMIT];
  size_t good_size, expected_size, i;
  unsigned char result;
  unsigned int bad = 0, check = 0;
  GitU32 size;
  char path[300];
  snprintf(path, sizeof(path), "%s/text.z", folder); // level 9 of the last setting run: wbits=9
  good_size = Load(path, good);
  memcpy(input, good, good_size);
  input_size = good_size;
  assert(Inflate(LIMIT, &size) == GIT_INFLATE_OK);
  expected_size = output_size;
  memcpy(expected, output, expected_size);
  for (i = 2; i < good_size; ++i) {
    memcpy(input, good, good_size);
    input_size = good_size;
    input[i] ^= (unsigned char)(1 << (i & 7));
    result = Inflate(LIMIT, &size);
    if (result == GIT_INFLATE_OK) { // a different encoding of the same bytes (a distance into a run, padding)
      assert(output_size == expected_size && !memcmp(output, expected, expected_size));
      continue;
    }
    if (result == GIT_INFLATE_BAD) ++bad;
    else if (result == GIT_INFLATE_CHECK) ++check;
    else assert(result == STOP_TRUNCATED || result == STOP_TOO_LONG);
  }
  assert(bad && check);
  memcpy(input, good, good_size);
  for (i = 0; i < good_size; i += 97) {
    input_size = i;
    assert(Inflate(LIMIT, &size) == STOP_TRUNCATED);
  }
  input_size = good_size;
  assert(Inflate(100, &size) == STOP_TOO_LONG && output_size == 100);
  input[0] = 0x79; // not deflate
  assert(Inflate(LIMIT, &size) == GIT_INFLATE_BAD);
  input[0] = 0x78; input[1] = 0x20; // a preset dictionary (0x7820 is a multiple of 31)
  assert(Inflate(LIMIT, &size) == GIT_INFLATE_BAD);
  input[0] = 0x78; input[1] = 0x9D; // not a multiple of 31
  assert(Inflate(LIMIT, &size) == GIT_INFLATE_BAD);
  // A stored block whose length check is wrong, and a reserved block type.
  memcpy(input, "\x78\x01\x01\x05\x00\xfb\xff", 7);
  input_size = 7;
  assert(Inflate(LIMIT, &size) == GIT_INFLATE_BAD);
  memcpy(input, "\x78\x01\x07", 3);
  input_size = 3;
  assert(Inflate(LIMIT, &size) == GIT_INFLATE_BAD);
  // A distance before the first byte (fixed block: length 3 at distance 1 with nothing out).
  memcpy(input, "\x78\x01\x03\x02\x00", 5);
  input_size = 5;
  assert(Inflate(LIMIT, &size) == GIT_INFLATE_BAD);
}

int main(void) {
  char command[400];
  assert(mkdtemp(folder));
  TestZlib();
  TestGitObjects();
  TestDamage();
  snprintf(command, sizeof(command), "rm -rf '%s'", folder);
  assert(!system(command));
  printf("Git inflate: zlib's levels and strategies, desktop Git's objects, damaged and cut streams passed\n");
  return 0;
}
