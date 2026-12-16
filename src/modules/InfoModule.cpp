#include "modules/InfoModule.h"

#include <cstring>

#include "boruta_config.h"
#include "core/ModuleManager.h"
#include "core/i18n.h"
#include "ui/Theme.h"
#include "ui/Ui.h"

namespace boruta {

// Skróty klawiszowe (litery) są IDENTYCZNE w obu językach — żeby się nie myliły.
static const char* kLinesEN[] = {
  BORUTA_NAME " " BORUTA_VERSION,
  "Pentest firmware for",
  "M5Stack Cardputer ADV.",
  "",
  "RESPONSIBILITY",
  "For AUTHORIZED security",
  "testing and learning only.",
  "Use against networks, devices",
  "or cards without explicit",
  "consent is illegal.",
  "",
  "Some features (jamming,",
  "responder, evil twin)",
  "may fall under telecom and",
  "criminal law in your",
  "jurisdiction.",
  "",
  "The operator is responsible",
  "for legal compliance in the",
  "applicable jurisdiction.",
  "",
  "License: MIT.",
  "",
  "KEYS - WiFi (network list)",
  "OK details, spc select target",
  "R rescan, P probe/PNL",
  "D deauth (sel.), H handshake",
  "F fake AP (portal+responder)",
  "",
  "KEYS - network details",
  "OK clients, spc target, E twin",
  "",
  "Nav: ;/. up/down,",
  "` (ESC) back, Enter select.",
};
static const char* kLinesPL[] = {
  BORUTA_NAME " " BORUTA_VERSION,
  "Pentesterski firmware dla",
  "M5Stack Cardputer ADV.",
  "",
  "ODPOWIEDZIALNOŚĆ",
  "Narzędzie do autoryzowanych",
  "testów bezpieczeństwa i nauki.",
  "Użycie wobec cudzych sieci,",
  "urządzeń lub kart bez wyraźnej",
  "zgody jest nielegalne.",
  "",
  "Część funkcji (jamming,",
  "responder, evil twin)",
  "może podlegać regulacjom tele-",
  "komunikacyjnym i karnym (m.in.",
  "art. 267 KK w PL).",
  "",
  "Odpowiedzialność za zgodność",
  "z prawem w danej jurysdykcji",
  "ponosi operator urządzenia.",
  "",
  "Licencja: MIT.",
  "",
  "SKRÓTY - WiFi (lista sieci)",
  "OK szczegóły, spc zaznacz cel",
  "R skan, P probe/PNL",
  "D deauth (zazn.), H handshake",
  "F fake AP (portal+responder)",
  "",
  "SKRÓTY - szczegóły sieci",
  "OK klienci, spc cel, E twin",
  "",
  "Nawigacja: ;/. góra/dół,",
  "` (ESC) wstecz, Enter wybór.",
};
constexpr int kLineCount = (int)(sizeof(kLinesEN) / sizeof(kLinesEN[0]));

static const char** activeLines() { return lang() == LANG_PL ? kLinesPL : kLinesEN; }

void InfoModule::handleKey(const InputEvent& ev) {
  switch (ev.key) {
    case Key::Up:   if (scroll_ > 0) scroll_--; break;
    case Key::Down: if (scroll_ < kLineCount - 1) scroll_++; break;
    case Key::Back: if (mgr_) mgr_->pop(); return;
    default: break;
  }
}

void InfoModule::draw(M5GFX& g) {
  auto& hal = Hal::instance();
  ui::drawStatusBar(g, "Info / Odpowiedzialnosc", hal.sdReady(),
                    hal.batteryLevel(), hal.isCharging());

  const int top = theme::STATUS_H + 2;
  const int bottom = BORUTA_SCREEN_H - theme::FOOTER_H;
  g.fillRect(0, top, BORUTA_SCREEN_W, bottom - top, theme::BG);
  g.setTextSize(1);
  g.setTextDatum(top_left);

  const char** lines = activeLines();
  int rows = (bottom - top) / 12;
  for (int i = 0; i < rows && (scroll_ + i) < kLineCount; ++i) {
    const char* ln = lines[scroll_ + i];
    bool warn = strstr(ln, "ODPOWIEDZIAL") || strstr(ln, "RESPONSIB");
    bool hdr  = (strncmp(ln, "SKR", 3) == 0) || (strncmp(ln, "KEYS", 4) == 0);
    uint16_t fg = warn ? theme::WARN : (hdr ? theme::ACCENT : theme::FG);
    g.setTextColor(fg, theme::BG);
    ui::drawAuto(g, ln, 3, top + i * 12, fg);
  }

  ui::drawKeyHints(g, "[`]Wstecz|[;/.]Przewijaj");
}

}  // namespace boruta
