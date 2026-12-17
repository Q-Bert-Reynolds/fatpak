// CRC-32 (png.h): PNGLOAD.MOD checks chunks with it, PNGSAVE.MOD writes them.
#include "png.h"

GitU32 png_crc;

static const GitU32 crc_nibbles[16] = {
  0x00000000UL, 0x1DB71064UL, 0x3B6E20C8UL, 0x26D930ACUL, 0x76DC4190UL, 0x6B6B51F4UL, 0x4DB26158UL, 0x5005713CUL,
  0xEDB88320UL, 0xF00F9344UL, 0xD6D6A3E8UL, 0xCB61B38CUL, 0x9B64C2B0UL, 0x86D3D2D4UL, 0xA00AE278UL, 0xBDBDF21CUL};

void PngCrc(unsigned char byte) {
  png_crc ^= byte;
  png_crc = (png_crc >> 4) ^ crc_nibbles[(unsigned char)png_crc & 15];
  png_crc = (png_crc >> 4) ^ crc_nibbles[(unsigned char)png_crc & 15];
}

