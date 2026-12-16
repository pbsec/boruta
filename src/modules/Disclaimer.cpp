#include "modules/Disclaimer.h"

#include "boruta_config.h"
#include "core/ModuleManager.h"
#include "core/Settings.h"
#include "core/i18n.h"
#include "hal/Hal.h"
#include "ui/Theme.h"
#include "ui/Ui.h"

namespace boruta {

void Disclaimer::handleKey(const InputEvent& ev) {
  if (ev.key == Key::Select) {                 // [OK] = akceptuj
    Settings::instance().setAccepted(true);
    if (mgr_) mgr_->pop();
  }
}

void Disclaimer::draw(M5GFX& g) {
  g.fillScreen(theme::BG);
  g.setTextSize(1);

  bool pl = (lang() == LANG_PL);

  g.setTextDatum(top_center);
  g.setTextColor(theme::DANGER, theme::BG);
  ui::drawAuto(g, pl ? "ODPOWIEDZIALNE UŻYCIE" : "RESPONSIBLE USE", BORUTA_SCREEN_W / 2, 6, theme::DANGER);

  g.setTextDatum(top_left);
  g.setTextColor(theme::FG, theme::BG);
  const char* linesPL[] = {
    "boruta to narzędzie do",
    "AUTORYZOWANYCH testów",
    "bezpieczeństwa i nauki.",
    "",
    "Użycie wobec cudzych sieci,",
    "urządzeń lub kart bez zgody",
    "jest nielegalne. Za zgodność",
    "z prawem odpowiada operator.",
  };
  const char* linesEN[] = {
    "boruta is a tool for",
    "AUTHORIZED security",
    "testing and learning.",
    "",
    "Use against networks, devices",
    "or cards you don't own,",
    "without consent, is illegal.",
    "The operator is responsible.",
  };
  int y = 24;
  for (int i = 0; i < 8; ++i) { ui::drawAuto(g, pl ? linesPL[i] : linesEN[i], 8, y, theme::FG); y += 11; }

  g.setTextDatum(top_center);
  g.setTextColor(theme::OK, theme::BG);
  ui::drawAuto(g, pl ? "[OK] Akceptuję i rozumiem" : "[OK] I accept and understand",
               BORUTA_SCREEN_W / 2, BORUTA_SCREEN_H - 14, theme::OK);
}

}  // namespace boruta
