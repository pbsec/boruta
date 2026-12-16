#include "modules/wifi/WifiScan.h"

#include <WiFi.h>
#include <esp_wifi.h>

#include "boruta_config.h"
#include "core/ModuleManager.h"
#include "core/TargetStore.h"
#include "core/Settings.h"
#include "core/i18n.h"
#include "modules/wifi/Deauth.h"
#include "modules/wifi/EvilTwin.h"
#include "modules/wifi/Handshake.h"
#include "modules/wifi/ProbeList.h"
#include "modules/wifi/WifiDetails.h"
#include "modules/wifi/WifiSniffer.h"
#include "ui/Theme.h"
#include "ui/Ui.h"
#include "util/Oui.h"

namespace boruta {

static const char* encStr(uint8_t m) {
  switch (m) {
    case WIFI_AUTH_OPEN:             return "OPEN";
    case WIFI_AUTH_WEP:              return "WEP";
    case WIFI_AUTH_WPA_PSK:          return "WPA";
    case WIFI_AUTH_WPA2_PSK:         return "WPA2";
    case WIFI_AUTH_WPA_WPA2_PSK:     return "WPA/2";
    case WIFI_AUTH_WPA3_PSK:         return "WPA3";
    case WIFI_AUTH_WPA2_WPA3_PSK:    return "WPA2/3";
    case WIFI_AUTH_WPA2_ENTERPRISE:  return "WPA2-E";
    default:                         return "?";
  }
}

void WifiScan::onEnter() {
  WiFi.mode(WIFI_STA);
  WiFi.disconnect(false, true);
  // Pierwsze wejście TEJ instancji -> aktywny skan (świeże, realne dane: enc/RSSI).
  // Powrót z podekranu (ta sama instancja na stosie) -> od razu survey.
  // NIE używamy aps().empty() jako wyznacznika — bo inny moduł (np. Pwnagotchi)
  // mógł wypełnić store pasywnymi beaconami (enc nieznane) i wtedy dashboard
  // pokazywałby nieświeże wpisy zamiast nowego skanu.
  if (!scannedOnce_) startScan();
  else beginSurvey();
}

void WifiScan::onExit() {
  scanner_.stop();
  WiFi.scanDelete();
}

void WifiScan::startScan() {
  scanner_.stop();              // promiscuous off przed aktywnym skanem
  surveying_ = false;
  WiFi.scanDelete();
  WiFi.scanNetworks(true, true);  // async, show_hidden
  scanning_ = true;
  scannedOnce_ = true;            // ta instancja zainicjowała realny skan
  started_ = millis();
  if (mgr_) mgr_->invalidate();
}

void WifiScan::beginSurvey() {
  esp_wifi_start();
  scanner_.begin(PromiscScanner::Mode::Survey);
  surveying_ = true;
  if (mgr_) mgr_->invalidate();
}

void WifiScan::tick(uint32_t now) {
  if (scanning_) {
    int n = WiFi.scanComplete();
    if (n == WIFI_SCAN_RUNNING) return;
    scanning_ = false;
    if (n >= 0) {
      auto& store = TargetStore::instance();
      for (int i = 0; i < n; ++i) {
        TargetAP ap;
        ap.ssid = WiFi.SSID(i);   // puste = sieć ukryta (wyświetlimy BSSID)
        ap.rssi = (int8_t)WiFi.RSSI(i);
        ap.channel = (int8_t)WiFi.channel(i);
        ap.enc = (uint8_t)WiFi.encryptionType(i);
        ap.encKnown = true;        // realny skan zna szyfrowanie
        const uint8_t* b = WiFi.BSSID(i);
        if (b) memcpy(ap.bssid, b, 6);
        store.upsertAP(ap);
      }
      // Po realnym skanie: wywal nieaktualne pasywne wpisy (np. z pwnagotchi),
      // żeby dashboard pokazywał realne sieci i nie blokowały one limitu 128.
      store.pruneUnconfirmedAps();
      selected_ = ui::clampSelection(selected_, (int)store.aps().size());
    }
    beginSurvey();              // po skanie -> survey w tle
    return;
  }

  if (surveying_) {
    scanner_.hopIfDue(now);
    scanner_.drain();
    if (now - lastDraw_ > 500) { lastDraw_ = now; if (mgr_) mgr_->invalidate(); }
  }
}

void WifiScan::handleKey(const InputEvent& ev) {
  auto& aps = TargetStore::instance().aps();
  int count = (int)aps.size();

  switch (ev.key) {
    case Key::Up:    selected_ = ui::clampSelection(selected_ - 1, count); break;
    case Key::Down:  selected_ = ui::clampSelection(selected_ + 1, count); break;
    case Key::Back:  if (mgr_) mgr_->pop(); return;
    case Key::Select:
      if (count > 0 && mgr_) mgr_->push(new WifiDetails(selected_));
      return;
    case Key::Char:
      if (ev.ch == 'r') { startScan(); }
      else if (ev.ch == 'd') { if (mgr_) mgr_->push(new Deauth()); }
      else if (ev.ch == 'p') { if (mgr_) mgr_->push(new ProbeList()); }  // klienci + PNL
      else if (ev.ch == 'f') { if (mgr_) mgr_->push(new EvilTwin(Settings::instance().apName(), true)); }  // Fake AP
      else if (ev.ch == 'e') {                       // Evil Twin: klon ZAZNACZONEGO AP (SSID+BSSID+kanał)
        if (count > 0 && mgr_) { const TargetAP& a = aps[selected_];
                                 mgr_->push(new EvilTwin(a.ssid, false, a.bssid, a.channel)); }
      }
      else if (ev.ch == 'h') { if (mgr_) mgr_->push(new Handshake()); }  // handshake/PMKID
      else if (ev.ch == ' ' || ev.ch == 't') {
        if (count > 0) TargetStore::instance().toggleAp(selected_);
      }
      break;
    default: break;
  }
}

void WifiScan::draw(M5GFX& g) {
  auto& hal = Hal::instance();
  auto& store = TargetStore::instance();
  auto& aps = store.aps();

  // Nagłówek: liczba sieci, kanał, oraz licznik ZAZNACZONYCH celów ("*N") — tu, a nie
  // w stopce (stopka = przyciski akcji, mieszanie z liczbą było nieintuicyjne).
  int selCnt = (int)store.selectedApCount();
  char titleBuf[40];
  if (scanning_) snprintf(titleBuf, sizeof(titleBuf), "WiFi / Skan...");
  else if (selCnt > 0)
    snprintf(titleBuf, sizeof(titleBuf), "WiFi (%d) ch%d  *%d", (int)aps.size(), scanner_.channel(), selCnt);
  else
    snprintf(titleBuf, sizeof(titleBuf), "WiFi (%d) ch%d", (int)aps.size(), scanner_.channel());
  ui::drawStatusBar(g, titleBuf, hal.sdReady(), hal.batteryLevel(), hal.isCharging());

  ui::drawList(g, (int)aps.size(), selected_,
    [&](M5GFX& gg, int idx, int x, int y, int w, int h, bool sel) {
      const TargetAP& ap = aps[idx];
      gg.setTextSize(1);
      gg.setTextDatum(middle_left);
      gg.setTextColor(ap.selected ? theme::OK : theme::DIM, sel ? theme::BARBG : theme::BG);
      gg.drawString(ap.selected ? "*" : " ", x + 3, y + h / 2);

      gg.setTextColor(sel ? theme::ACCENT : theme::FG, sel ? theme::BARBG : theme::BG);
      String s = ap.ssid;
      if (s.isEmpty()) {                 // sieć ukryta -> pełny BSSID (format z dwukropkami)
        char b[20]; snprintf(b, sizeof(b), "%02X:%02X:%02X:%02X:%02X:%02X",
                             ap.bssid[0], ap.bssid[1], ap.bssid[2], ap.bssid[3], ap.bssid[4], ap.bssid[5]);
        s = b;
      }
      if (s.length() > 17) s = s.substring(0, 17);
      gg.drawString(s, x + 14, y + h / 2);

      // prawa strona: kanał / enc / WPS / liczba klientów / rssi
      const char* wtag = (ap.wps == Tri::Yes) ? (ap.wpsLocked == Tri::Yes ? "W!" : "W") : "";
      const char* es = ap.encKnown ? encStr(ap.enc) : "?";   // pasywny beacon: enc nieznane != OPEN
      int clients = (int)store.stationCountFor(ap.bssid);
      char meta[36];
      if (clients > 0)
        snprintf(meta, sizeof(meta), "c%d %s%s u%d %d", ap.channel, es, wtag, clients, ap.rssi);
      else
        snprintf(meta, sizeof(meta), "c%d %s%s %d", ap.channel, es, wtag, ap.rssi);
      gg.setTextDatum(middle_right);
      gg.setTextColor(sel ? theme::ACCENT : theme::DIM, sel ? theme::BARBG : theme::BG);
      gg.drawString(meta, x + w - 3, y + h / 2);
    }, 2 * theme::FOOTER_H);           // rezerwa na 2-liniowy pasek akcji

  // Stopka = SAME przyciski akcji (licznik celów jest teraz w nagłówku). Linia 1:
  // nawigacja + recon; linia 2: ataki (w tym [E]vilTwin klonujący zaznaczony AP).
  bool pl = (lang() == LANG_PL);
  const char* l1 = pl ? "[OK]Szczegoly|[spc]Cel|[P]robe|[R]Skan"
                      : "[OK]Details|[spc]Target|[P]robe|[R]Rescan";
  ui::drawKeyHints2(g, l1, "[D]eauth|[H]andshake|[F]akeAP|[E]vilTwin");
}

}  // namespace boruta
