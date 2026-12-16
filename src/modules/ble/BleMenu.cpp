#include "modules/ble/BleMenu.h"

#include "core/ModuleManager.h"
#include "modules/ble/BadBle.h"
#include "modules/ble/BleScan.h"
#include "modules/ble/BleSpam.h"
#include "ui/Theme.h"
#include "ui/Ui.h"

namespace boruta {

static const char* kItems[] = { "Skan urzadzen", "Spam Pairing", "BadBLE (HID)" };
static const int kCount = 3;

void BleMenu::handleKey(const InputEvent& ev) {
  switch (ev.key) {
    case Key::Up:   selected_ = ui::clampSelection(selected_ - 1, kCount); break;
    case Key::Down: selected_ = ui::clampSelection(selected_ + 1, kCount); break;
    case Key::Back: if (mgr_) mgr_->pop(); return;
    case Key::Select:
      if (!mgr_) return;
      if (selected_ == 0) mgr_->push(new BleScan());
      else if (selected_ == 1) mgr_->push(new BleSpam());
      else if (selected_ == 2) mgr_->push(new BadBle());
      return;
    default: break;
  }
}

void BleMenu::draw(M5GFX& g) {
  auto& hal = Hal::instance();
  ui::drawStatusBar(g, "Bluetooth (BLE)", hal.sdReady(), hal.batteryLevel(), hal.isCharging());
  ui::drawList(g, kCount, selected_,
    [&](M5GFX& gg, int idx, int x, int y, int w, int h, bool sel) {
      gg.setTextSize(1); gg.setTextDatum(middle_left);
      gg.setTextColor(sel ? theme::ACCENT : theme::FG, sel ? theme::BARBG : theme::BG);
      gg.drawString(kItems[idx], x + 8, y + h / 2);
    });
  ui::drawKeyHints(g, "[`]Wstecz|[;/.]Nawig|[OK]Wybierz");
}

}  // namespace boruta
