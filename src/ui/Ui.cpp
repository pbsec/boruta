#include "ui/Ui.h"

#include "boruta_config.h"
#include "core/i18n.h"

namespace boruta {
namespace ui {

// Stały kolor-akcent kategorii (pomaga się orientować, niezależny od motywu).
static uint16_t categoryAccent(const char* t) {
  if (!strncmp(t, "WiFi", 4))   return 0x07FF;   // cyan
  if (!strncmp(t, "BLE", 3) || !strncmp(t, "GATT", 4)) return 0x049F;  // blue
  if (!strncmp(t, "RFID", 4) || !strncmp(t, "NFC", 3)) return 0x07E0;  // green
  if (!strncmp(t, "IR", 2))     return 0xFD20;   // orange
  if (!strncmp(t, "HID", 3) || !strncmp(t, "BadUSB", 6)) return 0xA81F;  // purple
  return theme::ACCENT;
}

void drawStatusBar(M5GFX& g, const char* title, bool sdOk, int batt, bool charging) {
  const int H = theme::STATUS_H;
  g.fillRect(0, 0, BORUTA_SCREEN_W, H, theme::BARBG);
  uint16_t acc = categoryAccent(title);
  g.fillRect(0, 0, 3, H, acc);                      // lewy pasek akcentu kategorii

  // tytuł: lokalizacja + breadcrumb ("/" -> ">")
  String t = tr(title); t.replace(" / ", " > ");
  g.setTextSize(1); g.setTextDatum(middle_left);
  g.setTextColor(acc, theme::BARBG);
  drawAuto(g, t.c_str(), 7, H / 2, acc);

  // bateria jako ikona (po prawej) + kolor wg poziomu
  const int bw = 11, bh = 8, bx = BORUTA_SCREEN_W - 4 - bw, by = (H - bh) / 2;
  g.drawRect(bx, by, bw, bh, theme::FG);
  g.fillRect(bx + bw, by + 2, 2, bh - 4, theme::FG);                 // „nosek"
  int lvl = batt < 0 ? 0 : batt > 100 ? 100 : batt;
  uint16_t bc = batt < 0 ? theme::DIM : lvl > 50 ? theme::OK : lvl > 20 ? theme::WARN : theme::DANGER;
  g.fillRect(bx + 1, by + 1, (bw - 2) * lvl / 100, bh - 2, bc);

  // % (zachowany tekst) na lewo od ikony
  char pct[8];
  if (batt >= 0) snprintf(pct, sizeof(pct), "%s%d%%", charging ? "+" : "", batt);
  else           snprintf(pct, sizeof(pct), "--");
  g.setTextDatum(middle_right);
  g.setTextColor(theme::FG, theme::BARBG);
  int pctRight = bx - 3;
  g.drawString(pct, pctRight, H / 2);

  // SD (zachowany tekst) na lewo od %
  g.setTextColor(sdOk ? theme::OK : theme::DIM, theme::BARBG);
  g.drawString("SD", pctRight - 34, H / 2);
}

void drawFooter(M5GFX& g, const char* hint) {
  int y = BORUTA_SCREEN_H - theme::FOOTER_H;
  g.fillRect(0, y, BORUTA_SCREEN_W, theme::FOOTER_H, theme::BARBG);
  g.setTextDatum(middle_left);
  g.setTextColor(theme::DIM, theme::BARBG);
  g.setTextSize(1);
  g.drawString(tr(hint), 3, y + theme::FOOTER_H / 2);   // lokalizacja stopki
}

// Rysuje jedną linię podpowiedzi z wyróżnieniem klawiszy w [ ].
// UWAGA: 'spec' jest już zlokalizowany (tr) w drawKeyHints; PL-wersje stopek są
// ASCII (bez ogonków) bo drukujemy znak-po-znaku dla kolorowania klawiszy.
static void hintsLine(M5GFX& g, const char* spec, int y) {
  g.fillRect(0, y, BORUTA_SCREEN_W, theme::FOOTER_H, theme::BARBG);
  g.setTextDatum(top_left);
  g.setTextSize(1);
  g.setCursor(3, y + 2);
  for (const char* p = spec; *p; ++p) {
    char c = *p;
    if (c == '[') { g.setTextColor(theme::ACCENT, theme::BARBG); continue; }
    if (c == ']') { g.setTextColor(theme::FG, theme::BARBG); continue; }
    if (c == '|') { g.setTextColor(theme::DIM, theme::BARBG); g.print("  "); continue; }
    g.print(c);
  }
}

void drawKeyHints(M5GFX& g, const char* spec) {
  hintsLine(g, tr(spec), BORUTA_SCREEN_H - theme::FOOTER_H);
}

void drawKeyHints2(M5GFX& g, const char* line1, const char* line2) {
  hintsLine(g, tr(line1), BORUTA_SCREEN_H - 2 * theme::FOOTER_H);
  hintsLine(g, tr(line2), BORUTA_SCREEN_H - theme::FOOTER_H);
}

void drawField(M5GFX& g, int y, const char* label, const String& value,
               uint16_t valColor, int valX, int padTo) {
  g.setTextSize(1);
  g.setTextDatum(top_left);
  g.setTextColor(theme::DIM, theme::BG);
  drawAuto(g, tr(label), 6, y, theme::DIM);
  String v = tr(value.c_str());
  while ((int)v.length() < padTo) v += ' ';   // dopcha spacjami (tło) by skasować stare
  g.setTextColor(valColor, theme::BG);
  drawAuto(g, v.c_str(), valX, y, valColor);
}

void drawStatusWord(M5GFX& g, int y, const char* text, uint16_t color, int padTo) {
  g.setTextSize(1);
  g.setTextDatum(top_left);
  String s = tr(text);
  while ((int)s.length() < padTo) s += ' ';
  g.setTextColor(color, theme::BG);
  drawAuto(g, s.c_str(), 6, y, color);
}

// --- Polskie znaki jako NAKŁADKA na Font0 (gwarantowane 1:1 z resztą) ---------
// Mieszanie Font0 + efont dawało polskie słowa wyraźnie innego rozmiaru (efont jest
// węższy/niższy w druku niż Font0). Tu KAŻDY znak rysujemy fontem Font0 w stałym
// slocie 6px (identyczne metryki jak czysty ASCII), a polski diakrytyk (ogonek /
// kreska / kropka / akut) DORYSOWUJEMY pikselami w kolorze tekstu. Dzięki temu
// „Narzędzie" ma dokładnie tę samą szerokość i wysokość co „Narzedzie".
namespace {
enum { MK_NONE = 0, MK_ACUTE, MK_OGONEK, MK_STROKE, MK_DOT };

// Polski kodpunkt Unicode -> bazowa litera ASCII + typ znaku diakrytycznego.
bool polishGlyph(uint32_t cp, char& base, int& mark) {
  switch (cp) {
    case 0x0105: base = 'a'; mark = MK_OGONEK; return true;  // ą
    case 0x0104: base = 'A'; mark = MK_OGONEK; return true;  // Ą
    case 0x0107: base = 'c'; mark = MK_ACUTE;  return true;  // ć
    case 0x0106: base = 'C'; mark = MK_ACUTE;  return true;  // Ć
    case 0x0119: base = 'e'; mark = MK_OGONEK; return true;  // ę
    case 0x0118: base = 'E'; mark = MK_OGONEK; return true;  // Ę
    case 0x0142: base = 'l'; mark = MK_STROKE; return true;  // ł
    case 0x0141: base = 'L'; mark = MK_STROKE; return true;  // Ł
    case 0x0144: base = 'n'; mark = MK_ACUTE;  return true;  // ń
    case 0x0143: base = 'N'; mark = MK_ACUTE;  return true;  // Ń
    case 0x00F3: base = 'o'; mark = MK_ACUTE;  return true;  // ó
    case 0x00D3: base = 'O'; mark = MK_ACUTE;  return true;  // Ó
    case 0x015B: base = 's'; mark = MK_ACUTE;  return true;  // ś
    case 0x015A: base = 'S'; mark = MK_ACUTE;  return true;  // Ś
    case 0x017A: base = 'z'; mark = MK_ACUTE;  return true;  // ź
    case 0x0179: base = 'Z'; mark = MK_ACUTE;  return true;  // Ź
    case 0x017C: base = 'z'; mark = MK_DOT;    return true;  // ż
    case 0x017B: base = 'Z'; mark = MK_DOT;    return true;  // Ż
    default: return false;
  }
}

// Dorysuj diakrytyk w obrębie komórki 6x8 (glif Font0: ~5x7, lewy-górny róg = cx,gtop).
void drawMark(M5GFX& g, int cx, int gtop, int mark, uint16_t fg) {
  switch (mark) {
    case MK_ACUTE:                                   // akut: krótki ukos prawo-góra
      g.drawPixel(cx + 4, gtop,     fg);
      g.drawPixel(cx + 3, gtop + 1, fg);
      break;
    case MK_DOT:                                     // kropka nad (ż)
      g.drawPixel(cx + 2, gtop, fg);
      g.drawPixel(cx + 3, gtop, fg);
      break;
    case MK_OGONEK:                                  // ogonek prawo-dół (ą/ę)
      g.drawPixel(cx + 3, gtop + 7, fg);
      g.drawPixel(cx + 4, gtop + 7, fg);
      break;
    case MK_STROKE:                                  // przekreślenie (ł)
      g.drawLine(cx + 1, gtop + 4, cx + 4, gtop + 2, fg);
      break;
  }
}
}  // namespace

void drawAuto(M5GFX& g, const char* s, int x, int y, uint16_t fg) {
  if (!s) return;
  auto utf8len = [](uint8_t c) -> int { return c < 0x80 ? 1 : c < 0xE0 ? 2 : c < 0xF0 ? 3 : 4; };

  int n = 0;                                         // liczba kodpunktów (do wyrównania)
  for (const char* p = s; *p;) { int l = utf8len((uint8_t)*p); for (int k = 0; k < l && *p; ++k) ++p; ++n; }

  const int slot = 6;                                // szerokość komórki Font0
  auto dat = g.getTextDatum();
  int dv = (int)dat, horiz = dv & 3, vert = dv & ~3; // poziom=niskie 2 bity, pion=reszta
  int startX = horiz == 0 ? x : horiz == 1 ? x - n * slot / 2 : x - n * slot;
  int gtop = vert == 0 ? y : vert == 4 ? y - 4 : vert == 8 ? y - 7 : y - 6;  // lewy-górny glifu
  g.setTextDatum((decltype(dat))vert);               // ten sam pion, poziom = left

  int cx = startX;
  for (const char* p = s; *p;) {
    int l = utf8len((uint8_t)*p);
    uint32_t cp = 0;                                 // dekoduj kodpunkt UTF-8
    if (l == 1) cp = (uint8_t)*p;
    else if (l == 2) cp = ((uint8_t)p[0] & 0x1F) << 6 | ((uint8_t)p[1] & 0x3F);
    else if (l == 3) cp = ((uint8_t)p[0] & 0x0F) << 12 | ((uint8_t)p[1] & 0x3F) << 6 | ((uint8_t)p[2] & 0x3F);
    else cp = 0xFFFF;
    for (int k = 0; k < l && *p; ++k) ++p;

    char base; int mark;
    char buf[2] = {0, 0};
    if (cp < 0x80) { buf[0] = (char)cp; g.drawString(buf, cx, y); }
    else if (polishGlyph(cp, base, mark)) {
      buf[0] = base; g.drawString(buf, cx, y);       // bazowa litera Font0
      drawMark(g, cx, gtop, mark, fg);               // + diakrytyk pikselami
    } else { g.drawString("?", cx, y); }             // nieobsługiwany znak
    cx += slot;
  }
  g.setTextDatum(dat);                               // przywróć datum
}

void clearOnChange(M5GFX& g, int sig, int& lastSig) {
  if (sig == lastSig) return;
  lastSig = sig;
  const int top = theme::STATUS_H + 2;
  g.fillRect(0, top, BORUTA_SCREEN_W, BORUTA_SCREEN_H - top - theme::FOOTER_H, theme::BG);
}

int clampSelection(int selected, int count) {
  if (count <= 0) return 0;
  if (selected < 0) return count - 1;      // zawijanie w górę
  if (selected >= count) return 0;         // zawijanie w dół
  return selected;
}

void drawList(M5GFX& g, int count, int selected,
              std::function<void(M5GFX&, int, int, int, int, int, bool)> rowRenderer,
              int bottomReserve) {
  const int top = theme::STATUS_H + 1;
  const int bottom = BORUTA_SCREEN_H - bottomReserve;
  const int area = bottom - top;
  const int rows = area / theme::ROW_H;

  if (count == 0) {
    g.fillRect(0, top, BORUTA_SCREEN_W, area, theme::BG);
    g.setTextDatum(middle_center);
    g.setTextColor(theme::DIM, theme::BG);
    g.drawString("(brak)", BORUTA_SCREEN_W / 2, top + area / 2);
    return;
  }

  // Okno przewijania tak, by zaznaczony był widoczny.
  int first = 0;
  if (selected >= rows) first = selected - rows + 1;
  if (first > count - rows) first = (count > rows) ? count - rows : 0;
  if (first < 0) first = 0;

  // ANTY-MIGOTANIE: nie czyścimy całego obszaru na czarno przed rysowaniem.
  // Każdy wiersz dostaje własne tło (BARBG/BG) i od razu treść, a na końcu
  // czyścimy tylko „ogon" pod ostatnim wierszem. Brak pełnego black-flash.
  int drawn = 0;
  for (int i = 0; i < rows && (first + i) < count; ++i) {
    int idx = first + i;
    int y = top + i * theme::ROW_H;
    bool sel = (idx == selected);
    g.fillRect(0, y, BORUTA_SCREEN_W, theme::ROW_H, sel ? theme::BARBG : theme::BG);
    rowRenderer(g, idx, 0, y, BORUTA_SCREEN_W, theme::ROW_H, sel);
    ++drawn;
  }
  int usedH = drawn * theme::ROW_H;
  if (usedH < area) g.fillRect(0, top + usedH, BORUTA_SCREEN_W, area - usedH, theme::BG);
}

}  // namespace ui
}  // namespace boruta
