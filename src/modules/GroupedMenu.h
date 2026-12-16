// GroupedMenu.h — wspólna baza list z separatorami kategorii (styl Ustawień):
// przewijanie, kursor pomijający nagłówki, wyszarzanie wg sprzętu. Podklasa
// wypełnia rows_ w konstruktorze i podaje barText(). Metody inline w ciele klasy
// (implicit inline — bezpieczne przy włączeniu w wielu jednostkach kompilacji).
#pragma once

#include <functional>
#include <vector>

#include "boruta_config.h"
#include "core/Module.h"
#include "core/ModuleManager.h"
#include "core/i18n.h"
#include "ui/Theme.h"
#include "ui/Ui.h"

namespace boruta {

class GroupedMenu : public Module {
 public:
  void handleKey(const InputEvent& ev) override {
    switch (ev.key) {
      case Key::Up:   moveSel(-1); break;
      case Key::Down: moveSel(+1); break;
      case Key::Back: if (mgr_) mgr_->pop(); return;
      case Key::Select: {
        if (selected_ < 0 || selected_ >= (int)rows_.size()) break;
        const Row& r = rows_[selected_];
        if (r.header) break;
        if (greyed(r))  { note_ = "brak wymaganego modulu"; break; }
        if (!r.factory) { note_ = r.note[0] ? r.note : "wkrotce"; break; }
        if (mgr_) mgr_->push(r.factory());
        return;
      }
      default: break;
    }
    if (mgr_) mgr_->invalidate();
  }

  void draw(M5GFX& g) override {
    auto& hal = Hal::instance();
    ui::drawStatusBar(g, barText(), hal.sdReady(), hal.batteryLevel(), hal.isCharging());

    const int top = theme::STATUS_H + 2;
    const int bottom = BORUTA_SCREEN_H - theme::FOOTER_H;
    g.fillRect(0, top, BORUTA_SCREEN_W, bottom - top, theme::BG);
    g.setTextSize(1);

    const int rowH = 12;
    int rows = (bottom - top) / rowH;

    // utrzymaj kursor w widocznym oknie...
    if (selected_ < scroll_) scroll_ = selected_;
    if (selected_ >= scroll_ + rows) scroll_ = selected_ - rows + 1;
    if (scroll_ < 0) scroll_ = 0;
    // ...i dociągnij nagłówek grupy nad górnym wierszem (fix: nagłówek 1. grupy
    // znikał po powrocie na górę, bo scroll_ zatrzymywał się na 1. wybieralnym).
    while (scroll_ > 0 && rows_[scroll_ - 1].header) --scroll_;
    // ...ale dociągnięcie nagłówka NIE może wypchnąć zaznaczenia pod dół (inaczej
    // ostatnia pozycja grupy, np. TV-B-Gone, stawała się niewidoczna). Re-clamp:
    if (selected_ >= scroll_ + rows) scroll_ = selected_ - rows + 1;

    for (int i = 0; i < rows && (scroll_ + i) < (int)rows_.size(); ++i) {
      int idx = scroll_ + i;
      const Row& r = rows_[idx];
      int y = top + i * rowH;

      if (r.header) {
        g.setTextDatum(middle_left);
        g.setTextColor(theme::DIM, theme::BG);
        const char* hl = tr(r.label);
        ui::drawAuto(g, hl, 4, y + rowH / 2, theme::DIM);
        int lx = 4 + g.textWidth(hl) + 6;
        g.drawFastHLine(lx, y + rowH / 2, BORUTA_SCREEN_W - lx - 4, theme::BARBG);
        continue;
      }

      bool sel = (idx == selected_);
      bool grey = greyed(r);
      bool soon = (!r.factory && !grey);
      if (sel) g.fillRect(0, y, BORUTA_SCREEN_W, rowH, theme::BARBG);
      uint16_t col = grey ? theme::DIM : (sel ? theme::ACCENT : theme::FG);
      g.setTextDatum(middle_left);
      g.setTextColor(col, sel ? theme::BARBG : theme::BG);
      ui::drawAuto(g, tr(r.label), 12, y + rowH / 2, col);

      const char* tag = grey ? "[modul]" : (soon ? (r.note[0] ? r.note : "[wkrotce]") : nullptr);
      if (tag) {
        g.setTextDatum(middle_right);
        g.setTextColor(theme::DIM, sel ? theme::BARBG : theme::BG);
        g.drawString(tr(tag), BORUTA_SCREEN_W - 6, y + rowH / 2);
      }
    }

    // Stopka: jeśli jest komunikat (note_) -> pokaż go; inaczej jednolity styl
    // nawiasowy z kolorowaniem klawiszy (spójny z dashboardami, wielkie litery).
    if (note_[0]) ui::drawFooter(g, note_);
    else          ui::drawKeyHints(g, "[;/.]Nawig|[OK]Wybor|[`]Wstecz");
  }

 protected:
  struct Row {
    bool header;
    const char* label;
    uint8_t requiredHw;
    std::function<Module*()> factory;  // nullptr = "wkrótce" (dla wiersza)
    const char* note;
  };

  // Pomocniki budowania wierszy.
  static Row H(const char* l) { return {true, l, HW_NONE, nullptr, ""}; }
  static Row M(const char* l, std::function<Module*()> f, const char* note = "") {
    return {false, l, HW_NONE, f, note};
  }
  static Row SOON(const char* l, uint8_t hw = HW_NONE, const char* note = "") {
    return {false, l, hw, nullptr, note};
  }
  // Launchable + wymagany sprzęt: szare (i niewywoływalne) dopóki sprzęt niewykryty,
  // po wykryciu (availableHw_) działa jak M().
  static Row MHw(const char* l, uint8_t hw, std::function<Module*()> f, const char* note = "") {
    return {false, l, hw, f, note};
  }

  virtual const char* barText() const = 0;

  bool greyed(const Row& r) const { return (r.requiredHw & ~availableHw_) != 0; }

  void initCursor() {
    for (int i = 0; i < (int)rows_.size(); ++i)
      if (!rows_[i].header) { selected_ = i; return; }
  }

  void moveSel(int dir) {
    int n = (int)rows_.size();
    if (n == 0) return;
    int i = selected_;
    for (int steps = 0; steps < n; ++steps) {   // zawijanie: ostatnia<->pierwsza
      i += dir;
      if (i < 0) i = n - 1;
      else if (i >= n) i = 0;
      if (!rows_[i].header) { selected_ = i; note_ = ""; return; }
    }
  }

  std::vector<Row> rows_;
  int selected_ = 0;
  int scroll_ = 0;
  uint8_t availableHw_ = HW_NONE;   // TODO: detekcja capów/modułów (hot-swap)
  const char* note_ = "";
};

}  // namespace boruta
