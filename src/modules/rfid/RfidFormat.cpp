#include "modules/rfid/RfidFormat.h"

#include "boruta_config.h"
#include "core/ModuleManager.h"
#include "hal/Hal.h"
#include "modules/rfid/RfidCore.h"
#include "modules/rfid/RfidKeys.h"
#include "modules/rfid/RfidMifare.h"
#include "ui/Theme.h"
#include "ui/Ui.h"
#include "core/i18n.h"

namespace boruta {

static String uidHex(const RfidUid& u) {
  static const char* h = "0123456789ABCDEF";
  String s; for (uint8_t i = 0; i < u.size; ++i) { s += h[u.uid[i] >> 4]; s += h[u.uid[i] & 0xF]; }
  return s;
}

void RfidFormat::onEnter() { rfidBegin(); st_ = St::Idle; }

void RfidFormat::tick(uint32_t now) {
  if (st_ == St::Idle) {
    if (now - lastPoll_ > 300) {
      lastPoll_ = now;
      RfidUid u;
      if (rfidDriver().readCard(u)) {
        uid_ = u;
        PiccType t = rfidDriver().piccType(u.sak);
        sectorCount_ = (t == PiccType::MifareClassic1K) ? 16
                     : (t == PiccType::MifareClassic4K) ? 40
                     : (t == PiccType::MifareMini) ? 5 : 0;
        rfidDriver().haltA();
        st_ = sectorCount_ ? St::Confirm : St::Unsupported;
        if (mgr_) mgr_->invalidate();
      }
    }
  } else if (st_ == St::Running) {
    if (curSector_ < sectorCount_) {
      int s = curSector_;
      int fb = rfid::secFirstBlock(s), nb = rfid::secBlocks(s), tr = rfid::secTrailer(s);
      bool authed = true;
      if (!gen1a_) {
        rfidDriver().stopCrypto();
        RfidUid u;
        authed = rfidDriver().wakeCard(u) &&
                 rfidDriver().authenticate(0x60, (uint8_t)tr, rfid::kDefaultKeys[0], uid_);  // FF
      }
      if (authed) {
        uint8_t zero[16]; memset(zero, 0, 16);
        for (int b = fb; b < fb + nb - 1; ++b) {        // bloki danych (bez trailera)
          if (s == 0 && b == 0) continue;               // blok 0 (UID) zostaje
          rfidDriver().writeBlock((uint8_t)b, zero);
        }
        rfidDriver().writeBlock((uint8_t)tr, rfid::kDefaultTrailer);
        ++done_;
      }
      if (!gen1a_) { rfidDriver().stopCrypto(); rfidDriver().haltA(); }
      ++curSector_;
      if (mgr_) mgr_->invalidate();
    } else {
      rfidDriver().haltA();
      st_ = St::Done; Hal::instance().notifyLoot();
      if (mgr_) mgr_->invalidate();
    }
  }
  if (now - lastDraw_ > 300) { lastDraw_ = now; if (mgr_) mgr_->invalidate(); }
}

void RfidFormat::handleKey(const InputEvent& ev) {
  if (ev.key == Key::Back) { if (mgr_) mgr_->pop(); return; }
  if (ev.key == Key::Select) {
    if (st_ == St::Confirm) {
      gen1a_ = rfidDriver().magicUnlockGen1a();         // gen1a? -> backdoor, else auth FF
      if (!gen1a_) { RfidUid u; rfidDriver().wakeCard(u); }
      curSector_ = 0; done_ = 0; st_ = St::Running;
    } else if (st_ == St::Done || st_ == St::Unsupported) {
      st_ = St::Idle;                                   // nowa karta
    }
    if (mgr_) mgr_->invalidate();
  }
}

void RfidFormat::draw(M5GFX& g) {
  auto& hal = Hal::instance();
  ui::drawStatusBar(g, title(), hal.sdReady(), hal.batteryLevel(), hal.isCharging());
  const int top = theme::STATUS_H + 2;
  g.setTextSize(1); g.setTextDatum(top_left);
  ui::clearOnChange(g, (int)st_, lastSig_);
  int y = top;

  const char* status = st_ == St::Idle ? "Przyloz karte..."
                     : st_ == St::Confirm ? "[OK] = WYZERUJ?"
                     : st_ == St::Running ? "ZEROWANIE..."
                     : st_ == St::Done ? "GOTOWE" : "Nieobslugiwana";
  ui::drawStatusWord(g, y, status,
                     st_ == St::Confirm ? theme::WARN : st_ == St::Running ? theme::DANGER
                     : st_ == St::Done ? theme::OK : theme::DIM, 20); y += 15;

  if (st_ != St::Idle && st_ != St::Unsupported) {
    ui::drawField(g, y, "UID", uidHex(uid_), theme::ACCENT, 60, 20); y += 12;
    bool started = (st_ == St::Running || st_ == St::Done);
    ui::drawField(g, y, "Tryb", gen1a_ ? "magic gen1a" : (started ? "auth FF" : "?"),
                  theme::FG, 60, 14); y += 12;
  }
  if (st_ == St::Running || st_ == St::Done) {
    ui::drawField(g, y, "Sektor", String(curSector_) + "/" + String(sectorCount_), theme::FG, 60, 10); y += 12;
    ui::drawField(g, y, "Zrobione", String(done_), theme::OK, 60, 8); y += 12;
  }

  g.setTextColor(theme::DANGER, theme::BG);
  g.drawString(tr("ZAPIS! kasuje dane karty."), 6, BORUTA_SCREEN_H - theme::FOOTER_H - 10);
  ui::drawKeyHints(g, st_ == St::Confirm ? "[`]Anuluj|[OK]WYZERUJ"
                    : (st_ == St::Done || st_ == St::Unsupported) ? "[`]Wstecz|[OK]Nowa" : "[`]Wstecz");
}

}  // namespace boruta
