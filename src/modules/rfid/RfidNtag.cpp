#include "modules/rfid/RfidNtag.h"

#include <SD.h>
#include <cstring>

#include "boruta_config.h"
#include "core/ModuleManager.h"
#include "hal/Hal.h"
#include "modules/rfid/RfidCore.h"
#include "ui/Theme.h"
#include "ui/Ui.h"

namespace boruta {

static String uidHexPlain(const RfidUid& u) {
  static const char* h = "0123456789ABCDEF";
  String s; for (uint8_t i = 0; i < u.size; ++i) { s += h[u.uid[i] >> 4]; s += h[u.uid[i] & 0xF]; }
  return s;
}

void RfidNtag::onEnter() { rfidBegin(); st_ = St::Idle; savedName_ = ""; }

void RfidNtag::save() {
  if (!Hal::instance().sdReady()) return;
  Hal::instance().ensureDir(BORUTA_ROOT "/rfid");
  String path = String(BORUTA_ROOT) + "/rfid/" + uidHexPlain(uid_) + "_ntag.bin";
  File f = SD.open(path, FILE_WRITE);
  if (!f && Hal::instance().sdRemount()) f = SD.open(path, FILE_WRITE);
  if (f) { f.write(data_, readPages_ * 4); f.close(); savedName_ = uidHexPlain(uid_) + "_ntag.bin"; }
}

void RfidNtag::tick(uint32_t now) {
  if (st_ == St::Idle && now - lastPoll_ > 300) {
    lastPoll_ = now;
    RfidUid u;
    if (rfidDriver().readCard(u)) {
      uid_ = u;
      PiccType t = rfidDriver().piccType(u.sak);
      if (t != PiccType::MifareUltralight) {         // SAK 0x00 = UL/NTAG
        st_ = St::Unsupported; if (mgr_) mgr_->invalidate(); return;
      }
      // GET_VERSION -> pojemność (bajt storage-size = ver[6])
      uint8_t ver[8];
      if (rfidDriver().getVersion(ver)) {
        switch (ver[6]) {
          case 0x0F: totalPages_ = 45;  model_ = "NTAG213"; break;
          case 0x11: totalPages_ = 135; model_ = "NTAG215"; break;
          case 0x13: totalPages_ = 231; model_ = "NTAG216"; break;
          case 0x0B: totalPages_ = 20;  model_ = "UL EV1 11"; break;
          case 0x0E: totalPages_ = 41;  model_ = "UL EV1 21"; break;
          default:   totalPages_ = 16;  model_ = "Ultralight"; break;
        }
      } else { totalPages_ = 16; model_ = "Ultralight"; }

      rfidDriver().wakeCard(u);                        // re-select po GET_VERSION
      // dump stron (READ zwraca 4 strony = 16 B); bez auth, bez re-selectu
      memset(data_, 0, sizeof(data_));
      readPages_ = 0;
      for (int p = 0; p < totalPages_; p += 4) {
        uint8_t buf[16];
        if (!rfidDriver().readBlock((uint8_t)p, buf)) break;
        int bytes = (totalPages_ - p) >= 4 ? 16 : (totalPages_ - p) * 4;
        memcpy(&data_[p * 4], buf, bytes);
        readPages_ = p + (bytes / 4);
      }
      rfidDriver().haltA();
      save();
      st_ = St::Done;
      Hal::instance().notifyLoot();
      if (mgr_) mgr_->invalidate();
    }
  }
  if (now - lastDraw_ > 400) { lastDraw_ = now; if (mgr_) mgr_->invalidate(); }
}

void RfidNtag::handleKey(const InputEvent& ev) {
  if (ev.key == Key::Back) { if (mgr_) mgr_->pop(); return; }
  if ((ev.key == Key::Select || (ev.key == Key::Char && ev.ch == 'r')) && st_ != St::Idle) {
    st_ = St::Idle; savedName_ = "";
    if (mgr_) mgr_->invalidate();
  }
}

void RfidNtag::draw(M5GFX& g) {
  auto& hal = Hal::instance();
  ui::drawStatusBar(g, title(), hal.sdReady(), hal.batteryLevel(), hal.isCharging());

  const int top = theme::STATUS_H + 2;
  g.setTextSize(1); g.setTextDatum(top_left);
  ui::clearOnChange(g, (int)st_, lastSig_);
  int y = top;

  const char* status = st_ == St::Idle ? "Przyloz NTAG/Ultralight..."
                     : st_ == St::Done ? "GOTOWE" : "Nieobslugiwana karta";
  ui::drawStatusWord(g, y, status, st_ == St::Done ? theme::OK : theme::DIM, 26); y += 16;

  if (st_ == St::Done) {
    ui::drawField(g, y, "UID", uidHexPlain(uid_), theme::ACCENT, 64, 20); y += 12;
    ui::drawField(g, y, "Model", String(model_), theme::FG, 64, 16); y += 12;
    ui::drawField(g, y, "Strony", String(readPages_) + "/" + String(totalPages_), theme::FG, 64, 10); y += 12;
    ui::drawField(g, y, "Bajty", String(readPages_ * 4), theme::FG, 64, 10); y += 12;
    if (savedName_.length())
      ui::drawStatusWord(g, y, (String("> ") + savedName_).c_str(), theme::OK, 30);
  }

  ui::drawKeyHints(g, st_ != St::Idle ? "[`]Wstecz|[OK]Nowy" : "[`]Wstecz");
}

}  // namespace boruta
