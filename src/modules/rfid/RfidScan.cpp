#include "modules/rfid/RfidScan.h"

#include <SD.h>

#include "boruta_config.h"
#include "core/ModuleManager.h"
#include "hal/Hal.h"
#include "modules/rfid/RfidCore.h"
#include "ui/Theme.h"
#include "ui/Ui.h"
#include "core/i18n.h"

namespace boruta {

static String uidHex(const RfidUid& u) {
  static const char* h = "0123456789ABCDEF";
  String s; s.reserve(u.size * 3);
  for (uint8_t i = 0; i < u.size; ++i) {
    if (i) s += ':';
    s += h[u.uid[i] >> 4]; s += h[u.uid[i] & 0xF];
  }
  return s;
}

void RfidScan::onEnter() {
  reader_ = rfidBegin();
  if (reader_ && Hal::instance().sdReady()) Hal::instance().ensureDir(BORUTA_ROOT "/rfid");
}

void RfidScan::tick(uint32_t now) {
  if (reader_ && now - lastPoll_ > 250) {
    lastPoll_ = now;
    RfidUid u;
    if (rfidDriver().readCard(u)) {
      String hex = uidHex(u);
      if (hex != lastUidHex_) {                 // nowa karta (dedupe)
        last_ = u;
        lastType_ = rfidDriver().piccType(u.sak);
        lastUidHex_ = hex;
        haveCard_ = true;
        ++count_;
        Hal::instance().notifyLoot();
        saveLoot();
        if (mgr_) mgr_->invalidate();
      }
      rfidDriver().haltA();                      // uśpij — jeden odczyt na przyłożenie
    }
  }
  if (now - lastDraw_ > 400) { lastDraw_ = now; if (mgr_) mgr_->invalidate(); }
}

void RfidScan::saveLoot() {
  if (!Hal::instance().sdReady()) return;
  Hal::instance().ensureDir(BORUTA_ROOT "/rfid");
  String path = String(BORUTA_ROOT) + "/rfid/scans.log";
  File f = SD.open(path, FILE_APPEND);
  if (!f && Hal::instance().sdRemount()) f = SD.open(path, FILE_APPEND);
  if (f) {
    char line[96];
    snprintf(line, sizeof(line), "%lu UID=%s ATQA=%04X SAK=%02X %s",
             (unsigned long)millis(), lastUidHex_.c_str(), last_.atqa, last_.sak,
             piccTypeName(lastType_));
    f.println(line); f.close();
  }
}

void RfidScan::handleKey(const InputEvent& ev) {
  if (ev.key == Key::Back) { if (mgr_) mgr_->pop(); return; }
  if (ev.key == Key::Char && ev.ch == 'r') {    // wyczyść ostatni (pozwól ponownie zapisać)
    lastUidHex_ = ""; haveCard_ = false;
    if (mgr_) mgr_->invalidate();
  }
}

void RfidScan::draw(M5GFX& g) {
  auto& hal = Hal::instance();
  ui::drawStatusBar(g, title(), hal.sdReady(), hal.batteryLevel(), hal.isCharging());

  const int top = theme::STATUS_H + 2;
  g.setTextSize(1); g.setTextDatum(top_left);
  ui::clearOnChange(g, !reader_ ? 2 : (haveCard_ ? 1 : 0), lastSig_);   // anty-residue

  if (!reader_) {
    ui::drawAuto(g, tr("Czytnik niewykryty.       "), 6, top + 6, theme::DANGER);
    g.setTextColor(theme::DIM, theme::BG);
    g.drawString(tr("WS1850S na I2C 0x28 (Grove)"), 6, top + 22);   // ASCII
    ui::drawAuto(g, tr("Sprawdz polaczenie Port A. "), 6, top + 34, theme::DIM);
    ui::drawKeyHints(g, "[`]Wstecz");
    return;
  }

  int y = top;
  ui::drawStatusWord(g, y, haveCard_ ? "Karta wykryta" : "Przyloz karte...",
                     haveCard_ ? theme::OK : theme::DIM, 18); y += 16;

  if (haveCard_) {
    ui::drawField(g, y, "UID", lastUidHex_, theme::ACCENT, 60, 24); y += 12;
    ui::drawField(g, y, "Typ", piccTypeName(lastType_), theme::FG, 60, 24); y += 12;
    char meta[20];
    snprintf(meta, sizeof(meta), "%04X", last_.atqa);
    ui::drawField(g, y, "ATQA", meta, theme::DIM, 60, 10); y += 12;
    snprintf(meta, sizeof(meta), "%02X (%dB)", last_.sak, last_.size);
    ui::drawField(g, y, "SAK", meta, theme::DIM, 60, 12); y += 12;
  }

  g.setTextColor(theme::WARN, theme::BG);

  ui::drawKeyHints(g, "[`]Wstecz|[R]Reset");
}

}  // namespace boruta
