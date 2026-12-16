#include "modules/rfid/RfidWriteUid.h"

#include "boruta_config.h"
#include "core/ModuleManager.h"
#include "hal/Hal.h"
#include "modules/rfid/RfidCore.h"
#include "modules/rfid/RfidMifare.h"
#include "ui/Theme.h"
#include "ui/Ui.h"
#include "core/i18n.h"

namespace boruta {

static int hexVal(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  return -1;
}
static String uidHex(const RfidUid& u) {
  static const char* h = "0123456789ABCDEF";
  String s; for (uint8_t i = 0; i < u.size; ++i) { s += h[u.uid[i] >> 4]; s += h[u.uid[i] & 0xF]; }
  return s;
}

void RfidWriteUid::onEnter() { rfidBegin(); haveCard_ = false; buf_ = ""; msg_ = ""; }

void RfidWriteUid::tick(uint32_t now) {
  if (!haveCard_ && now - lastPoll_ > 300) {
    lastPoll_ = now;
    RfidUid u;
    if (rfidDriver().readCard(u)) {
      cur_ = u; haveCard_ = true;
      if (buf_.isEmpty() && u.size >= 4) buf_ = uidHex(u).substring(0, 8);  // podpowiedz bieżący
      rfidDriver().haltA();
      if (mgr_) mgr_->invalidate();
    }
  }
  if (now - lastDraw_ > 400) { lastDraw_ = now; if (mgr_) mgr_->invalidate(); }
}

void RfidWriteUid::doWrite() {
  if (buf_.length() != 8) { msg_ = "UID = 8 hex (4 bajty)"; msgColor_ = theme::WARN; return; }
  uint8_t uid[4];
  for (int i = 0; i < 4; ++i) {
    int hi = hexVal(buf_[i * 2]), lo = hexVal(buf_[i * 2 + 1]);
    if (hi < 0 || lo < 0) { msg_ = "Zle znaki hex"; msgColor_ = theme::WARN; return; }
    uid[i] = (uint8_t)((hi << 4) | lo);
  }
  uint8_t blk0[16];
  rfid::buildBlock0(uid, blk0);

  // Auto-detekcja i zapis: gen1a -> gen2 -> gen4 -> gen3 (unified w sterowniku).
  static const uint8_t FF[6] = {0xFF,0xFF,0xFF,0xFF,0xFF,0xFF};  // klucz pustej magic (gen2)
  const char* gen = "";
  rfidDriver().magicWriteBlock0(blk0, FF, &gen);

  // WERYFIKACJA GRUNTOWA: ponowny odczyt UID (WUPA+select). Niezależna od tego, czy
  // gen3/gen4 potwierdziły ACK — liczy się realny UID na karcie po zapisie.
  RfidUid chk; bool match = false;
  if (rfidDriver().wakeCard(chk) && chk.size >= 4)
    match = (chk.uid[0] == uid[0] && chk.uid[1] == uid[1] && chk.uid[2] == uid[2] && chk.uid[3] == uid[3]);
  rfidDriver().haltA();

  if (match) {
    msg_ = String("ZAPISANO (") + (gen[0] ? gen : "gen3/4?") + ")";
    msgColor_ = theme::OK; Hal::instance().notifyLoot(); haveCard_ = false;
  } else {
    msg_ = "Nie magic / blad"; msgColor_ = theme::DANGER;
  }
}

void RfidWriteUid::handleKey(const InputEvent& ev) {
  if (ev.key == Key::Back) { if (mgr_) mgr_->pop(); return; }
  if (ev.key == Key::Select) { doWrite(); if (mgr_) mgr_->invalidate(); return; }
  if (ev.key == Key::Char) {
    if (ev.ch == 8 || ev.ch == 127) { if (buf_.length()) buf_.remove(buf_.length() - 1); }
    else if (hexVal(ev.ch) >= 0 && buf_.length() < 8) buf_ += (char)toupper(ev.ch);
    msg_ = "";
    if (mgr_) mgr_->invalidate();
  }
}

void RfidWriteUid::draw(M5GFX& g) {
  auto& hal = Hal::instance();
  ui::drawStatusBar(g, title(), hal.sdReady(), hal.batteryLevel(), hal.isCharging());

  const int top = theme::STATUS_H + 2;
  g.setTextSize(1); g.setTextDatum(top_left);
  ui::clearOnChange(g, (haveCard_ ? 1 : 0) + (msg_.length() ? 2 : 0), lastSig_);
  int y = top;

  ui::drawStatusWord(g, y, haveCard_ ? "Karta wykryta" : "Przyloz magic card...",
                     haveCard_ ? theme::OK : theme::DIM, 24); y += 15;
  if (haveCard_) { ui::drawField(g, y, "Teraz", uidHex(cur_), theme::DIM, 60, 20); y += 12; }
  ui::drawField(g, y, "Nowy UID", buf_ + "_", theme::WARN, 70, 12); y += 14;

  if (msg_.length()) { g.setTextColor(msgColor_, theme::BG); g.drawString(msg_, 6, y); y += 14; }

  g.setTextColor(theme::DANGER, theme::BG);
  g.drawString(tr("ZAPIS! magic gen1-4."), 6, BORUTA_SCREEN_H - theme::FOOTER_H - 10);
  ui::drawKeyHints(g, "[`]Wstecz|[Enter]Zapisz|hex");
}

}  // namespace boruta
