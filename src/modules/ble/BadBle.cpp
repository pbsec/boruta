#include "modules/ble/BadBle.h"

#include <SD.h>
#include <WiFi.h>

#include "boruta_config.h"
#include "core/ModuleManager.h"
#include "core/Settings.h"
#include "core/i18n.h"
#include "modules/ble/BleCore.h"
#include "ui/Theme.h"
#include "ui/Ui.h"

namespace boruta {

// Demo neutralne: wpisuje tekst do aktualnie aktywnego pola (działa na każdym OS).
static const char* kDemoText =
  "REM Wpisz tekst do aktywnego pola\n"
  "DEFAULTDELAY 30\n"
  "STRING boruta BadBLE ready\n"
  "ENTER\n";

// Demo Windows: Uruchom -> Notatnik.
static const char* kDemoWin =
  "REM Windows: Uruchom + Notatnik\n"
  "GUI r\n"
  "DELAY 600\n"
  "STRING notepad\n"
  "ENTER\n"
  "DELAY 1000\n"
  "STRING boruta BadBLE - Windows\n"
  "ENTER\n";

// Demo macOS: Spotlight -> TextEdit.
static const char* kDemoMac =
  "REM macOS: Spotlight + TextEdit\n"
  "GUI SPACE\n"
  "DELAY 700\n"
  "STRING TextEdit\n"
  "ENTER\n"
  "DELAY 1500\n"
  "GUI n\n"
  "DELAY 800\n"
  "STRING boruta BadBLE - macOS\n"
  "ENTER\n";

void BadBle::onEnter() {
  WiFi.mode(WIFI_OFF);
  bleEnsureInit();
  bleStopAll();                      // wyczyść reklamę/skan z poprzedniego modułu BLE
  loadList();
  kb_.begin(Settings::instance().bleName().c_str());   // reklama klawiatury BLE do sparowania
  if (mgr_) mgr_->invalidate();
}

void BadBle::onExit() {
  kb_.stop();                        // tylko stop advertising (bez deinit)
  bleStopAll();
}

void BadBle::loadList() {
  items_.clear();
  selected_ = 0;
  items_.push_back({"Demo: wpisz tekst",   true, kDemoText, ""});
  items_.push_back({"Demo: Windows",       true, kDemoWin,  ""});
  items_.push_back({"Demo: macOS",         true, kDemoMac,  ""});
  // payloady z SD (wspólny katalog z BadUSB)
  if (Hal::instance().sdReady()) {
    const char* dir = BORUTA_ROOT "/badusb";
    if (SD.exists(dir)) {
      File d = SD.open(dir);
      if (d && d.isDirectory()) {
        for (File f = d.openNextFile(); f; f = d.openNextFile()) {
          String nm = f.name();
          if (!f.isDirectory() && nm.endsWith(".txt")) {
            String base = nm.substring(nm.lastIndexOf('/') + 1);
            items_.push_back({base, false, nullptr, String(dir) + "/" + base});
          }
          f.close();
        }
        d.close();
      }
    }
  }
}

String BadBle::readPayload(const Item& it) {
  if (it.builtin) return String(it.script);
  String out; File f = SD.open(it.path);
  if (f) { while (f.available()) out += (char)f.read(); f.close(); }
  return out;
}

void BadBle::run(const Item& it) {
  if (!kb_.connected()) return;      // najpierw sparuj hosta
  runner_.load(readPayload(it));
  runningName_ = it.name;
  running_ = true;
  if (mgr_) mgr_->invalidate();
}

void BadBle::handleKey(const InputEvent& ev) {
  if (running_) {
    if (ev.key == Key::Back) { kb_.releaseAll(); running_ = false; if (mgr_) mgr_->invalidate(); }
    return;
  }
  int n = (int)items_.size();
  switch (ev.key) {
    case Key::Up:   selected_ = ui::clampSelection(selected_ - 1, n); break;
    case Key::Down: selected_ = ui::clampSelection(selected_ + 1, n); break;
    case Key::Back: if (mgr_) mgr_->pop(); return;
    case Key::Select: if (n > 0) run(items_[selected_]); return;
    default: break;
  }
  if (mgr_) mgr_->invalidate();
}

void BadBle::tick(uint32_t now) {
  if (running_) {
    auto st = runner_.step(kb_, now);
    if (st == DuckyRunner::Status::Done || now - lastDraw_ > 150) {
      lastDraw_ = now; if (mgr_) mgr_->invalidate();
    }
    return;
  }
  if (now - lastDraw_ > 500) { lastDraw_ = now; if (mgr_) mgr_->invalidate(); }
}

void BadBle::draw(M5GFX& g) {
  auto& hal = Hal::instance();
  bool conn = kb_.connected();
  char t[32]; snprintf(t, sizeof(t), "BLE / BadBLE %s", conn ? "[polaczony]" : "[paruj...]");
  ui::drawStatusBar(g, t, hal.sdReady(), hal.batteryLevel(), hal.isCharging());

  if (running_) {
    const int top = theme::STATUS_H + 2;
    // Anty-migotanie: czyść obszar run tylko raz przy wejściu.
    if (!runCleared_) {
      g.fillRect(0, top, BORUTA_SCREEN_W, BORUTA_SCREEN_H - top - theme::FOOTER_H, theme::BG);
      runCleared_ = true;
    }
    g.setTextDatum(top_left); g.setTextSize(1);
    bool done = runner_.line() >= runner_.total();
    g.setTextColor(done ? theme::OK : theme::DANGER, theme::BG);
    g.drawString(done ? "GOTOWE    " : "WYSYLAM...", 6, top + 4);
    g.setTextColor(theme::FG, theme::BG); g.drawString(runningName_, 6, top + 20);
    g.setTextColor(theme::DIM, theme::BG);
    g.drawString(String("Linia ") + runner_.line() + "/" + runner_.total() + "   ", 6, top + 36);
    ui::drawKeyHints(g, done ? "[`]Wstecz" : "[`]Przerwij");
    return;
  }
  runCleared_ = false;   // w widoku listy — następny run ma się wyczyścić raz

  ui::drawList(g, (int)items_.size(), selected_,
    [&](M5GFX& gg, int idx, int x, int y, int w, int h, bool sel) {
      gg.setTextSize(1); gg.setTextDatum(middle_left);
      gg.setTextColor(sel ? theme::ACCENT : theme::FG, sel ? theme::BARBG : theme::BG);
      gg.drawString(items_[idx].name, x + 6, y + h / 2);
      gg.setTextDatum(middle_right);
      gg.setTextColor(theme::DIM, sel ? theme::BARBG : theme::BG);
      gg.drawString(items_[idx].builtin ? "wbud." : "SD", x + w - 6, y + h / 2);
    });

  if (!conn) {
    bool pl = (lang() == LANG_PL);
    String h = String(pl ? "[`]Wstecz|sparuj '" : "[`]Back|pair '") +
               Settings::instance().bleName() + (pl ? "' na hoscie" : "' on host");
    ui::drawKeyHints(g, h.c_str());
  } else
    ui::drawKeyHints(g, "[`]Wstecz|[OK]Uruchom");
}

}  // namespace boruta
