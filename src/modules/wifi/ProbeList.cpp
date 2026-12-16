#include "modules/wifi/ProbeList.h"

#include <WiFi.h>
#include <esp_wifi.h>

#include "boruta_config.h"
#include "core/ModuleManager.h"
#include "core/TargetStore.h"
#include "modules/wifi/ClientDetail.h"
#include "modules/wifi/Karma.h"
#include "ui/Theme.h"
#include "ui/Ui.h"
#include "util/Oui.h"

namespace boruta {

void ProbeList::onEnter() {
  WiFi.mode(WIFI_MODE_STA);
  esp_wifi_start();
  scanner_.begin(PromiscScanner::Mode::Survey);
}

void ProbeList::onExit() {
  scanner_.stop();
}

void ProbeList::tick(uint32_t now) {
  scanner_.hopIfDue(now);
  scanner_.drain();
  if (now - lastDraw_ > 500) { lastDraw_ = now; if (mgr_) mgr_->invalidate(); }
}

void ProbeList::handleKey(const InputEvent& ev) {
  auto& probes = TargetStore::instance().probes();
  int n = (int)probes.size();
  switch (ev.key) {
    case Key::Up:   selected_ = ui::clampSelection(selected_ - 1, n); break;
    case Key::Down: selected_ = ui::clampSelection(selected_ + 1, n); break;
    case Key::Back: if (mgr_) mgr_->pop(); return;
    case Key::Select:
      if (n > 0 && mgr_) mgr_->push(new ClientDetail(probes[selected_].mac));
      return;
    case Key::Char:
      if (ev.ch == 'k' && mgr_) mgr_->push(new Karma());   // atak KARMA (lista PNL); onExit zatrzyma scanner
      break;
    default: break;
  }
}

void ProbeList::draw(M5GFX& g) {
  auto& hal = Hal::instance();
  auto& probes = TargetStore::instance().probes();

  char t[32];
  snprintf(t, sizeof(t), "Probe/PNL (%d) ch%d", (int)probes.size(), scanner_.channel());
  ui::drawStatusBar(g, t, hal.sdReady(), hal.batteryLevel(), hal.isCharging());

  ui::drawList(g, (int)probes.size(), selected_,
    [&](M5GFX& gg, int idx, int x, int y, int w, int h, bool sel) {
      const ProbeClient& pc = probes[idx];
      char mac[18];
      snprintf(mac, sizeof(mac), "%02X:%02X:%02X:%02X:%02X:%02X",
               pc.mac[0], pc.mac[1], pc.mac[2], pc.mac[3], pc.mac[4], pc.mac[5]);
      gg.setTextSize(1);
      gg.setTextDatum(middle_left);
      gg.setTextColor(sel ? theme::ACCENT : theme::FG, sel ? theme::BARBG : theme::BG);
      gg.drawString(mac, x + 4, y + h / 2);
      gg.setTextDatum(middle_right);
      gg.setTextColor(theme::DIM, sel ? theme::BARBG : theme::BG);
      // pierwsza szukana sieć + licznik
      String tail = String(pc.ssids.size()) + "net";
      if (!pc.ssids.empty()) {
        String first = pc.ssids[0];
        if (first.length() > 12) first = first.substring(0, 12);
        tail = first + " +" + (int)(pc.ssids.size() - 1);
      }
      gg.drawString(tail, x + w - 4, y + h / 2);
    });

  ui::drawKeyHints(g, "[`]Wstecz|[OK]Sieci (PNL)|[K]ARMA");
}

}  // namespace boruta
