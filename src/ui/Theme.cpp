#include "ui/Theme.h"

namespace boruta {
namespace theme {

void applyTheme(int id) {
  switch (id) {
    case TH_Amber:                                  // mono bursztyn na czerni
      BG=0x0000; FG=0xFD80; DIM=0x82C0; ACCENT=0xFE00; WARN=0xFFE0; DANGER=0xF800; OK=0xFD80; BARBG=0x20C0; break;
    case TH_Phosphor:                               // zielony terminal
      BG=0x0000; FG=0x07E0; DIM=0x0320; ACCENT=0x07F6; WARN=0xFFE0; DANGER=0xF800; OK=0x07E0; BARBG=0x0100; break;
    case TH_Nord:                                   // stonowany ciemny (polar night + frost)
      BG=0x29A8; FG=0xEF7E; DIM=0x4AAD; ACCENT=0x8E1A; WARN=0xEE51; DANGER=0xBB0D; OK=0xA5F1; BARBG=0x3A0A; break;
    case TH_Light:                                  // jasny
      BG=0xFFFF; FG=0x0000; DIM=0x8410; ACCENT=0x001F; WARN=0xFC00; DANGER=0xF800; OK=0x0400; BARBG=0xCE59; break;
    case TH_Red:                                    // czarny + czerwony
      BG=0x0000; FG=0xFFFF; DIM=0x8410; ACCENT=0xF800; WARN=0xFD20; DANGER=0xF800; OK=0x07E0; BARBG=0x3000; break;
    case TH_Cyber:                                  // cyberpunk: neon na ciemnym fiolecie
      // BG #0D0221 ciemny fiolet, FG biel z cyan tintem, ACCENT neon cyan #05D9E8,
      // DANGER hot magenta #FF2A6D, OK neon mint #00FF9F, WARN neon żółty, DIM lawenda.
      BG=0x0804; FG=0xEFBF; DIM=0x6AD1; ACCENT=0x06DD; WARN=0xFFE0; DANGER=0xF94D; OK=0x07F3; BARBG=0x2088; break;
    default:                                        // TH_Boruta — czarny + cyan
      BG=0x0000; FG=0xFFFF; DIM=0x8410; ACCENT=0x07FF; WARN=0xFD20; DANGER=0xF800; OK=0x07E0; BARBG=0x18E3; break;
  }
}

const char* themeName(int id) {
  switch (id) {
    case TH_Amber:    return "Amber";
    case TH_Phosphor: return "Phosphor";
    case TH_Nord:     return "Nord";
    case TH_Light:    return "Light";
    case TH_Red:      return "Redteam";
    case TH_Cyber:    return "Cyberpunk";
    default:          return "Boruta";
  }
}

}  // namespace theme
}  // namespace boruta
