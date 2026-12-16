// TvCodes.h — wbudowana baza kodów "power" dla TV-B-Gone.
//
// Kolejność = wg popularności (sweep idzie po tabeli: najpierw najczęstsze marki).
// Warstwy:
//  (1) MAJORY (globalne, ALL) — pewne/publikowane kody w poprawnych protokołach.
//  (2) EU — protokoły europejskie (RC5/RC6, m.in. Philips i marki na RC5).
//  (3) US — kandydaci NEC spotykani na rynku US.
//  (4) SPRAY NEC/NECext (ALL) — systematyczny zestaw (customer × power-cmd) dla setek
//      budżetowych/OEM TV (metoda jak w TV-B-Gone: „psikamy" typowe kody power).
//
// UWAGA: kody IR są w praktyce w większości NIEzależne od regionu (Samsung to Samsung
// wszędzie). Tag regionu to tylko wskazówka/skrócenie sweepu — ALL (domyślny) zaleca się
// jako najpełniejszy. Majory są zweryfikowane/publikowane; spray to kandydaci. Kalibracja
// na realnych TV mile widziana. Rozszerzanie bez rekompilacji: SD `/boruta/ir/codes.csv`
// (proto,carrierHz,addrHex,cmdHex,region; proto 0=NEC 1=NECext 2=Samsung 3..5=SIRC
// 6=RC5 7=RC6 8=NEC32 9=Samsung32 10=Kaseikyo).
//
// region: 0 = globalny, 1 = EU, 2 = US.
#pragma once

#include "modules/ir/IrProtocol.h"

