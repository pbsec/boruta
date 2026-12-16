// Theme.h — paleta i metryki UI. Kolory są RUNTIME (ustawiane przez applyTheme),
// więc wybór motywu w Ustawieniach zmienia je globalnie bez ruszania modułów.
#pragma once

#include <M5GFX.h>

namespace boruta {
namespace theme {

// Kolory (C++17 inline variables — jedna definicja, modyfikowalne przez applyTheme).
inline uint16_t BG      = 0x0000;
inline uint16_t FG      = 0xFFFF;
inline uint16_t DIM     = 0x8410;
inline uint16_t ACCENT  = 0x07FF;
inline uint16_t WARN    = 0xFD20;
inline uint16_t DANGER  = 0xF800;
inline uint16_t OK      = 0x07E0;
inline uint16_t BARBG   = 0x18E3;

// Metryki (stałe).
constexpr int STATUS_H = 14;
constexpr int FOOTER_H = 12;
constexpr int ROW_H    = 16;

// Motywy.
enum ThemeId {
  TH_Boruta = 0,   // czarny + cyan (domyślny)
  TH_Amber,        // mono bursztyn
  TH_Phosphor,     // zielony terminal
  TH_Nord,         // stonowany ciemny
  TH_Light,        // jasny
  TH_Red,          // czarny + czerwony
  TH_Cyber,        // cyberpunk: ciemny fiolet + neon cyan/magenta
  TH_COUNT
};

void applyTheme(int id);
const char* themeName(int id);

}  // namespace theme
}  // namespace boruta
