#include "modules/wifi/ClientDetail.h"

#include <WiFi.h>
#include <esp_wifi.h>

#include "boruta_config.h"
#include "core/ModuleManager.h"
#include "core/Settings.h"
#include "core/TargetStore.h"
#include "modules/wifi/EvilTwin.h"
#include "ui/Theme.h"
#include "ui/Ui.h"
#include "core/i18n.h"
#include "util/Oui.h"

namespace boruta {

void ClientDetail::onEnter() {
  // Statyczny ekran (PNL z RAM + vendor z flash). Radio zbędne.
  esp_wifi_set_promiscuous(false);
  WiFi.mode(WIFI_OFF);
}

void ClientDetail::handleKey(const InputEvent& ev) {
  const auto* pnl = TargetStore::instance().probesFor(mac_);
  int n = pnl ? (int)pnl->size() : 0;
  switch (ev.key) {
    case Key::Up:   if (scroll_ > 0) scroll_--; break;
    case Key::Down: if (scroll_ < n - 1) scroll_++; break;
    case Key::Back: if (mgr_) mgr_->pop(); return;
    case Key::Select:                              // Evil Twin klonujący sieć z PNL
      if (pnl && scroll_ < n && mgr_) mgr_->push(new EvilTwin((*pnl)[scroll_]));
      return;
    default: break;
  }
}

void ClientDetail::draw(M5GFX& g) {
  auto& hal = Hal::instance();
  ui::drawStatusBar(g, "WiFi / Klient", hal.sdReady(), hal.batteryLevel(), hal.isCharging());

  const int top = theme::STATUS_H + 2;
  g.fillRect(0, top, BORUTA_SCREEN_W, BORUTA_SCREEN_H - top - theme::FOOTER_H, theme::BG);
  g.setTextSize(1);
  g.setTextDatum(top_left);

  char mac[18];
  snprintf(mac, sizeof(mac), "%02X:%02X:%02X:%02X:%02X:%02X",
           mac_[0], mac_[1], mac_[2], mac_[3], mac_[4], mac_[5]);
  g.setTextColor(theme::ACCENT, theme::BG);
  g.drawString(mac, 3, top);
  g.setTextColor(theme::DIM, theme::BG);
  g.drawString(oui::lookup(mac_), 3, top + 12);

  const auto* pnl = TargetStore::instance().probesFor(mac_);
  int n = pnl ? (int)pnl->size() : 0;
  g.setTextColor(theme::FG, theme::BG);
  g.drawString(String("Sieci (PNL): ") + n, 3, top + 28);

  // Lista historycznych sieci
  const int listTop = top + 42;
  const int bottom = BORUTA_SCREEN_H - theme::FOOTER_H;
  int rows = (bottom - listTop) / 11;
  if (n == 0) {
    ui::drawAuto(g, tr("(brak probe'ow)"), 8, listTop, theme::DIM);
  } else {
    for (int i = 0; i < rows && (scroll_ + i) < n; ++i) {
      String s = (*pnl)[scroll_ + i];
      if (s.length() > 36) s = s.substring(0, 36);
      g.setTextColor(theme::FG, theme::BG);
      g.drawString(String("- ") + s, 8, listTop + i * 11);
    }
  }

  ui::drawKeyHints(g, "[`]Wstecz|[;/.]Przewijaj|[OK]EvilTwin");
}

}  // namespace boruta
