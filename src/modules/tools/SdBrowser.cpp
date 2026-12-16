#include "modules/tools/SdBrowser.h"

#include <SD.h>

#include "boruta_config.h"
#include "core/ModuleManager.h"
#include "ui/Theme.h"
#include "ui/Ui.h"
#include "core/i18n.h"

namespace boruta {

static String baseName(const String& full) {
  int s = full.lastIndexOf('/');
  return (s < 0) ? full : full.substring(s + 1);
}

void SdBrowser::onEnter() {
  if (path_ != "/") Hal::instance().ensureDir(path_.c_str());   // np. /boruta/rfid
  listDir();
}

void SdBrowser::listDir() {
  entries_.clear();
  selected_ = 0;
  confirmDelete_ = false;
  if (!Hal::instance().sdReady()) return;

  File d = SD.open(path_);
  if (!d || !d.isDirectory()) { if (d) d.close(); return; }
  for (File f = d.openNextFile(); f; f = d.openNextFile()) {
    Entry e;
    e.name = baseName(String(f.name()));
    e.dir = f.isDirectory();
    e.size = f.isDirectory() ? 0 : (uint32_t)f.size();
    entries_.push_back(e);
    f.close();
  }
  d.close();
}

void SdBrowser::cdInto(const String& name) {
  if (path_.endsWith("/")) path_ += name; else path_ += "/" + name;
  listDir();
}

void SdBrowser::cdUp() {
  if (path_ == root_ || path_ == "/") { if (mgr_) mgr_->pop(); return; }  // „podłoga" -> wyjdź
  int s = path_.lastIndexOf('/');
  String parent = (s <= 0) ? "/" : path_.substring(0, s);
  // nie wychodź powyżej root_ (gdy przeglądarka startuje z podkatalogu)
  path_ = (parent.length() < root_.length()) ? root_ : parent;
  listDir();
}

String SdBrowser::fullPath(const String& name) const {
  return path_.endsWith("/") ? path_ + name : path_ + "/" + name;
}

int SdBrowser::viewRows() const {
  return (BORUTA_SCREEN_H - theme::STATUS_H - theme::FOOTER_H - 4) / 10;
}

// Wczytaj plik do podglądu: tekst zawijany co ~39 znaków, znaki niedrukowalne jako
// '.', limit rozmiaru/linii (brak PSRAM). Binaria pokażą się jako kropki — do
// weryfikacji loot (22000/logi) w zupełności wystarcza.
void SdBrowser::openView(const String& name) {
  viewLines_.clear();
  viewScroll_ = 0;
  viewTrunc_ = false;
  viewName_ = name;

  File f = SD.open(fullPath(name), FILE_READ);
  if (!f) { viewLines_.push_back("(nie mozna otworzyc)"); mode_ = Mode::View; return; }

  const int WRAP = 39;
  const size_t CAP = 12 * 1024;
  const size_t MAXLINES = 600;
  String cur; size_t total = 0;
  auto flush = [&]() {
    if (viewLines_.size() < MAXLINES) viewLines_.push_back(cur);
    else viewTrunc_ = true;
    cur = "";
  };
  while (f.available() && total < CAP && viewLines_.size() < MAXLINES) {
    char c = (char)f.read(); ++total;
    if (c == '\r') continue;
    if (c == '\n') { flush(); continue; }
    if (c == '\t') c = ' ';
    else if (c < 32 || c > 126) c = '.';
    cur += c;
    if ((int)cur.length() >= WRAP) flush();
  }
  if (cur.length() && viewLines_.size() < MAXLINES) viewLines_.push_back(cur);
  if (f.available()) viewTrunc_ = true;
  f.close();
  if (viewLines_.empty()) viewLines_.push_back("(pusty plik)");
  mode_ = Mode::View;
}

void SdBrowser::handleKey(const InputEvent& ev) {
  // --- tryb podglądu pliku ---
  if (mode_ == Mode::View) {
    int vis = viewRows();
    int last = (int)viewLines_.size() - 1;
    switch (ev.key) {
      case Key::Up:    if (viewScroll_ > 0) viewScroll_--; break;
      case Key::Down:  if (viewScroll_ < last) viewScroll_++; break;
      case Key::Left:  viewScroll_ -= vis; if (viewScroll_ < 0) viewScroll_ = 0; break;   // strona w gore
      case Key::Right: viewScroll_ += vis; if (viewScroll_ > last) viewScroll_ = last; break; // strona w dol
      case Key::Back:  mode_ = Mode::List; viewLines_.clear(); break;
      default: break;
    }
    if (mgr_) mgr_->invalidate();
    return;
  }

  int n = (int)entries_.size();

  if (confirmDelete_) {
    if (ev.key == Key::Char && (ev.ch == 'y' || ev.ch == 'Y')) {
      if (n > 0 && !entries_[selected_].dir) {
        String full = path_.endsWith("/") ? path_ + entries_[selected_].name
                                          : path_ + "/" + entries_[selected_].name;
        SD.remove(full);
        listDir();
      }
    }
    confirmDelete_ = false;
    if (mgr_) mgr_->invalidate();
    return;
  }

  switch (ev.key) {
    case Key::Up:   selected_ = ui::clampSelection(selected_ - 1, n); break;
    case Key::Down: selected_ = ui::clampSelection(selected_ + 1, n); break;
    case Key::Back: cdUp(); return;
    case Key::Select:
      if (n > 0) {
        if (entries_[selected_].dir) cdInto(entries_[selected_].name);
        else { openView(entries_[selected_].name); if (mgr_) mgr_->invalidate(); }
      }
      return;
    case Key::Char:
      if (ev.ch == 'd' && n > 0 && !entries_[selected_].dir) confirmDelete_ = true;
      break;
    default: break;
  }
}

void SdBrowser::draw(M5GFX& g) {
  if (mode_ == Mode::View) { drawView(g); return; }
  drawList(g);
}

void SdBrowser::drawView(M5GFX& g) {
  auto& hal = Hal::instance();
  String t = "View: " + viewName_;
  if (t.length() > 34) t = t.substring(0, 34);
  ui::drawStatusBar(g, t.c_str(), hal.sdReady(), hal.batteryLevel(), hal.isCharging());

  const int top = theme::STATUS_H + 2;
  const int bottom = BORUTA_SCREEN_H - theme::FOOTER_H;
  g.fillRect(0, top, BORUTA_SCREEN_W, bottom - top, theme::BG);
  g.setTextSize(1);
  g.setTextDatum(top_left);

  int vis = viewRows();
  for (int i = 0; i < vis && (viewScroll_ + i) < (int)viewLines_.size(); ++i) {
    g.setTextColor(theme::FG, theme::BG);
    g.drawString(viewLines_[viewScroll_ + i], 4, top + i * 10);
  }

  char ft[48];
  int last = (int)viewLines_.size();
  bool pl = (lang() == LANG_PL);
  snprintf(ft, sizeof(ft), "%d-%d/%d%s  [;/.]  `%s",
           viewLines_.empty() ? 0 : viewScroll_ + 1,
           viewScroll_ + vis > last ? last : viewScroll_ + vis,
           last, viewTrunc_ ? (pl ? " (ciete)" : " (cut)") : "", pl ? "wstecz" : "back");
  ui::drawFooter(g, ft);
}

void SdBrowser::drawList(M5GFX& g) {
  auto& hal = Hal::instance();

  if (!hal.sdReady()) {
    ui::drawStatusBar(g, "Narzedzia / SD", false, hal.batteryLevel(), hal.isCharging());
    g.setTextColor(theme::WARN, theme::BG);
    g.setTextDatum(middle_center);
    g.drawString(tr("Brak karty SD"), BORUTA_SCREEN_W / 2, BORUTA_SCREEN_H / 2);
    ui::drawFooter(g, "` wstecz");
    return;
  }

  String t = "SD:" + path_;
  if (t.length() > 34) t = "SD:..." + path_.substring(path_.length() - 26);
  ui::drawStatusBar(g, t.c_str(), true, hal.batteryLevel(), hal.isCharging());

  ui::drawList(g, (int)entries_.size(), selected_,
    [&](M5GFX& gg, int idx, int x, int y, int w, int h, bool sel) {
      const Entry& e = entries_[idx];
      gg.setTextSize(1);
      gg.setTextDatum(middle_left);
      gg.setTextColor(sel ? theme::ACCENT : (e.dir ? theme::OK : theme::FG),
                      sel ? theme::BARBG : theme::BG);
      String nm = (e.dir ? "/" : " ") + e.name;
      if (nm.length() > 22) nm = nm.substring(0, 22);
      gg.drawString(nm, x + 4, y + h / 2);
      if (!e.dir) {
        gg.setTextDatum(middle_right);
        gg.setTextColor(theme::DIM, sel ? theme::BARBG : theme::BG);
        char sz[16];
        if (e.size < 1024) snprintf(sz, sizeof(sz), "%uB", (unsigned)e.size);
        else snprintf(sz, sizeof(sz), "%uK", (unsigned)(e.size / 1024));
        gg.drawString(sz, x + w - 4, y + h / 2);
      }
    });

  if (confirmDelete_)
    ui::drawFooter(g, "Usunac? y = tak / inny = nie");
  else
    ui::drawFooter(g, "OK otworz/wejdz  d usun  ` wyzej");
}

}  // namespace boruta
