#include "modules/wifi/StaModule.h"

#include <WiFi.h>

#include "boruta_config.h"
#include "core/ModuleManager.h"
#include "core/StaCreds.h"
#include "core/TargetStore.h"
#include "ui/Theme.h"
#include "ui/Ui.h"
#include "core/i18n.h"

namespace boruta {

void StaModule::stopSniff() {
  if (sniffing_) { sniff_.stop(); sniffing_ = false; }
}

void StaModule::startScan() {
  stopSniff();
  WiFi.mode(WIFI_STA);
  WiFi.disconnect(false, true);
  WiFi.scanDelete();
  WiFi.scanNetworks(/*async=*/true, /*show_hidden=*/true);
  st_ = St::Scanning;
  sel_ = 0;
  nFound_ = 0;
  scanStart_ = millis();
}

void StaModule::onEnter() { StaCreds::instance().begin(); startScan(); }

void StaModule::onExit() {
  stopSniff();
  onDisconnected();
  WiFi.scanDelete();
  WiFi.disconnect(true, true);
}

void StaModule::proceedAfterPick() {
  stopSniff();                     // kończymy wybór — zdejmij promiscuous
  if (open_) { connect(false); return; }
  String saved = StaCreds::instance().get(ssid_);
  if (saved.length()) { pass_ = saved; connect(true); }   // auto-reconnect z zapamiętanego
  else st_ = St::Pass;
}

void StaModule::connect(bool fromSaved) {
  stopSniff();                     // promiscuous musi być wyłączony przed asocjacją
  triedSaved_ = fromSaved;
  WiFi.begin(ssid_.c_str(), open_ ? (const char*)nullptr : pass_.c_str());
  st_ = St::Connecting;
  connDeadline_ = millis() + 12000;
}

void StaModule::tick(uint32_t now) {
  if (st_ == St::Scanning) {
    int r = WiFi.scanComplete();
    if (r >= 0) {
      nFound_ = r; st_ = St::Pick;
      sniff_.begin(PromiscScanner::Mode::Survey);   // de-cloak w tle (hop po kanałach)
      sniffing_ = true;
      if (mgr_) mgr_->invalidate();
    } else if (r == -2 || (int32_t)(now - scanStart_) > 7000) {
      // Skan nie wystartował / zawiesił się (bywa po powrocie z BLE — radio/coex).
      // Twardy re-init interfejsu WiFi i ponowienie — self-heal zamiast wiecznego
      // "Skanowanie...". Mode-cycle odbudowuje sterownik STA po stanie WIFI_OFF (BLE).
      WiFi.scanDelete();
      WiFi.mode(WIFI_OFF); delay(60); WiFi.mode(WIFI_STA); delay(60);
      WiFi.disconnect(false, true);
      WiFi.scanNetworks(true, true);
      scanStart_ = now;
    }
  } else if (st_ == St::Pick && sniffing_) {
    sniff_.hopIfDue(now);
    sniff_.drain();                                 // odkryte nazwy -> TargetStore
  } else if (st_ == St::Connecting) {
    if (WiFi.status() == WL_CONNECTED) {
      if (!open_ && !triedSaved_) StaCreds::instance().put(ssid_, pass_);  // zapamiętaj nowe hasło
      onConnected();
      st_ = St::Running;
      if (mgr_) mgr_->invalidate();
    } else if ((int32_t)(now - connDeadline_) > 0) {
      WiFi.disconnect(true, true);
      // Zapamiętane hasło nie zadziałało (np. zbieżność SSID) -> poproś o nowe.
      if (triedSaved_) { pass_ = ""; st_ = St::Pass; }
      else st_ = St::Failed;
      if (mgr_) mgr_->invalidate();
    }
  } else if (st_ == St::Running) {
    runningTick(now);
  }
  if (now - lastDraw_ > 500) { lastDraw_ = now; if (mgr_) mgr_->invalidate(); }
}

void StaModule::handleKey(const InputEvent& ev) {
  switch (st_) {
    case St::Pick: {
      switch (ev.key) {
        case Key::Up:   if (nFound_ > 0) sel_ = (sel_ + nFound_ - 1) % nFound_; break;   // zawijanie
        case Key::Down: if (nFound_ > 0) sel_ = (sel_ + 1) % nFound_; break;             // zawijanie
        case Key::Back: if (mgr_) mgr_->pop(); return;
        case Key::Select:
          if (nFound_ > 0) {
            ssid_ = WiFi.SSID(sel_);
            open_ = (WiFi.encryptionType(sel_) == WIFI_AUTH_OPEN);
            pass_ = "";
            if (ssid_.isEmpty()) {
              // ukryta: jeśli de-cloak dał nazwę, użyj jej; inaczej poproś o SSID
              String dc = TargetStore::instance().ssidForBssid(WiFi.BSSID(sel_));
              if (dc.length()) { ssid_ = dc; proceedAfterPick(); }
              else { ssidBuf_ = ""; st_ = St::Ssid; }
            } else proceedAfterPick();
          }
          break;
        default: break;
      }
      break;
    }
    case St::Ssid: {
      if (ev.key == Key::Back) { st_ = St::Pick; break; }
      if (ev.key == Key::Select) { if (ssidBuf_.length()) { ssid_ = ssidBuf_; proceedAfterPick(); } break; }
      if (ev.key == Key::Char) {
        if (ev.ch == 8 || ev.ch == 127) { if (ssidBuf_.length()) ssidBuf_.remove(ssidBuf_.length() - 1); }
        else if (ev.ch >= 32 && ev.ch < 127 && ssidBuf_.length() < 32) ssidBuf_ += ev.ch;
      }
      break;
    }
    case St::Pass: {
      if (ev.key == Key::Back) { st_ = St::Pick; break; }
      if (ev.key == Key::Select) { connect(false); break; }
      if (ev.key == Key::Char) {
        if (ev.ch == 8 || ev.ch == 127) { if (pass_.length()) pass_.remove(pass_.length() - 1); }
        else if (ev.ch >= 32 && ev.ch < 127 && pass_.length() < 63) pass_ += ev.ch;
      }
      break;
    }
    case St::Failed:
      if (ev.key == Key::Back) { if (mgr_) mgr_->pop(); return; }
      if (ev.key == Key::Select) { startScan(); }
      break;
    default:  // Scanning / Connecting / Running
      if (ev.key == Key::Back) { if (mgr_) mgr_->pop(); return; }
      if (st_ == St::Running) runningKey(ev);   // np. przewijanie listy wyników
      break;
  }
  if (mgr_) mgr_->invalidate();
}

void StaModule::draw(M5GFX& g) {
  auto& hal = Hal::instance();
  ui::drawStatusBar(g, barText(), hal.sdReady(), hal.batteryLevel(), hal.isCharging());
  const int top = theme::STATUS_H + 2;

  if (st_ == St::Pick) {
    ui::drawList(g, nFound_, sel_,
      [&](M5GFX& gg, int idx, int x, int y, int w, int h, bool sel) {
        gg.setTextSize(1); gg.setTextDatum(middle_left);
        gg.setTextColor(sel ? theme::ACCENT : theme::FG, sel ? theme::BARBG : theme::BG);
        bool op = (WiFi.encryptionType(idx) == WIFI_AUTH_OPEN);
        String ss = WiFi.SSID(idx);
        String label, effSsid = ss;
        if (ss.length()) {
          label = ss;                                   // normalnie rozgłaszany
        } else {
          String dc = TargetStore::instance().ssidForBssid(WiFi.BSSID(idx));
          if (dc.length()) { label = "<" + dc + ">"; effSsid = dc; }   // de-cloak (odkryta nazwa)
          else label = WiFi.BSSIDstr(idx);                             // wciąż ukryta -> pełny BSSID
        }
        bool known = effSsid.length() && StaCreds::instance().get(effSsid).length() > 0;
        String nm = String(op ? " " : "*") + (known ? "+" : "") + label;
        if (nm.length() > 19) nm = nm.substring(0, 19);
        gg.drawString(nm, x + 4, y + h / 2);
        gg.setTextDatum(middle_right);
        gg.setTextColor(theme::DIM, sel ? theme::BARBG : theme::BG);
        gg.drawString(String(WiFi.RSSI(idx)) + "dB", x + w - 4, y + h / 2);
      });
    ui::drawKeyHints(g, "[`]Wstecz|[OK]Polacz  (*=zabezp. +=zapis)");
    return;
  }

  // Anty-migotanie: czyścimy obszar tylko przy ZMIANIE stanu (nie co klatkę) — stany
  // ciągłe (Connecting/Running) rysują się w miejscu (opaque + padding), bez błysku.
  if ((int)st_ != lastDrawnSt_) {
    g.fillRect(0, top, BORUTA_SCREEN_W, BORUTA_SCREEN_H - top - theme::FOOTER_H, theme::BG);
    lastDrawnSt_ = (int)st_;
  }
  g.setTextSize(1); g.setTextDatum(top_left);
  int y = top;
  auto line = [&](const char* l, const String& v, uint16_t c = theme::FG) {
    ui::drawField(g, y, l, v, c, 86); y += 12; };

  if (st_ == St::Scanning) {
    g.setTextColor(theme::WARN, theme::BG); g.drawString(tr("Skanowanie sieci..."), 6, top + 8);
    ui::drawKeyHints(g, "[`]Wstecz");
  } else if (st_ == St::Pass) {
    line("Siec", ssid_, theme::ACCENT);
    line("Haslo", pass_ + "_", theme::WARN);          // plaintext (widoczne znaki)
    ui::drawKeyHints(g, "[`]Wstecz|[Enter]Polacz|wpisz haslo");
  } else if (st_ == St::Ssid) {
    line("Ukryta siec", "", theme::DIM);
    line("SSID", ssidBuf_ + "_", theme::WARN);
    ui::drawKeyHints(g, "[`]Wstecz|[Enter]Dalej|wpisz SSID");
  } else if (st_ == St::Connecting) {
    line("Siec", ssid_, theme::ACCENT);
    g.setTextColor(theme::WARN, theme::BG); ui::drawAuto(g, tr("Laczenie..."), 6, y, theme::WARN);
    ui::drawKeyHints(g, "[`]Przerwij");
  } else if (st_ == St::Failed) {
    line("Siec", ssid_, theme::ACCENT);
    g.setTextColor(theme::DANGER, theme::BG); ui::drawAuto(g, tr("Nie polaczono"), 6, y, theme::DANGER); y += 14;
    g.setTextColor(theme::DIM, theme::BG); ui::drawAuto(g, tr("(zle haslo / poza zasiegiem)"), 6, y, theme::DIM);
    ui::drawKeyHints(g, "[`]Wstecz|[OK]Skanuj ponownie");
  } else {  // Running — ciało rysuje podklasa
    drawRunning(g);
  }
}

}  // namespace boruta
