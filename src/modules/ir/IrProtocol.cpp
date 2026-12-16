#include "modules/ir/IrProtocol.h"

namespace boruta {
namespace ir {

namespace {

// Prosty writer timingów z ochroną przed przepełnieniem.
struct Buf {
  uint16_t* o; size_t cap; size_t n = 0;
  void add(uint16_t v) { if (n < cap) o[n++] = v; }
};

// Dodaj `bits` bitów `data` jako pary (mark,space). lsbFirst = kolejność bitów.
void addBits(Buf& b, uint32_t data, int bits,
             uint16_t oneMark, uint16_t oneSpace,
             uint16_t zeroMark, uint16_t zeroSpace, bool lsbFirst) {
  for (int i = 0; i < bits; ++i) {
    int bit = lsbFirst ? ((data >> i) & 1) : ((data >> (bits - 1 - i)) & 1);
    if (bit) { b.add(oneMark); b.add(oneSpace); }
    else     { b.add(zeroMark); b.add(zeroSpace); }
  }
}

// --- NEC / Samsung (ten sam bit-cell: mark 560, space 560/1690) ---
void buildNecFamily(Buf& b, uint16_t hdrMark, uint16_t hdrSpace, uint32_t data32, bool lsbFirst) {
  b.add(hdrMark); b.add(hdrSpace);
  addBits(b, data32, 32, 560, 1690, 560, 560, lsbFirst);
  b.add(560);   // trailer mark
}

// --- SIRC (Sony) ---
void buildSirc(Buf& b, uint16_t cmd7, uint32_t addrBits, int addrLen) {
  b.add(2400); b.add(600);                       // header
  // NB: nie nazywać 'bit' — Arduino.h ma makro bit(b).
  auto pulse = [&](int v) {
    if (v) { b.add(1200); b.add(600); } else { b.add(600); b.add(600); }
  };
  for (int i = 0; i < 7; ++i)       pulse((cmd7 >> i) & 1);         // 7-bit command, LSB first
  for (int i = 0; i < addrLen; ++i) pulse((addrBits >> i) & 1);     // address (+ ext), LSB first
}

// --- RC5 (Manchester, half-bit 889µs) ---
// '1' = space + mark; '0' = mark + space. Scala równe sąsiednie poziomy w czasy.
void buildRc5(Buf& b, uint8_t addr5, uint8_t cmd6) {
  constexpr uint16_t H = 889;
  bool lvl[28]; int ln = 0;
  auto emit = [&](int v) {
    if (v) { lvl[ln++] = false; lvl[ln++] = true; }
    else   { lvl[ln++] = true;  lvl[ln++] = false; }
  };
  emit(1); emit(1); emit(0);                      // S1, S2, toggle(0)
  for (int i = 4; i >= 0; --i) emit((addr5 >> i) & 1);  // 5-bit addr MSB first
  for (int i = 5; i >= 0; --i) emit((cmd6 >> i) & 1);   // 6-bit cmd  MSB first

  int start = (ln > 0 && !lvl[0]) ? 1 : 0;        // odrzuć wiodący space (idle)
  int i = start;
  while (i < ln) {
    int j = i; while (j < ln && lvl[j] == lvl[i]) ++j;
    b.add((uint16_t)(H * (j - i)));
    i = j;
  }
}

// --- RC6 mode 0 (Manchester, unit t=444µs; '1' = mark+space, '0' = space+mark) ---
void buildRc6(Buf& b, uint8_t control, uint8_t info) {
  constexpr uint16_t T = 444;
  struct LU { bool lvl; int u; } seq[64]; int sn = 0;
  auto push = [&](bool l, int u) { if (sn < 64) seq[sn++] = {l, u}; };
  push(true, 6); push(false, 2);                  // leader: mark 6t, space 2t
  // NB: nie nazywać 'bit' — Arduino.h ma makro bit(b).
  auto mbit = [&](int v, int hu) {                 // RC6: '1'=mark,space ; '0'=space,mark
    if (v) { push(true, hu); push(false, hu); } else { push(false, hu); push(true, hu); }
  };
  mbit(1, 1);                                      // start bit = 1
  mbit(0, 1); mbit(0, 1); mbit(0, 1);              // mode 000
  mbit(0, 2);                                      // toggle (double length), 0
  for (int i = 7; i >= 0; --i) mbit((control >> i) & 1, 1);  // control (MSB first)
  for (int i = 7; i >= 0; --i) mbit((info >> i) & 1, 1);     // info (MSB first)

  int i = 0;                                       // scal równe sąsiednie poziomy
  while (i < sn) {
    int j = i, u = 0;
    while (j < sn && seq[j].lvl == seq[i].lvl) { u += seq[j].u; ++j; }
    b.add((uint16_t)(u * T));
    i = j;
  }
}

// --- Kaseikyo (Panasonic), 48-bit MSB-first ---
void buildKaseikyo(Buf& b, uint64_t val48) {
  b.add(3456); b.add(1728);                        // header
  for (int i = 47; i >= 0; --i) {
    int bit = (val48 >> i) & 1;
    b.add(432); b.add(bit ? 1296 : 432);
  }
  b.add(432);                                      // trailer mark
}

}  // namespace

uint16_t defaultCarrier(uint8_t proto) {
  switch (proto) {
    case P_SIRC12: case P_SIRC15: case P_SIRC20: return 40000;
    case P_RC5: case P_RC6:                       return 36000;
    case P_KASEIKYO:                              return 36700;
    default:                                      return 38000;  // NEC/NECext/Samsung/*32
  }
}

uint8_t defaultRepeats(uint8_t proto) {
  switch (proto) {
    case P_SIRC12: case P_SIRC15: case P_SIRC20: return 3;   // Sony wymaga ~3x
    default:                                     return 2;
  }
}

size_t buildFrame(const TvCode& c, uint16_t* out, size_t cap) {
  Buf b{out, cap, 0};
  switch (c.proto) {
    case P_NEC: {
      uint32_t a = c.addr & 0xFF;
      uint32_t d = a | ((~a & 0xFF) << 8) | ((uint32_t)(c.cmd & 0xFF) << 16) |
                   ((uint32_t)(~c.cmd & 0xFF) << 24);
      buildNecFamily(b, 9000, 4500, d, /*lsbFirst=*/true);
      break;
    }
    case P_NECEXT: {
      b.add(9000); b.add(4500);
      addBits(b, c.addr & 0xFFFF, 16, 560, 1690, 560, 560, true);
      uint32_t d = (c.cmd & 0xFF) | ((~c.cmd & 0xFF) << 8);
      addBits(b, d, 16, 560, 1690, 560, 560, true);
      b.add(560);
      break;
    }
    case P_SAMSUNG: {
      uint32_t a = c.addr & 0xFF;
      uint32_t d = a | (a << 8) | ((uint32_t)(c.cmd & 0xFF) << 16) |
                   ((uint32_t)(~c.cmd & 0xFF) << 24);
      buildNecFamily(b, 4500, 4500, d, /*lsbFirst=*/true);
      break;
    }
    case P_NEC32:     buildNecFamily(b, 9000, 4500, c.addr, /*lsbFirst=*/false); break;
    case P_SAMSUNG32: buildNecFamily(b, 4500, 4500, c.addr, /*lsbFirst=*/false); break;
    case P_SIRC12: buildSirc(b, c.cmd & 0x7F, c.addr & 0x1F, 5);  break;
    case P_SIRC15: buildSirc(b, c.cmd & 0x7F, c.addr & 0xFF, 8);  break;
    case P_SIRC20: buildSirc(b, c.cmd & 0x7F, c.addr & 0x1FFF, 13); break;  // 5 addr + 8 ext
    case P_RC5:    buildRc5(b, c.addr & 0x1F, c.cmd & 0x3F);       break;
    case P_RC6:    buildRc6(b, c.addr & 0xFF, c.cmd & 0xFF);       break;
    case P_KASEIKYO: buildKaseikyo(b, ((uint64_t)c.addr << 16) | c.cmd); break;
    default: return 0;
  }
  return b.n;
}

}  // namespace ir
}  // namespace boruta
