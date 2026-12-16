#include "modules/SettingsModule.h"

#include <SD.h>

#include "boruta_config.h"
#include "core/ModuleManager.h"
#include "core/Settings.h"
#include "core/i18n.h"
#include "hid/UsbMsc.h"
#include "ui/Theme.h"
#include "ui/Ui.h"

namespace boruta {

// Układ widoku: wiersze z nagłówkami kategorii (header=true, niewybieralne)
// i ustawieniami (header=false, kind = akcja). Wszystko w jednym widoku.
namespace {
struct DRow { bool header; const char* label; int kind; };
const DRow kRows[] = {
  {true,  "Ogolne",            -1},
  {false, "Jezyk",             SettingsModule::K_Lang},
  {false, "Motyw",             SettingsModule::K_Theme},
  {false, "Beep na loot",      SettingsModule::K_Beep},
  {false, "Przegladarka SD",   SettingsModule::K_UsbMsc},
  {true,  "WiFi",              -1},
  {false, "Nazwa Fake AP",     SettingsModule::K_ApName},
  {false, "Portal FakeAP",     SettingsModule::K_PortalFake},
  {false, "Portal EvilTwin",   SettingsModule::K_PortalTwin},
  {false, "Portal KARMA",      SettingsModule::K_PortalKarma},
  {true,  "BLE",               -1},
  {false, "Nazwa BadBLE",      SettingsModule::K_BleName},
};
constexpr int kNumRows = (int)(sizeof(kRows) / sizeof(kRows[0]));
}  // namespace

void SettingsModule::loadPortals() {
  portals_.clear();
  pickSel_ = 0;
  // Wbudowane szablony na początku listy.
  portals_.push_back("@wifi_pass");
  portals_.push_back("@ad_login");
  portals_.push_back("@generic");
  if (!Hal::instance().sdReady()) return;
  const char* dir = BORUTA_ROOT "/portals";
  if (!SD.exists(dir)) SD.mkdir(dir);
  File d = SD.open(dir);
  if (d && d.isDirectory()) {
    for (File f = d.openNextFile(); f; f = d.openNextFile()) {
      String nm = f.name();
      String base = nm.substring(nm.lastIndexOf('/') + 1);
      if (!f.isDirectory() && (base.endsWith(".html") || base.endsWith(".htm")))
        portals_.push_back(base);
      f.close();
    }
    d.close();
  }
}

void SettingsModule::moveSel(int dir) {
  int i = selected_;
  for (int steps = 0; steps < kNumRows; ++steps) {   // zawijanie: ostatnia<->pierwsza
    i += dir;
    if (i < 0) i = kNumRows - 1;
    else if (i >= kNumRows) i = 0;
    if (!kRows[i].header) { selected_ = i; return; }  // pomiń nagłówki
  }
}

void SettingsModule::handleKey(const InputEvent& ev) {
  auto& s = Settings::instance();

  // --- picker portalu z SD ---
  if (mode_ == Mode::PickPortal) {
    int n = (int)portals_.size();
    switch (ev.key) {
      case Key::Up:   if (pickSel_ > 0) pickSel_--; break;
      case Key::Down: if (pickSel_ < n - 1) pickSel_++; break;
      case Key::Back: mode_ = Mode::List; break;
      case Key::Select:
        if (n > 0) {
          if (pickKind_ == K_PortalTwin)       s.setPortalEvilTwin(portals_[pickSel_]);
          else if (pickKind_ == K_PortalKarma) s.setPortalKarma(portals_[pickSel_]);
          else                                 s.setPortalFakeAp(portals_[pickSel_]);
          mode_ = Mode::List;
        }
        break;
      default: break;
    }
    if (mgr_) mgr_->invalidate();
    return;
  }

  // --- edycja tekstu (nazwa AP lub nazwa BadBLE) ---
  if (mode_ == Mode::EditText) {
    if (ev.key == Key::Back) { mode_ = Mode::List; if (mgr_) mgr_->invalidate(); return; }
    if (ev.key == Key::Select) {
      if (editKind_ == K_ApName) s.setApName(buf_);
      else if (editKind_ == K_BleName) s.setBleName(buf_);
      mode_ = Mode::List; if (mgr_) mgr_->invalidate(); return;
    }
    if (ev.key == Key::Char) {
      if (ev.ch == 8 || ev.ch == 127) { if (buf_.length()) buf_.remove(buf_.length() - 1); }
      else if (ev.ch >= 32 && ev.ch < 127 && buf_.length() < 31) buf_ += ev.ch;
      if (mgr_) mgr_->invalidate();
    }
    return;
  }

  // --- lista ustawień (nawigacja pomija nagłówki) ---
  switch (ev.key) {
    case Key::Up:   moveSel(-1); break;
    case Key::Down: moveSel(+1); break;
    case Key::Back: if (mgr_) mgr_->pop(); return;
    case Key::Select:
      switch (kRows[selected_].kind) {
        case K_Beep:    s.setBeepEnabled(!s.beepEnabled()); break;
        case K_UsbMsc:  s.setUsbMscEnabled(!s.usbMscEnabled());  // tryb USB ustala się na starcie -> restart
                        break;
        case K_Theme:   s.setTheme((s.theme() + 1) % theme::TH_COUNT); break;
        case K_Lang:    s.setLanguage(s.language() == LANG_PL ? LANG_EN : LANG_PL); break;
        case K_ApName:  editKind_ = K_ApName;  buf_ = s.apName();  mode_ = Mode::EditText; break;
        case K_PortalFake: pickKind_ = K_PortalFake; loadPortals(); mode_ = Mode::PickPortal; break;
        case K_PortalTwin: pickKind_ = K_PortalTwin; loadPortals(); mode_ = Mode::PickPortal; break;
        case K_PortalKarma: pickKind_ = K_PortalKarma; loadPortals(); mode_ = Mode::PickPortal; break;
        case K_BleName: editKind_ = K_BleName; buf_ = s.bleName(); mode_ = Mode::EditText; break;
        default: break;
      }
      if (mgr_) mgr_->invalidate();
      break;
    default: break;
  }
}

void SettingsModule::draw(M5GFX& g) {
  auto& hal = Hal::instance();
  auto& s = Settings::instance();
  ui::drawStatusBar(g, tr("Ustawienia"), hal.sdReady(), hal.batteryLevel(), hal.isCharging());

  // --- ekran pickera portalu ---
  if (mode_ == Mode::PickPortal) {
    ui::drawList(g, (int)portals_.size(), pickSel_,
      [&](M5GFX& gg, int idx, int x, int y, int w, int h, bool sel) {
        gg.setTextSize(1); gg.setTextDatum(middle_left);
        gg.setTextColor(sel ? theme::ACCENT : theme::FG, sel ? theme::BARBG : theme::BG);
        gg.drawString(portals_[idx], x + 6, y + h / 2);
      });
    ui::drawKeyHints(g, "[`]Anuluj|[;/.]Nawig|[OK]Wybierz");
    return;
  }

  // Wartość wyświetlana dla danego ustawienia.
  auto valueFor = [&](int kind, bool& isBool, bool& on) -> String {
    isBool = false; on = false;
    switch (kind) {
      case K_Beep:    isBool = true; on = s.beepEnabled(); return on ? "ON" : "OFF";
      case K_UsbMsc: { isBool = true; on = s.usbMscEnabled();
                       // "(restart)" gdy ustawienie != aktualny tryb USB z bootu
                       // (SD Viewer przełącza HID<->MSC dopiero po restarcie).
                       bool bootMsc = usbMscAvailable();
                       if (on)  return bootMsc ? String("ON")  : String("ON ")  + tr("(restart)");
                       else     return bootMsc ? String("OFF ") + tr("(restart)") : String("OFF"); }
      case K_Theme:   return theme::themeName(s.theme());
      case K_Lang:    return langName(s.language());
      case K_ApName:  return s.apName();
      case K_PortalFake: return s.portalFakeAp();
      case K_PortalTwin: return s.portalEvilTwin();
      case K_PortalKarma: return s.portalKarma();
      case K_BleName: return s.bleName();
    }
    return "";
  };

  const int top = theme::STATUS_H + 2;
  const int bottom = BORUTA_SCREEN_H - theme::FOOTER_H;
  g.fillRect(0, top, BORUTA_SCREEN_W, bottom - top, theme::BG);
  g.setTextSize(1);

  const int rowH = 13;
  const int visRows = (bottom - top) / rowH;
  // Okno przewijania: utrzymaj zaznaczenie widoczne (wcześniej brak przewijania =
  // sekcja BLE wypadała pod stopkę). Dociągnij nagłówek grupy nad górny wiersz,
  // ale bez wypychania zaznaczenia pod dół (re-clamp).
  if (selected_ < scroll_) scroll_ = selected_;
  if (selected_ >= scroll_ + visRows) scroll_ = selected_ - visRows + 1;
  if (scroll_ < 0) scroll_ = 0;
  while (scroll_ > 0 && kRows[scroll_ - 1].header) --scroll_;
  if (selected_ >= scroll_ + visRows) scroll_ = selected_ - visRows + 1;
  if (scroll_ < 0) scroll_ = 0;

  int y = top + 1;
  for (int i = scroll_; i < kNumRows && i < scroll_ + visRows; ++i) {
    const DRow& r = kRows[i];
    if (r.header) {
      // Separator kategorii: etykieta w DIM + cienka linia.
      g.setTextDatum(middle_left);
      g.setTextColor(theme::DIM, theme::BG);
      ui::drawAuto(g, tr(r.label), 4, y + rowH / 2, theme::DIM);
      int lx = 4 + g.textWidth(r.label) + 6;
      g.drawFastHLine(lx, y + rowH / 2, BORUTA_SCREEN_W - lx - 4, theme::BARBG);
      y += rowH;
      continue;
    }
    bool sel = (i == selected_);
    if (sel) g.fillRect(0, y, BORUTA_SCREEN_W, rowH, theme::BARBG);
    g.setTextDatum(middle_left);
    g.setTextColor(sel ? theme::ACCENT : theme::FG, sel ? theme::BARBG : theme::BG);
    ui::drawAuto(g, tr(r.label), 10, y + rowH / 2, sel ? theme::ACCENT : theme::FG);

    bool isBool, on;
    String v = valueFor(r.kind, isBool, on);
    bool editingThis = (mode_ == Mode::EditText) && sel;
    if (editingThis) v = buf_ + "_";
    if (v.length() > 18) v = v.substring(0, 18);
    uint16_t vc = isBool ? (on ? theme::OK : theme::DIM)
                         : (editingThis ? theme::WARN : theme::FG);
    g.setTextDatum(middle_right);
    g.setTextColor(vc, sel ? theme::BARBG : theme::BG);
    g.drawString(v, BORUTA_SCREEN_W - 6, y + rowH / 2);
    y += rowH;
  }

  if (mode_ == Mode::EditText)
    ui::drawKeyHints(g, "[`]Anuluj|[Enter]Zapisz|wpisz tekst");
  else
    ui::drawKeyHints(g, "[`]Wstecz|[;/.]Nawig|[OK]Zmien");
}

}  // namespace boruta
