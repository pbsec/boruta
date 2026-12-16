#include "modules/wifi/WifiDetails.h"

#include <WiFi.h>
#include <esp_wifi.h>

#include "boruta_config.h"
#include "core/ModuleManager.h"
#include "core/Settings.h"
#include "core/TargetStore.h"
#include "modules/wifi/EvilTwin.h"
#include "modules/wifi/WifiSniffer.h"
#include "ui/Theme.h"
#include "ui/Ui.h"
#include "util/Oui.h"

namespace boruta {

static const char* encStr2(uint8_t m) {
  switch (m) {
    case WIFI_AUTH_OPEN:          return "OPEN";
    case WIFI_AUTH_WEP:           return "WEP";
    case WIFI_AUTH_WPA_PSK:       return "WPA-PSK";
    case WIFI_AUTH_WPA2_PSK:      return "WPA2-PSK";
    case WIFI_AUTH_WPA_WPA2_PSK:  return "WPA/WPA2";
    case WIFI_AUTH_WPA3_PSK:      return "WPA3-SAE";
    case WIFI_AUTH_WPA2_WPA3_PSK: return "WPA2/WPA3";
    case WIFI_AUTH_WPA2_ENTERPRISE: return "WPA2-Ent";
    default:                      return "?";
  }
}

void WifiDetails::onEnter() {
  // Ekran statyczny; vendor OUI czytamy z flash (bez SD), więc radio zbędne.
  esp_wifi_set_promiscuous(false);
  WiFi.mode(WIFI_OFF);
}

void WifiDetails::handleKey(const InputEvent& ev) {
  auto& aps = TargetStore::instance().aps();
  if (apIndex_ < 0 || apIndex_ >= (int)aps.size()) { if (mgr_) mgr_->pop(); return; }
  const TargetAP& ap = aps[apIndex_];

  switch (ev.key) {
    case Key::Back: if (mgr_) mgr_->pop(); return;
    case Key::Select:   // sniff klientów tego AP (lock na jego kanale)
      if (mgr_) mgr_->push(new WifiSniffer(ap.bssid, ap.channel));
      return;
    case Key::Char:
      if (ev.ch == ' ' || ev.ch == 't') {
        TargetStore::instance().toggleAp(apIndex_);
        if (mgr_) mgr_->invalidate();
      } else if (ev.ch == 'e') {                    // Evil Twin: klon SSID + BSSID
        if (mgr_) mgr_->push(new EvilTwin(ap.ssid, false, ap.bssid));
      } else if (ev.ch == 'd') {                    // Evil Twin + deauth oryginału (przejęcie)
        if (mgr_) mgr_->push(new EvilTwin(ap.ssid, false, ap.bssid, ap.channel, true));
      }
      break;
    default: break;
  }
}

void WifiDetails::draw(M5GFX& g) {
  auto& hal = Hal::instance();
  auto& aps = TargetStore::instance().aps();
  if (apIndex_ < 0 || apIndex_ >= (int)aps.size()) { if (mgr_) mgr_->pop(); return; }
  const TargetAP& ap = aps[apIndex_];

  ui::drawStatusBar(g, "WiFi / Szczegoly", hal.sdReady(), hal.batteryLevel(), hal.isCharging());

  const int top = theme::STATUS_H + 2;
  g.fillRect(0, top, BORUTA_SCREEN_W, BORUTA_SCREEN_H - top - theme::FOOTER_H, theme::BG);
  g.setTextSize(1);
  g.setTextDatum(top_left);

  int y = top;
  auto line = [&](const char* label, const String& val, uint16_t col = theme::FG) {
    g.setTextColor(theme::DIM, theme::BG);
    g.drawString(label, 3, y);
    g.setTextColor(col, theme::BG);
    g.drawString(val, 58, y);
    y += 12;
  };

  char mac[18];
  snprintf(mac, sizeof(mac), "%02X:%02X:%02X:%02X:%02X:%02X",
           ap.bssid[0], ap.bssid[1], ap.bssid[2], ap.bssid[3], ap.bssid[4], ap.bssid[5]);

  auto triStr = [](Tri t) -> String {
    return t == Tri::Yes ? "tak" : (t == Tri::No ? "nie" : "?");
  };

  line("SSID", ap.ssid, theme::ACCENT);
  line("BSSID", String(mac));
  if (Settings::instance().ouiEnabled())        // kolumna Vendor tylko gdy OUI włączone
    line("Vendor", String(oui::lookup(ap.bssid)));
  line("Kanal", String(ap.channel));
  line("Szyfr.", String(ap.encKnown ? encStr2(ap.enc) : "?"));   // pasywny beacon: nieznane != OPEN
  line("RSSI", String(ap.rssi) + " dBm");
  {
    String wv = triStr(ap.wps);
    if (ap.wps == Tri::Yes) wv += (ap.wpsLocked == Tri::Yes) ? " (locked)"
                                 : (ap.wpsLocked == Tri::No ? " (open)" : "");
    uint16_t wc = (ap.wps == Tri::Yes && ap.wpsLocked != Tri::Yes) ? theme::WARN : theme::FG;
    line("WPS", wv, wc);
  }
  line("PMF/11w", triStr(ap.pmf), ap.pmf == Tri::Yes ? theme::OK : theme::FG);

  size_t nsta = TargetStore::instance().stationCountFor(ap.bssid);
  line("Klienci", String((int)nsta), theme::FG);
  line("Cel", ap.selected ? "ZAZNACZONY" : "nie", ap.selected ? theme::OK : theme::DIM);

  ui::drawKeyHints2(g, "[`]Wstecz|[OK]Klienci|[spc]Cel", "[E]vilTwin|[D]+deauth");
}

}  // namespace boruta
