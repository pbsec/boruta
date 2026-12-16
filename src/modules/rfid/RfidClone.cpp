#include "modules/rfid/RfidClone.h"

#include <SD.h>
#include <cstring>

#include "boruta_config.h"
#include "core/ModuleManager.h"
#include "hal/Hal.h"
#include "modules/rfid/RfidCore.h"
#include "modules/rfid/RfidMifare.h"
#include "ui/Theme.h"
#include "ui/Ui.h"
#include "core/i18n.h"

namespace boruta {

static int hx(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  return -1;
}

void RfidClone::onEnter() {
  rfidBegin();
  st_ = St::Pick; sel_ = 0; files_.clear(); msg_ = "";
  if (!Hal::instance().sdReady()) return;
  File d = SD.open(BORUTA_ROOT "/rfid");
  if (d && d.isDirectory()) {
    for (File f = d.openNextFile(); f && files_.size() < 64; f = d.openNextFile()) {
      String nm = f.name(); nm = nm.substring(nm.lastIndexOf('/') + 1);
      if (!f.isDirectory() && nm.endsWith(".mfd")) files_.push_back(nm);
      f.close();
    }
    d.close();
  }
}

void RfidClone::loadSelected() {
  memset(data_, 0, sizeof(data_));
  memset(haveKey_, 0, sizeof(haveKey_));
  name_ = files_[sel_];
  String base = String(BORUTA_ROOT) + "/rfid/" + name_;
  File f = SD.open(base, FILE_READ);
  if (!f) { msg_ = "Blad odczytu .mfd"; return; }
  int n = f.read(data_, sizeof(data_)); f.close();
  sectorCount_ = (n >= 4096) ? 40 : (n >= 1024) ? 16 : (n >= 320) ? 5 : 0;

  // .keys (opcjonalnie): linie "S<n> <A|B> <hex12>"
  String kp = base; kp.replace(".mfd", ".keys");
  File kf = SD.open(kp, FILE_READ);
  if (kf) {
    while (kf.available()) {
      String line = kf.readStringUntil('\n'); line.trim();
      if (line.length() < 3 || line[0] != 'S') continue;
      int sp = line.indexOf(' ');
      int sec = line.substring(1, sp).toInt();
      int kpos = line.lastIndexOf(' ') + 1;
      String kh = line.substring(kpos);
      if (sec >= 0 && sec < 40 && kh.length() >= 12) {
        bool ok = true;
        for (int i = 0; i < 6; ++i) {
          int hi = hx(kh[i * 2]), lo = hx(kh[i * 2 + 1]);
          if (hi < 0 || lo < 0) { ok = false; break; }
          key_[sec][i] = (uint8_t)((hi << 4) | lo);
        }
        haveKey_[sec] = ok;
      }
    }
    kf.close();
  }
}

void RfidClone::tick(uint32_t now) {
  if (st_ == St::Running) {
    if (curSector_ < sectorCount_) {
      int s = curSector_;
      int fb = rfid::secFirstBlock(s), nb = rfid::secBlocks(s), tr = rfid::secTrailer(s);
      // trailer: z .mfd, ale klucz A/B łatamy z .keys (żeby klon był używalny)
      uint8_t trailer[16];
      memcpy(trailer, &data_[tr * 16], 16);
      if (haveKey_[s]) { memcpy(trailer, key_[s], 6); memcpy(trailer + 10, key_[s], 6); }

      if (gen_ == 4) {                                // gen4 UMC: zapis dowolnego bloku BEZ auth
        static const uint8_t pwd[4] = {0, 0, 0, 0};
        for (int b = fb; b < fb + nb - 1; ++b)
          if (rfidDriver().magicGen4WriteBlock(pwd, (uint8_t)b, &data_[b * 16])) ++written_;
        if (rfidDriver().magicGen4WriteBlock(pwd, (uint8_t)tr, trailer)) ++written_;
      } else {
        bool authed = true;
        if (gen_ != 1) {                              // gen2: auth sektora kluczem FF (pusta magic)
          static const uint8_t FF[6] = {0xFF,0xFF,0xFF,0xFF,0xFF,0xFF};
          rfidDriver().stopCrypto();
          RfidUid u;
          authed = rfidDriver().wakeCard(u) && rfidDriver().authenticate(0x60, (uint8_t)tr, FF, tgt_);
        }
        if (authed) {
          // bloki danych (blok 0 też — gen1a backdoor / gen2 po auth sektora 0)
          for (int b = fb; b < fb + nb - 1; ++b)
            if (rfidDriver().writeBlock((uint8_t)b, &data_[b * 16])) ++written_;
          if (rfidDriver().writeBlock((uint8_t)tr, trailer)) ++written_;
        }
      }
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

void RfidClone::handleKey(const InputEvent& ev) {
  if (st_ == St::Pick) {
    int n = (int)files_.size();
    switch (ev.key) {
      case Key::Back: if (mgr_) mgr_->pop(); return;
      case Key::Up:   if (sel_ > 0) sel_--; break;
      case Key::Down: if (sel_ < n - 1) sel_++; break;
      case Key::Select:
        if (n > 0) { loadSelected(); st_ = (sectorCount_ > 0) ? St::Confirm : St::Fail; }
        break;
      default: break;
    }
    if (mgr_) mgr_->invalidate();
    return;
  }
  if (ev.key == Key::Back) { if (mgr_) mgr_->pop(); return; }
  if (ev.key == Key::Select) {
    if (st_ == St::Confirm) {
      RfidUid u;
      if (!rfidDriver().readCard(u)) { msg_ = "Brak karty"; }
      else {
        tgt_ = u;
        gen1a_ = rfidDriver().magicUnlockGen1a();     // gen1a (backdoor)?
        if (gen1a_) { gen_ = 1; }
        else {
          static const uint8_t pwd[4] = {0, 0, 0, 0};
          RfidUid uu;
          if (rfidDriver().wakeCard(uu) && rfidDriver().magicGen4Probe(pwd)) gen_ = 4;  // gen4 UMC
          else { gen_ = 2; RfidUid u2; rfidDriver().wakeCard(u2); }                     // gen2 (auth+write)
        }
        curSector_ = 0; written_ = 0; st_ = St::Running;
      }
    } else if (st_ == St::Done || st_ == St::Fail) {
      st_ = St::Pick;
    }
    if (mgr_) mgr_->invalidate();
  }
}

void RfidClone::drawPick(M5GFX& g) {
  ui::drawList(g, (int)files_.size(), sel_,
    [&](M5GFX& gg, int idx, int x, int y, int w, int h, bool sel) {
      gg.setTextSize(1); gg.setTextDatum(middle_left);
      gg.setTextColor(sel ? theme::ACCENT : theme::FG, sel ? theme::BARBG : theme::BG);
      gg.drawString(files_[idx], x + 6, y + h / 2);
    });
  ui::drawKeyHints(g, "[`]Wstecz|[;/.]Nawig|[OK]Wybierz .mfd");
}

void RfidClone::draw(M5GFX& g) {
  auto& hal = Hal::instance();
  ui::drawStatusBar(g, title(), hal.sdReady(), hal.batteryLevel(), hal.isCharging());
  if (st_ == St::Pick) { drawPick(g); return; }

  const int top = theme::STATUS_H + 2;
  g.setTextSize(1); g.setTextDatum(top_left);
  ui::clearOnChange(g, (int)st_, lastSig_);
  int y = top;

  const char* status = st_ == St::Confirm ? "Przyloz magic + [OK]"
                     : st_ == St::Running ? "KLONOWANIE..."
                     : st_ == St::Done ? "GOTOWE" : "Blad";
  ui::drawStatusWord(g, y, status, st_ == St::Running ? theme::DANGER
                     : st_ == St::Done ? theme::OK : st_ == St::Fail ? theme::DANGER : theme::WARN, 22); y += 15;

  ui::drawField(g, y, "Zrodlo", name_, theme::ACCENT, 60, 20); y += 12;
  ui::drawField(g, y, "Sektory", String(sectorCount_), theme::FG, 60, 8); y += 12;
  if (st_ == St::Running || st_ == St::Done) {
    ui::drawField(g, y, "Tryb", gen_ == 1 ? "magic gen1a" : gen_ == 4 ? "magic gen4 UMC" : "gen2/auth",
                  theme::FG, 60, 14); y += 12;
    ui::drawField(g, y, "Postep", String(curSector_) + "/" + String(sectorCount_), theme::FG, 60, 10); y += 12;
    ui::drawField(g, y, "Bloki", String(written_), written_ ? theme::OK : theme::DANGER, 60, 8); y += 12;
  }
  if (msg_.length()) { g.setTextColor(theme::DANGER, theme::BG); g.drawString(msg_, 6, y); y += 12; }

  g.setTextColor(theme::DANGER, theme::BG);
  g.drawString(tr("ZAPIS! magic gen1-4."), 6, BORUTA_SCREEN_H - theme::FOOTER_H - 10);
  ui::drawKeyHints(g, st_ == St::Confirm ? "[`]Wstecz|[OK]Klonuj"
                    : (st_ == St::Done || st_ == St::Fail) ? "[`]Wstecz|[OK]Lista" : "[`]Wstecz");
}

}  // namespace boruta
