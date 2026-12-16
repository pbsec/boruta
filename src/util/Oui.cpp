#include "util/Oui.h"

#include "core/i18n.h"        // tr() dla etykiet (losowy)/(nieznany)
#include "util/oui_table.h"   // kFlashTable / kFlashCount (posortowane po prefiksie)

namespace boruta {
namespace oui {

const char* lookup(const uint8_t* mac) {
  uint32_t p = ((uint32_t)mac[0] << 16) | ((uint32_t)mac[1] << 8) | mac[2];

  // binary search po wbudowanej tablicy (flash)
  int lo = 0, hi = kFlashCount;
  while (lo < hi) {
    int mid = (lo + hi) / 2;
    uint32_t q = kFlashTable[mid].prefix;
    if (q == p) return kFlashTable[mid].vendor;
    if (q < p) lo = mid + 1; else hi = mid;
  }

  // tr() zwraca wskaźnik na stały literał z mapy (EN/PL) — bezpieczny do zwrócenia.
  if (mac[0] & 0x02) return tr("(losowy)");   // lokalnie administrowany = losowy MAC
  return tr("(nieznany)");
}

}  // namespace oui
}  // namespace boruta