namespace boruta {
namespace ir {

enum Region : uint8_t { REG_ALL = 0, REG_EU = 1, REG_US = 2 };

struct TvEntry {
  const char* brand;
  uint8_t  proto;
  uint16_t carrier;   // 0 => domyślna dla protokołu
  uint32_t addr;
  uint16_t cmd;
  uint8_t  region;
};

static const TvEntry kTvCodes[] = {
  // ================= MAJORY (globalne, zweryfikowane/publikowane) =================
  // brand            proto         carr addr          cmd     region
  { "Samsung",        P_SAMSUNG,    0,   0x07,         0x02,   REG_ALL },
  { "Samsung tgl",    P_SAMSUNG32,  0,   0xE0E040BF,   0,      REG_ALL },
  { "Samsung off",    P_SAMSUNG32,  0,   0xE0E019E6,   0,      REG_ALL },
  { "LG",             P_NEC,        0,   0x04,         0x08,   REG_ALL },
  { "LG (full)",      P_NEC32,      0,   0x20DF10EF,   0,      REG_ALL },
  { "TCL",            P_NEC32,      0,   0x57E318E7,   0,      REG_ALL },
  { "Hisense tgl",    P_NEC32,      0,   0x04FB708F,   0,      REG_ALL },
  { "Hisense off",    P_NEC32,      0,   0x04FB728D,   0,      REG_ALL },
  { "Sony 12b",       P_SIRC12,     0,   0x01,         0x15,   REG_ALL },
  { "Sony 15b",       P_SIRC15,     0,   0x01,         0x15,   REG_ALL },
  { "Sony 20b",       P_SIRC20,     0,   0x01,         0x15,   REG_ALL },
  { "Panasonic",      P_KASEIKYO,   0,   0x40040100,   0xBCBD, REG_ALL },
  { "Toshiba",        P_NEC,        0,   0x40,         0x12,   REG_ALL },
  { "Toshiba (full)", P_NEC32,      0,   0x02FD48B7,   0,      REG_ALL },
  { "Sharp",          P_NECEXT,     0,   0x0505,       0x48,   REG_ALL },

  // ================= RC6 / Kaseikyo (Philips nowsze / Panasonic) =================
  // Enkodery RC6 (Manchester mode0) i Kaseikyo (48-bit) pełne; biegną w sweepie.
  // Philips/RC6 TV są też poza EU -> globalnie. Więcej kodów RC6/Kaseikyo: SD codes.csv.
  { "Philips RC6",    P_RC6,        0,   0x00,         0x0C,   REG_ALL },
  { "Philips RC6 sb", P_RC6,        0,   0x00,         0x0B,   REG_ALL },

  // ================= EU (protokoły europejskie: RC5) =================
  { "Philips RC5",    P_RC5,        0,   0x00,         0x0C,   REG_EU  },
  { "Philips RC5 sb", P_RC5,        0,   0x00,         0x0B,   REG_EU  },
  { "RC5 sys1",       P_RC5,        0,   0x01,         0x0C,   REG_EU  },
  { "Grundig RC5",    P_RC5,        0,   0x00,         0x3F,   REG_EU  },

  // ================= US (kandydaci NEC na rynku US) =================
  { "US NEC a",       P_NEC,        0,   0x00,         0x17,   REG_US  },
  { "US NEC b",       P_NEC,        0,   0x04,         0x08,   REG_US  },
  { "US NEC c",       P_NEC,        0,   0x20,         0x10,   REG_US  },
  { "US NEC d",       P_NEC,        0,   0x10,         0x0D,   REG_US  },
  { "US NEC e",       P_NEC32,      0,   0x57E34AB5,   0,      REG_US  },
  { "US NEC f",       P_NEC,        0,   0x08,         0x0C,   REG_US  },

  // ================= SPRAY NEC (customer × power-command 0x02) =================
  { "NEC 00/02",      P_NEC, 0, 0x00, 0x02, REG_ALL },
  { "NEC 01/02",      P_NEC, 0, 0x01, 0x02, REG_ALL },
  { "NEC 02/02",      P_NEC, 0, 0x02, 0x02, REG_ALL },
  { "NEC 03/02",      P_NEC, 0, 0x03, 0x02, REG_ALL },
  { "NEC 04/02",      P_NEC, 0, 0x04, 0x02, REG_ALL },
  { "NEC 05/02",      P_NEC, 0, 0x05, 0x02, REG_ALL },
  { "NEC 06/02",      P_NEC, 0, 0x06, 0x02, REG_ALL },
  { "NEC 07/02",      P_NEC, 0, 0x07, 0x02, REG_ALL },
  { "NEC 08/02",      P_NEC, 0, 0x08, 0x02, REG_ALL },
  { "NEC 0A/02",      P_NEC, 0, 0x0A, 0x02, REG_ALL },
  { "NEC 0C/02",      P_NEC, 0, 0x0C, 0x02, REG_ALL },
  { "NEC 0F/02",      P_NEC, 0, 0x0F, 0x02, REG_ALL },
  { "NEC 10/02",      P_NEC, 0, 0x10, 0x02, REG_ALL },
  { "NEC 14/02",      P_NEC, 0, 0x14, 0x02, REG_ALL },
  { "NEC 20/02",      P_NEC, 0, 0x20, 0x02, REG_ALL },
  { "NEC 30/02",      P_NEC, 0, 0x30, 0x02, REG_ALL },
  { "NEC 40/02",      P_NEC, 0, 0x40, 0x02, REG_ALL },
  { "NEC 50/02",      P_NEC, 0, 0x50, 0x02, REG_ALL },
  { "NEC 80/02",      P_NEC, 0, 0x80, 0x02, REG_ALL },
  { "NEC 87/02",      P_NEC, 0, 0x87, 0x02, REG_ALL },
  { "NEC BF/02",      P_NEC, 0, 0xBF, 0x02, REG_ALL },
  { "NEC C0/02",      P_NEC, 0, 0xC0, 0x02, REG_ALL },
  { "NEC DF/02",      P_NEC, 0, 0xDF, 0x02, REG_ALL },
  { "NEC E0/02",      P_NEC, 0, 0xE0, 0x02, REG_ALL },

  // ================= SPRAY NEC (power-command 0x08) =================
  { "NEC 00/08",      P_NEC, 0, 0x00, 0x08, REG_ALL },
  { "NEC 01/08",      P_NEC, 0, 0x01, 0x08, REG_ALL },
  { "NEC 08/08",      P_NEC, 0, 0x08, 0x08, REG_ALL },
  { "NEC 10/08",      P_NEC, 0, 0x10, 0x08, REG_ALL },
  { "NEC 20/08",      P_NEC, 0, 0x20, 0x08, REG_ALL },
  { "NEC 40/08",      P_NEC, 0, 0x40, 0x08, REG_ALL },
  { "NEC 80/08",      P_NEC, 0, 0x80, 0x08, REG_ALL },

  // ================= SPRAY NEC (power-command 0x0C) =================
  { "NEC 00/0C",      P_NEC, 0, 0x00, 0x0C, REG_ALL },
  { "NEC 04/0C",      P_NEC, 0, 0x04, 0x0C, REG_ALL },
  { "NEC 08/0C",      P_NEC, 0, 0x08, 0x0C, REG_ALL },
  { "NEC 10/0C",      P_NEC, 0, 0x10, 0x0C, REG_ALL },
  { "NEC 40/0C",      P_NEC, 0, 0x40, 0x0C, REG_ALL },

  // ================= SPRAY NEC (power-command 0x12 / 0x45 / 0x48 / 0x10) =================
  { "NEC 00/12",      P_NEC, 0, 0x00, 0x12, REG_ALL },
  { "NEC 08/12",      P_NEC, 0, 0x08, 0x12, REG_ALL },
  { "NEC 20/12",      P_NEC, 0, 0x20, 0x12, REG_ALL },
  { "NEC 80/12",      P_NEC, 0, 0x80, 0x12, REG_ALL },
  { "NEC 00/45",      P_NEC, 0, 0x00, 0x45, REG_ALL },
  { "NEC 04/45",      P_NEC, 0, 0x04, 0x45, REG_ALL },
  { "NEC 00/48",      P_NEC, 0, 0x00, 0x48, REG_ALL },
  { "NEC 40/48",      P_NEC, 0, 0x40, 0x48, REG_ALL },
  { "NEC 00/10",      P_NEC, 0, 0x00, 0x10, REG_ALL },
  { "NEC 20/10",      P_NEC, 0, 0x20, 0x10, REG_ALL },

  // ================= SPRAY NECext (16-bit customer) =================
  { "NECx 20DF/08",   P_NECEXT, 0, 0x20DF, 0x08, REG_ALL },
  { "NECx 00FF/02",   P_NECEXT, 0, 0x00FF, 0x02, REG_ALL },
  { "NECx 40BF/02",   P_NECEXT, 0, 0x40BF, 0x02, REG_ALL },
  { "NECx 807F/02",   P_NECEXT, 0, 0x807F, 0x02, REG_ALL },
  { "NECx DF20/02",   P_NECEXT, 0, 0xDF20, 0x02, REG_ALL },
  { "NECx 10EF/02",   P_NECEXT, 0, 0x10EF, 0x02, REG_ALL },
  { "NECx FB04/02",   P_NECEXT, 0, 0xFB04, 0x02, REG_ALL },
  { "NECx 1CE3/08",   P_NECEXT, 0, 0x1CE3, 0x08, REG_ALL },

  // ================= Sony dodatkowe device =================
  { "Sony d16",       P_SIRC12, 0, 0x10, 0x15, REG_ALL },
  { "Sony d04",       P_SIRC12, 0, 0x04, 0x15, REG_ALL },
};

constexpr size_t kTvCodeCount = sizeof(kTvCodes) / sizeof(kTvCodes[0]);

}  // namespace ir
}  // namespace boruta
