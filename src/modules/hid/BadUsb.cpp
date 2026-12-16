#include "modules/hid/BadUsb.h"

#include <SD.h>
#include <WiFi.h>

#include "boruta_config.h"
#include "core/ModuleManager.h"
#include "core/Settings.h"
#include "core/i18n.h"
#include "hid/UsbMsc.h"
#include "ui/Theme.h"
#include "ui/Ui.h"

namespace boruta {

// --- Testy HID (jedyne wbudowane; 1 na layout). Sprawdzają, czy wpisywanie działa i
// czy wybrany layout [L] poprawnie mapuje znaki (linia ASCII + linia z polskimi). ---
// Otwierają edytor/terminal i wpisują 2 linie testowe. Nic nie zapisują ani nie exfiltrują.

static const char* kTestWin =
  "REM OS: win\n"
  "DELAY 1000\n"
  "GUI r\n"
  "DELAY 700\n"
  "STRING notepad\n"
  "ENTER\n"
  "DELAY 1200\n"
  "STRING boruta HID test (win)\n"
  "ENTER\n"
  "STRING ASCII: The quick brown fox 0123456789\n"
  "ENTER\n"
  "STRING PL: ząćęłńóśźż ĄĆĘŁŃÓŚŹŻ\n"
  "ENTER\n";

static const char* kTestMac =
  "REM OS: mac\n"
  "DELAY 1000\n"
  "GUI SPACE\n"
  "DELAY 600\n"
  "STRING TextEdit\n"
  "ENTER\n"
  "DELAY 1800\n"
  "STRING boruta HID test (mac)\n"
  "ENTER\n"
  "STRING ASCII: The quick brown fox 0123456789\n"
  "ENTER\n"
  "STRING PL: ząćęłńóśźż ĄĆĘŁŃÓŚŹŻ\n"
  "ENTER\n";

static const char* kTestLinux =
  "REM OS: linux\n"
  "DELAY 1000\n"
  "CTRL ALT t\n"
  "DELAY 1000\n"
  "STRING echo 'boruta HID test (linux)'\n"
  "ENTER\n"
  "STRING echo 'ASCII: The quick brown fox 0123456789'\n"
  "ENTER\n"
  "STRING echo 'PL: ząćęłńóśźż ĄĆĘŁŃÓŚŹŻ'\n"
  "ENTER\n";

// Bieżący tryb [l] -> docelowy system payloadów.
const char* BadUsb::osForLayout() {
  switch (hidTyper().layout()) {
    case Layout::LINUX: return "linux";
    case Layout::MAC:   return "mac";
    default:            return "win";   // US, PL
  }
}

// "REM OS: win" / "#OS win" w pierwszej linii -> "win"/"linux"/"mac"/"all".
String BadUsb::osFromHeader(const String& first) {
  String u = first; u.toLowerCase();
  int k = u.indexOf("os");
  if (u.startsWith("rem") || u.startsWith("#")) {
    if (u.indexOf("linux") >= 0) return "linux";
    if (u.indexOf("mac") >= 0)   return "mac";
    if (u.indexOf("win") >= 0)   return "win";
    if (u.indexOf("all") >= 0)   return "all";
  }
  (void)k;
  return "all";                         // brak znacznika -> uniwersalny
}

void BadUsb::onEnter() {
  // Wyłączamy radio przed SD. Payloady z karty działają przy świeżym boocie;
  // po intensywnym WiFi karta bywa niedostępna (ograniczenie sprzętowe) — wtedy
  // widoczne są tylko payloady wbudowane. Lista buduje się bez blokowania.
  WiFi.mode(WIFI_OFF);
  loadList();
}

void BadUsb::onExit() {
  if (running_) { hidTyper().releaseAll(); running_ = false; }   // zwolnij klawisze
}

void BadUsb::loadList() {
  items_.clear();
  selected_ = 0;
  const String os = osForLayout();           // pokazujemy payloady dla bieżącego OS + "all"

  // Kandydaci wbudowani (z przypisanym OS); dołączamy tylko pasujące.
  struct B { const char* name; const char* script; const char* os; };
  static const B kBuiltins[] = {
    // Test wpisywania HID per layout (ASCII + polskie znaki). Nic nie zapisuje.
    {"HID test (win)",    kTestWin,             "win"},
    {"HID test (mac)",    kTestMac,             "mac"},
    {"HID test (linux)",  kTestLinux,           "linux"},
  };
  for (auto& b : kBuiltins)
    if (os == b.os || String(b.os) == "all")
      items_.push_back({String(b.name), true, b.script, "", b.os});

  // Pliki z SD: /boruta/badusb/*.txt — OS z pierwszej linii (REM OS: ...).
  if (Hal::instance().sdReady()) {
    const char* dir = BORUTA_ROOT "/badusb";
    if (!SD.exists(dir)) SD.mkdir(dir);
    File d = SD.open(dir);
    if (d && d.isDirectory()) {
      for (File f = d.openNextFile(); f; f = d.openNextFile()) {
        String nm = f.name();
        if (!f.isDirectory() && nm.endsWith(".txt")) {
          String base = nm.substring(nm.lastIndexOf('/') + 1);
          String first = f.readStringUntil('\n');
          String fos = osFromHeader(first);
          if (os == fos || fos == "all")
            items_.push_back({base, false, nullptr, String(dir) + "/" + base, fos});
        }
        f.close();
      }
      d.close();
    }
  }
}

String BadUsb::readPayload(const Item& it) {
  if (it.builtin) return String(it.script);
  String out;
  File f = SD.open(it.path);
  if (f) { while (f.available()) out += (char)f.read(); f.close(); }
  return out;
}

// TinyUSB: czy host wyenumerował urządzenie (klawiaturę). Wpisujemy dopiero po mount —
// inaczej pierwsze klawisze lecą w próżnię (wzorzec z Bruce).
extern "C" bool tud_mounted(void);

void BadUsb::run(const Item& it) {
  note_ = "";
  // Model bez composite: gdy SD Viewer = ON, urządzenie jest dyskiem MSC (brak HID) ->
  // BadUSB nie może wpisywać. Trzeba wyłączyć SD Viewer i zrestartować.
  if (Settings::instance().usbMscEnabled()) {
    note_ = "SD Viewer ON - wylacz i zrestartuj";
    if (mgr_) mgr_->invalidate();
    return;
  }
  hidTyper().begin();                    // HID (no-op po boot)
  runner_.load(readPayload(it));
  runningName_ = it.name;
  running_ = true;
  hostReady_ = false;                    // najpierw czekamy aż host zamontuje klawiaturę
  if (mgr_) mgr_->invalidate();
}

void BadUsb::handleKey(const InputEvent& ev) {
  if (running_) {
    if (ev.key == Key::Back) {     // abort
      hidTyper().releaseAll();
      running_ = false;
      if (mgr_) mgr_->invalidate();
    }
    return;
  }

  int n = (int)items_.size();
  switch (ev.key) {
    case Key::Up:   note_ = ""; selected_ = ui::clampSelection(selected_ - 1, n); break;
    case Key::Down: note_ = ""; selected_ = ui::clampSelection(selected_ + 1, n); break;
    case Key::Back: if (mgr_) mgr_->pop(); return;
    case Key::Select: if (n > 0) run(items_[selected_]); return;
    case Key::Char:
      if (ev.ch == 'l') { note_ = ""; hidTyper().cycleLayout(); loadList(); }  // zmiana trybu -> lista per OS
      break;
    default: break;
  }
}

void BadUsb::tick(uint32_t now) {
  if (!running_) return;
  if (!hostReady_) {                     // czekaj aż host wyenumeruje klawiaturę
    if (!tud_mounted()) {
      if (now - lastDraw_ > 300) { lastDraw_ = now; if (mgr_) mgr_->invalidate(); }
      return;
    }
    hostReady_ = true;                   // host gotowy -> można wpisywać
    if (mgr_) mgr_->invalidate();
  }
  auto st = runner_.step(hidTyper(), now);
  // Odświeżaj ekran najwyżej co ~150 ms (nie co krok interpretera) — inaczej
  // ciągłe przerysowywanie podczas wpisywania daje efekt „falujących kolorów".
  if (st == DuckyRunner::Status::Done || now - lastDraw_ > 150) {
    lastDraw_ = now;
    if (mgr_) mgr_->invalidate();
  }
}

void BadUsb::drawList(M5GFX& g) {
  runCleared_ = false;   // wrócimy do ekranu run -> ma się wyczyścić raz
  auto& hal = Hal::instance();
  char t[32];
  snprintf(t, sizeof(t), "HID / BadUSB  [%s]", hidTyper().layoutName());
  ui::drawStatusBar(g, t, hal.sdReady(), hal.batteryLevel(), hal.isCharging());

  ui::drawList(g, (int)items_.size(), selected_,
    [&](M5GFX& gg, int idx, int x, int y, int w, int h, bool sel) {
      const Item& it = items_[idx];
      gg.setTextSize(1);
      gg.setTextDatum(middle_left);
      gg.setTextColor(sel ? theme::ACCENT : theme::FG, sel ? theme::BARBG : theme::BG);
      gg.drawString(it.name, x + 6, y + h / 2);
      gg.setTextDatum(middle_right);
      gg.setTextColor(theme::DIM, sel ? theme::BARBG : theme::BG);
      gg.drawString(it.builtin ? "wbud." : "SD", x + w - 6, y + h / 2);
    });

  if (note_.length())
    ui::drawFooter(g, note_.c_str());               // komunikat (np. SD Viewer ON)
  else
    ui::drawKeyHints(g, "[`]Wstecz|[OK]Uruchom|[L]ayout");
}

void BadUsb::drawRun(M5GFX& g) {
  auto& hal = Hal::instance();
  ui::drawStatusBar(g, "BadUSB / Uruchamianie", hal.sdReady(),
                    hal.batteryLevel(), hal.isCharging());
  const int top = theme::STATUS_H + 2;
  // Anty-migotanie: czyść obszar tylko RAZ przy wejściu w ekran uruchamiania.
  if (!runCleared_) {
    g.fillRect(0, top, BORUTA_SCREEN_W, BORUTA_SCREEN_H - top - theme::FOOTER_H, theme::BG);
    runCleared_ = true;
  }
  g.setTextDatum(top_left);
  g.setTextSize(1);

  bool done = (runner_.line() >= runner_.total());
  // Dopóki host nie wyenumerował klawiatury — czekamy (nie wpisujemy w próżnię).
  uint16_t stc = !hostReady_ ? theme::WARN : done ? theme::OK : theme::DANGER;
  g.setTextColor(stc, theme::BG);
  String st = !hostReady_ ? tr("Czekam na host...") : done ? tr("GOTOWE") : tr("WYSYLAM...");
  while (st.length() < 18) st += ' ';                 // pad (ekran czyszczony raz)
  ui::drawAuto(g, st.c_str(), 6, top + 4, stc);       // drawAuto -> poprawne polskie znaki (ł)
  g.setTextColor(theme::FG, theme::BG);
  g.drawString(runningName_, 6, top + 20);
  g.setTextColor(theme::DIM, theme::BG);
  g.drawString(String(tr("Linia")) + " " + runner_.line() + "/" + runner_.total(), 6, top + 36);
  g.drawString(String("Layout: ") + hidTyper().layoutName(), 6, top + 50);

  ui::drawKeyHints(g, done ? "[`]Wstecz" : "[`]Przerwij");
}

void BadUsb::draw(M5GFX& g) {
  if (running_) drawRun(g); else drawList(g);
}

}  // namespace boruta
