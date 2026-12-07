// Copy module strings before mapping ordinary code. No document is edited here.
#include "text_buffer.h"

static unsigned char ClipboardData(unsigned char write, char* text, unsigned char capacity) {
  unsigned int length;
  unsigned char i;
  if (write) {
    tb_ClipStart();
    for (i = 0; i < capacity; ++i) if (!tb_ClipChar(text[i])) return 0xFF;
    return capacity;
  }
  length = tb_ClipLength();
  if (length > capacity) return 0xFF;
  for (i = 0; i < length; ++i) text[i] = tb_ClipGet(i);
  return (unsigned char)length;
}

unsigned char ModuleAPIClipboard(unsigned char write, char* text, unsigned char capacity) {
  char copy[40];
  unsigned char i, result, low, high;
  if (capacity > sizeof(copy)) return 0xFF;
  if (write) for (i = 0; i < capacity; ++i) copy[i] = text[i];
  low = *(volatile unsigned char*)0xBD02;
  high = *(volatile unsigned char*)0xBD03;
  *(volatile unsigned char*)0xBD03 = TB_PSRAM_HIGH;
  result = ClipboardData(write, copy, capacity);
  *(volatile unsigned char*)0xBD03 = high;
  *(volatile unsigned char*)0xBD02 = low;
  if (!write && result != 0xFF) for (i = 0; i < result; ++i) text[i] = copy[i];
  return result;
}
