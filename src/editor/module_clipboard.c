// A module's text to or from the editor's clipboard. The clipboard's routines are resident (no
// page code maps over the module's RAM), so the module's buffer is used in place, any length.
#include "text_buffer.h"

unsigned char ModuleAPIClipboard(unsigned char write, char* text, unsigned char capacity) {
  unsigned int length;
  unsigned char i, result = capacity, low, high;
  low = *(volatile unsigned char*)0xBD02;
  high = *(volatile unsigned char*)0xBD03;
  *(volatile unsigned char*)0xBD03 = TB_PSRAM_HIGH;
  if (write) {
    tb_ClipStart();
    for (i = 0; i < capacity; ++i) if (!tb_ClipChar(text[i])) { result = 0xFF; break; }
  }
  else {
    length = tb_ClipLength();
    if (length > capacity) result = 0xFF;
    else for (result = 0; result < length; ++result) text[result] = tb_ClipGet(result);
  }
  *(volatile unsigned char*)0xBD03 = high;
  *(volatile unsigned char*)0xBD02 = low;
  return result;
}
