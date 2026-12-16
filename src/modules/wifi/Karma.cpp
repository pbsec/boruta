#include "modules/wifi/Karma.h"

#include <WiFi.h>
#include <esp_wifi.h>

#include <utility>
#include <vector>

#include "boruta_config.h"
#include "core/ModuleManager.h"
#include "core/Settings.h"
#include "core/TargetStore.h"
#include "modules/wifi/EvilTwin.h"
#include "ui/Theme.h"
#include "ui/Ui.h"

namespace boruta {

// Unikalne wołane SSID (z PNL wszystkich klientów) + licznik klientów, którzy go szukają.
static std::vector<std::pair<String, int>> buildSsidList() {
  std::vector<std::pair<String, int>> out;
  for (auto& pc : TargetStore::instance().probes()) {
    for (auto& ss : pc.ssids) {
      if (ss.isEmpty()) continue;
      bool found = false;
      for (auto& o : out) if (o.first == ss) { ++o.second; found = true; break; }
      if (!found && out.size() < 128) out.push_back({ss, 1});
    }
  }
  return out;
}

void Karma::onEnter() {
  WiFi.mode(WIFI_MODE_STA);
  esp_wifi_start();
  scanner_.begin(PromiscScanner::Mode::Survey);   // nasłuch probe (PNL) na żywo
}

void Karma::onExit() { scanner_.stop(); }

void Karma::tick(uint32_t now) {
  scanner_.hopIfDue(now);
  scanner_.drain();
  if (now - lastDraw_ > 500) { lastDraw_ = now; if (mgr_) mgr_->invalidate(); }
}

void Karma::handleKey(const InputEvent& ev) {
  auto list = buildSsidList();
  int n = (int)list.size();
  switch (ev.key) {
    case Key::Up:   selected_ = ui::clampSelection(selected_ - 1, n); break;
    case Key::Down: selected_ = ui::clampSelection(selected_ + 1, n); break;
    case Key::Back: if (mgr_) mgr_->pop(); return;
    case Key::Select:
      if (n > 0 && mgr_) {
        String ssid = list[selected_].first;
        scanner_.stop();                           // zwolnij promiscuous przed softAP
        // KARMA = FakeAP (otwarty) o wołanym SSID + portal KARMA z ustawień.
        mgr_->push(new EvilTwin(ssid, /*fakeAp=*/true, nullptr, 0, false,
                                Settings::instance().portalKarma()));
      }
      return;
    default: break;
  }
}

void Karma::draw(M5GFX& g) {
  auto& hal = Hal::instance();
  auto list = buildSsidList();

  char t[32];
  snprintf(t, sizeof(t), "KARMA (%d) ch%d", (int)list.size(), scanner_.channel());
  ui::drawStatusBar(g, t, hal.sdReady(), hal.batteryLevel(), hal.isCharging());

  ui::drawList(g, (int)list.size(), selected_,
    [&](M5GFX& gg, int idx, int x, int y, int w, int h, bool sel) {
      gg.setTextSize(1);
      gg.setTextDatum(middle_left);
      gg.setTextColor(sel ? theme::ACCENT : theme::FG, sel ? theme::BARBG : theme::BG);
      String s = list[idx].first;
      if (s.length() > 24) s = s.substring(0, 24);
      gg.drawString(s, x + 4, y + h / 2);
      gg.setTextDatum(middle_right);
      gg.setTextColor(theme::DIM, sel ? theme::BARBG : theme::BG);
      gg.drawString(String(list[idx].second) + "cli", x + w - 4, y + h / 2);
    });

  ui::drawKeyHints(g, "[`]Wstecz|[;/.]Nawig|[OK]Podszyj sie");
}

}  // namespace boruta
