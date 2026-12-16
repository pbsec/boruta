#include "modules/ble/BleDetail.h"

#include "boruta_config.h"
#include "core/ModuleManager.h"
#include "modules/ble/BleGatt.h"
#include "modules/ble/BleImpersonate.h"
#include "ui/Theme.h"
#include "ui/Ui.h"
#include "core/i18n.h"

namespace boruta {

static const char* companyName(uint16_t c) {
  switch (c) {
    case 0x004C: return "Apple";
    case 0x0075: return "Samsung";
    case 0x0006: return "Microsoft";
    case 0x00E0: return "Google";
    case 0x0059: return "Nordic";
    case 0x0499: return "Ruuvi";
    default:     return nullptr;
  }
}

void BleDetail::handleKey(const InputEvent& ev) {
  if (ev.key == Key::Back) { if (mgr_) mgr_->pop(); return; }
  if ((ev.key == Key::Select) || (ev.key == Key::Char && ev.ch == 'c')) {
    if (mgr_) mgr_->push(new BleGatt(info_.mac, info_.addrType));   // connect + GATT
  } else if (ev.key == Key::Char && ev.ch == 's') {
    if (mgr_) mgr_->push(new BleImpersonate(info_, BleImpersonate::Mode::Spoof));
  } else if (ev.key == Key::Char && ev.ch == 'x') {
    if (mgr_) mgr_->push(new BleImpersonate(info_, BleImpersonate::Mode::Dos));
  }
}

void BleDetail::draw(M5GFX& g) {
  auto& hal = Hal::instance();
  ui::drawStatusBar(g, "BLE / Urzadzenie", hal.sdReady(), hal.batteryLevel(), hal.isCharging());

  const int top = theme::STATUS_H + 2;
  g.fillRect(0, top, BORUTA_SCREEN_W, BORUTA_SCREEN_H - top - theme::FOOTER_H, theme::BG);
  g.setTextSize(1);
  g.setTextDatum(top_left);

  int y = top;
  auto line = [&](const char* label, const String& val, uint16_t col = theme::FG) {
    g.setTextColor(theme::DIM, theme::BG);
    g.drawString(tr(label), 3, y);
    g.setTextColor(col, theme::BG);
    g.drawString(tr(val.c_str()), 62, y);
    y += 12;
  };

  line("Nazwa", info_.name.length() ? info_.name : String("(brak)"), theme::ACCENT);
  line("MAC", info_.mac);
  line("RSSI", String(info_.rssi) + " dBm");

  String comp;
  const char* cn = companyName(info_.company);
  if (info_.company) {
    char hx[8]; snprintf(hx, sizeof(hx), "0x%04X", info_.company);
    comp = cn ? (String(cn) + " (" + hx + ")") : String(hx);
  } else comp = "(brak)";
  line("Producent", comp);

  if (info_.tracker.length())
    line("Tracker", info_.tracker, theme::WARN);

  // Usługi (mogą być długie — zawijamy w 2 linie)
  ui::drawAuto(g, tr("Uslugi"), 3, y, theme::DIM);
  g.setTextColor(theme::FG, theme::BG);
  String s = info_.svc.length() ? info_.svc : String("(brak)");
  if (s.length() > 28) {
    g.drawString(s.substring(0, 28), 62, y); y += 12;
    g.drawString(s.substring(28, min((int)s.length(), 56)), 62, y);
  } else {
    g.drawString(s, 62, y);
  }

  ui::drawKeyHints(g, "[`]Wstecz|[OK]GATT|[S]poof|[X]DoS");   // jedna linia (mieści się)
}

}  // namespace boruta
