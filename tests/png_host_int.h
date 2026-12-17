// tests/test_png_doc.py's modules: the C library's headers first, then 16-bit ints, like SDCC's
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <setjmp.h>
#include <sys/stat.h>
#define int short
