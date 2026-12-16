// RfidMifare.h — wspólne pomocniki MIFARE Classic dla modułów zapisu (#5/#6/#7).
#pragma once

#include <Arduino.h>

namespace boruta {
namespace rfid {

// Adresowanie sektorów (1K: 16×4 bloki; 4K: +8 sektorów po 16).
inline int secFirstBlock(int s) { return s < 32 ? s * 4 : 128 + (s - 32) * 16; }
inline int secBlocks(int s)     { return s < 32 ? 4 : 16; }
inline int secTrailer(int s)    { return secFirstBlock(s) + secBlocks(s) - 1; }

// Odwrotnie: blok -> sektor / czy blok to trailer (ostatni w sektorze).
inline int  blockSector(int block)    { return block < 128 ? block / 4 : 32 + (block - 128) / 16; }
inline bool blockIsTrailer(int block) { return block < 128 ? (block % 4) == 3 : ((block - 128) % 16) == 15; }

// Fabryczny trailer: KeyA=FF..FF, AccessBits=FF 07 80 69 (transport), KeyB=FF..FF.
static const uint8_t kDefaultTrailer[16] = {
  0xFF,0xFF,0xFF,0xFF,0xFF,0xFF, 0xFF,0x07,0x80,0x69, 0xFF,0xFF,0xFF,0xFF,0xFF,0xFF
};

// Zbuduj blok 0 (manufacturer) z 4-bajtowego UID: UID + BCC + SAK + ATQA + zera.
inline void buildBlock0(const uint8_t uid[4], uint8_t out[16], uint8_t sak = 0x08) {
  for (int i = 0; i < 4; ++i) out[i] = uid[i];
  out[4] = uid[0] ^ uid[1] ^ uid[2] ^ uid[3];    // BCC
  out[5] = sak;
  out[6] = 0x04; out[7] = 0x00;                  // ATQA
  for (int i = 8; i < 16; ++i) out[i] = 0x00;
}

}  // namespace rfid
}  // namespace boruta
