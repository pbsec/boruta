#include "modules/rfid/RfidDump.h"

#include <SD.h>
#include <cstring>

#include "boruta_config.h"
#include "core/ModuleManager.h"
#include "hal/Hal.h"
#include "modules/rfid/RfidCore.h"
#include "modules/rfid/RfidKeys.h"
#include "ui/Theme.h"
#include "ui/Ui.h"

namespace boruta {

// MIFARE Classic: adresowanie sektorów. Sektory 0-31 mają 4 bloki; 32-39 (tylko 4K) 16.
static int secFirstBlock(int s) { return s < 32 ? s * 4 : 128 + (s - 32) * 16; }
static int secBlocks(int s)     { return s < 32 ? 4 : 16; }

static String uidHexPlain(const RfidUid& u) {
  static const char* h = "0123456789ABCDEF";
  String s; for (uint8_t i = 0; i < u.size; ++i) { s += h[u.uid[i] >> 4]; s += h[u.uid[i] & 0xF]; }
  return s;
}

void RfidDump::onEnter() {
  rfidBegin();
  loadKeys();
  st_ = St::Idle;
  savedName_ = "";
}

void RfidDump::loadKeys() {
  keys_.clear();
  for (int i = 0; i < rfid::kDefaultKeyCount; ++i) {
    std::array<uint8_t, 6> k;
    memcpy(k.data(), rfid::kDefaultKeys[i], 6);
    keys_.push_back(k);
  }
  // Rozszerzenie z SD: /boruta/rfid/keys.dic (12 hex / linia)
  sdKeys_ = 0;
  if (!Hal::instance().sdReady()) return;
  String path = String(BORUTA_ROOT) + "/rfid/keys.dic";
  if (!SD.exists(path)) return;
  File f = SD.open(path, FILE_READ);
  if (!f) return;
  auto hx = [](char c) -> int {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
  };
  while (f.available() && keys_.size() < 200) {
    String line = f.readStringUntil('\n'); line.trim();
    if (line.length() < 12 || line[0] == '#') continue;
    std::array<uint8_t, 6> k; bool ok = true;
    for (int i = 0; i < 6; ++i) {
      int hi = hx(line[i * 2]), lo = hx(line[i * 2 + 1]);
      if (hi < 0 || lo < 0) { ok = false; break; }
      k[i] = (uint8_t)((hi << 4) | lo);
    }
    if (ok) { keys_.push_back(k); ++sdKeys_; }
  }
  f.close();
}

// Atak słownikowy na jeden sektor. WAŻNE: MFRC522 deselektuje kartę po NIEUDANYM auth,
// więc przed każdą próbą re-selectujemy kartę (wakeCard = WUPA + select). Crypto1 w chipie.
bool RfidDump::crackSector(int sector, uint8_t keyOut[6], uint8_t& keyTypeOut) {
  int fb = secFirstBlock(sector), nb = secBlocks(sector), trailer = fb + nb - 1;
  const uint8_t types[2] = {0x60, 0x61};         // A, potem B
  for (int t = 0; t < 2; ++t) {
    for (auto& key : keys_) {
      rfidDriver().stopCrypto();
      RfidUid u;
      if (!rfidDriver().wakeCard(u)) {           // re-select; karta mogła zniknąć
        rfidDriver().haltA();
        if (!rfidDriver().wakeCard(u)) return false;
      }
      if (rfidDriver().authenticate(types[t], (uint8_t)trailer, key.data(), uid_)) {
        for (int b = fb; b < fb + nb; ++b)
          if (!rfidDriver().readBlock((uint8_t)b, &data_[b * 16]))
            memset(&data_[b * 16], 0, 16);
        rfidDriver().stopCrypto(); rfidDriver().haltA();
        memcpy(keyOut, key.data(), 6); keyTypeOut = types[t];
        return true;
      }
    }
  }
  rfidDriver().stopCrypto(); rfidDriver().haltA();
  return false;
}

void RfidDump::save() {
  if (!Hal::instance().sdReady()) return;
  Hal::instance().ensureDir(BORUTA_ROOT "/rfid");
  String base = String(BORUTA_ROOT) + "/rfid/" + uidHexPlain(uid_);
  int totalBlocks = secFirstBlock(sectorCount_ - 1) + secBlocks(sectorCount_ - 1);

  // .mfd — surowy zrzut bloków
  String mfd = base + ".mfd";
  File f = SD.open(mfd, FILE_WRITE);
  if (!f && Hal::instance().sdRemount()) f = SD.open(mfd, FILE_WRITE);
  if (f) { f.write(data_, totalBlocks * 16); f.close(); savedName_ = uidHexPlain(uid_) + ".mfd"; }

  // .keys — znalezione klucze per sektor
  static const char* h = "0123456789ABCDEF";
  File kf = SD.open(base + ".keys", FILE_WRITE);
  if (!kf && Hal::instance().sdRemount()) kf = SD.open(base + ".keys", FILE_WRITE);
  if (kf) {
    for (int s = 0; s < sectorCount_; ++s) {
      String line = String("S") + s + " ";
      if (sectorKeyType_[s]) {
        line += (sectorKeyType_[s] == 0x60 ? "A " : "B ");
        for (int i = 0; i < 6; ++i) { line += h[sectorKey_[s][i] >> 4]; line += h[sectorKey_[s][i] & 0xF]; }
      } else line += "---";
      kf.println(line);
    }
    kf.close();
  }
}

void RfidDump::handleKey(const InputEvent& ev) {
  if (ev.key == Key::Back) { if (mgr_) mgr_->pop(); return; }
  if ((ev.key == Key::Select || (ev.key == Key::Char && ev.ch == 'r')) &&
      (st_ == St::Done || st_ == St::Unsupported)) {
    st_ = St::Idle; savedName_ = "";                // nowy zrzut
    if (mgr_) mgr_->invalidate();
  }
}

void RfidDump::tick(uint32_t now) {
  if (st_ == St::Idle) {
    if (now - lastPoll_ > 300) {
      lastPoll_ = now;
      RfidUid u;
      if (rfidDriver().readCard(u)) {
        uid_ = u; type_ = rfidDriver().piccType(u.sak);
        sectorCount_ = (type_ == PiccType::MifareClassic1K) ? 16
                     : (type_ == PiccType::MifareClassic4K) ? 40
                     : (type_ == PiccType::MifareMini)      ? 5 : 0;
        rfidDriver().haltA();                        // crackSector re-selektuje per próbę
        if (sectorCount_ > 0) {
          memset(data_, 0, sizeof(data_));
          memset(sectorKeyType_, 0, sizeof(sectorKeyType_));
          curSector_ = 0; cracked_ = 0; st_ = St::Running;
        } else st_ = St::Unsupported;
        if (mgr_) mgr_->invalidate();
      }
    }
  } else if (st_ == St::Running) {
    if (curSector_ < sectorCount_) {
      uint8_t k[6], kt;
      if (crackSector(curSector_, k, kt)) {
        memcpy(sectorKey_[curSector_], k, 6); sectorKeyType_[curSector_] = kt; ++cracked_;
      } else sectorKeyType_[curSector_] = 0;
      ++curSector_;
      if (mgr_) mgr_->invalidate();
    } else {
      save(); st_ = St::Done;
      Hal::instance().notifyLoot();
      if (mgr_) mgr_->invalidate();
    }
  }
  if (now - lastDraw_ > 300) { lastDraw_ = now; if (mgr_) mgr_->invalidate(); }
}

void RfidDump::draw(M5GFX& g) {
  auto& hal = Hal::instance();
  ui::drawStatusBar(g, title(), hal.sdReady(), hal.batteryLevel(), hal.isCharging());

  const int top = theme::STATUS_H + 2;
  g.setTextSize(1); g.setTextDatum(top_left);
  ui::clearOnChange(g, (int)st_, lastSig_);
  int y = top;

  const char* status = st_ == St::Idle ? "Przyloz karte MIFARE..."
                     : st_ == St::Running ? "ZRZUT..."
                     : st_ == St::Done ? "GOTOWE"
                                       : "Nieobslugiwana karta";
  ui::drawStatusWord(g, y, status,
                     st_ == St::Running ? theme::DANGER : st_ == St::Done ? theme::OK : theme::DIM,
                     24); y += 15;

  ui::drawField(g, y, "Klucze", String((int)keys_.size()) + (sdKeys_ ? ("+" + String(sdKeys_) + "SD") : String("")),
                theme::FG, 64, 16); y += 12;

  if (st_ != St::Idle) {
    ui::drawField(g, y, "UID", uidHexPlain(uid_), theme::ACCENT, 64, 20); y += 12;
    ui::drawField(g, y, "Typ", piccTypeName(type_), theme::FG, 64, 20); y += 12;
  }
  if (st_ == St::Running || st_ == St::Done) {
    ui::drawField(g, y, "Sektor", String(curSector_) + "/" + String(sectorCount_), theme::FG, 64, 10); y += 12;
    ui::drawField(g, y, "Zlamane", String(cracked_) + "/" + String(sectorCount_),
                  cracked_ ? theme::OK : theme::DIM, 64, 10); y += 12;
    // pasek postępu
    int bx = 6, by = y + 2, bw = BORUTA_SCREEN_W - 12, bh = 7;
    g.drawRect(bx, by, bw, bh, theme::DIM);
    int fill = sectorCount_ > 0 ? (bw - 2) * curSector_ / sectorCount_ : 0;
    g.fillRect(bx + 1, by + 1, fill, bh - 2, st_ == St::Done ? theme::OK : theme::DANGER);
    g.fillRect(bx + 1 + fill, by + 1, (bw - 2) - fill, bh - 2, theme::BG);
    y += bh + 4;
  }
  if (savedName_.length())
    ui::drawStatusWord(g, y, (String("> ") + savedName_).c_str(), theme::OK, 30);

  ui::drawKeyHints(g, (st_ == St::Done || st_ == St::Unsupported) ? "[`]Wstecz|[OK]Nowy"
                                                                  : "[`]Wstecz");
}

}  // namespace boruta
