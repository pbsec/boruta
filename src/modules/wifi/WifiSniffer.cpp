#include "modules/wifi/WifiSniffer.h"

#include <WiFi.h>
#include <esp_wifi.h>

#include "boruta_config.h"
#include "core/ModuleManager.h"
#include "core/TargetStore.h"
#include "modules/wifi/ClientDetail.h"
#include "ui/Theme.h"
#include "ui/Ui.h"
#include "util/Oui.h"

namespace boruta {

void WifiSniffer::onEnter() {
  WiFi.mode(WIFI_MODE_STA);
  esp_wifi_start();
  scanner_.begin(PromiscScanner::Mode::Target, target_, channel_);
}

void WifiSniffer::onExit() {
  scanner_.stop();
}

void WifiSniffer::tick(uint32_t now) {
  scanner_.drain();
  if (now - lastDraw_ > 400) { lastDraw_ = now; if (mgr_) mgr_->invalidate(); }
}

void WifiSniffer::handleKey(const InputEvent& ev) {
  auto& all = TargetStore::instance().stations();
  // zbuduj listę indeksów stacji tego AP
  static std::vector<int> v;
  v.clear();
  for (int i = 0; i < (int)all.size(); ++i)
    if (memcmp(all[i].ap_bssid, target_, 6) == 0) v.push_back(i);
  int count = (int)v.size();

  switch (ev.key) {
    case Key::Up:   if (scroll_ > 0) scroll_--; break;
    case Key::Down: if (scroll_ < count - 1) scroll_++; break;
    case Key::Back: if (mgr_) mgr_->pop(); return;
    case Key::Select:
      if (count > 0 && scroll_ < count && mgr_)
        mgr_->push(new ClientDetail(all[v[scroll_]].mac));
      return;
    default: break;
  }
}

void WifiSniffer::draw(M5GFX& g) {
  auto& hal = Hal::instance();
  auto& store = TargetStore::instance();

  char titleBuf[36];
  snprintf(titleBuf, sizeof(titleBuf), "Klienci ch%d  N:%d", channel_,
           (int)store.stationCountFor(target_));
  ui::drawStatusBar(g, titleBuf, hal.sdReady(), hal.batteryLevel(), hal.isCharging());

  auto& all = store.stations();
  static std::vector<int> view;
  view.clear();
  for (int i = 0; i < (int)all.size(); ++i)
    if (memcmp(all[i].ap_bssid, target_, 6) == 0) view.push_back(i);

  ui::drawList(g, (int)view.size(), scroll_,
    [&](M5GFX& gg, int idx, int x, int y, int w, int h, bool sel) {
      const TargetStation& s = all[view[idx]];
      char mac[18];
      snprintf(mac, sizeof(mac), "%02X:%02X:%02X:%02X:%02X:%02X",
               s.mac[0], s.mac[1], s.mac[2], s.mac[3], s.mac[4], s.mac[5]);
      gg.setTextSize(1);
      gg.setTextDatum(middle_left);
      gg.setTextColor(sel ? theme::ACCENT : theme::FG, sel ? theme::BARBG : theme::BG);
      gg.drawString(mac, x + 4, y + h / 2);
      gg.setTextDatum(middle_right);
      gg.setTextColor(theme::DIM, sel ? theme::BARBG : theme::BG);
      char meta[24];
      snprintf(meta, sizeof(meta), "%s %ddB", oui::lookup(s.mac), s.rssi);
      gg.drawString(meta, x + w - 4, y + h / 2);
    });

  ui::drawKeyHints(g, "[`]Wstecz|[;/.]Nawig|[OK]Szczegoly/PNL");
}

}  // namespace boruta
