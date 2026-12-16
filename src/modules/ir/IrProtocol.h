// IrProtocol.h — własny koder ramek IR (bez zależności). Buduje tablicę timingów
// mark/space (µs, naprzemiennie od mark) z opisu kodu, do wysłania Hal::irSendRaw.
//
// Protokoły: addr/cmd (standardowe) + raw (pełna wartość z publikowanych baz):
//   NEC, NECext, Samsung    — addr8/16 + cmd8
//   SIRC12/15/20 (Sony)     — cmd7 + addr(5/8/13), 3x
//   RC5 (Philips/EU)        — sys5 + cmd6, Manchester
//   RC6 (Philips nowsze)    — control8 + info8, mode0
//   NEC32 / SAMSUNG32       — pełna 32-bit wartość (MSB-first) z bazy (np. 0x20DF10EF)
//   KASEIKYO (Panasonic)    — pełna 48-bit = (addr<<16)|cmd (MSB-first)
#pragma once

#include <Arduino.h>
#include <cstddef>

namespace boruta {
namespace ir {

enum Proto : uint8_t {
  P_NEC = 0,    // addr8 + ~addr8 + cmd8 + ~cmd8, 38k
  P_NECEXT,     // addr16 + cmd8 + ~cmd8, 38k
  P_SAMSUNG,    // header 4500/4500, addr8 x2 + cmd8 + ~cmd8, 38k
  P_SIRC12,     // Sony: cmd7 + addr5, 40k, 3x
  P_SIRC15,     // Sony: cmd7 + addr8, 40k, 3x
  P_SIRC20,     // Sony: cmd7 + addr5 + ext8, 40k, 3x
  P_RC5,        // Philips: Manchester 14-bit, 36k
  P_RC6,        // Philips: Manchester mode0, 36k (control8 + info8)
  P_NEC32,      // pełna 32-bit NEC (MSB-first) — addr trzyma wartość, cmd ignorowane
  P_SAMSUNG32,  // pełna 32-bit Samsung (MSB-first) — addr trzyma wartość
  P_KASEIKYO,   // Panasonic: 48-bit = (addr<<16)|cmd, MSB-first, 36.7k
  P_COUNT
};

// Jeden kod „power" dla danej marki/wariantu.
struct TvCode {
  uint8_t  proto;     // Proto
  uint16_t carrier;   // Hz nośnej (0 => domyślna dla protokołu)
  uint32_t addr;      // adres/urządzenie — lub pełna wartość dla NEC32/SAMSUNG32/KASEIKYO(hi)
  uint16_t cmd;       // komenda (power) — lub dolne 16 bitów dla KASEIKYO
};

// Domyślna nośna dla protokołu (gdy TvCode.carrier == 0).
uint16_t defaultCarrier(uint8_t proto);

// Ile razy wysłać ramkę w jednej próbie (Sony wymaga ~3).
uint8_t defaultRepeats(uint8_t proto);

// Zbuduj ramkę do out[cap]; zwraca liczbę wpisanych timingów (0 gdy proto nieznany
// lub bufor za mały). Zalecane cap >= 200.
size_t buildFrame(const TvCode& c, uint16_t* out, size_t cap);

}  // namespace ir
}  // namespace boruta
