// RfidDump.h — RFID #2: zrzut MIFARE Classic (atak słownikowy kluczy + odczyt bloków).
// Crypto1 realizuje chip (MFAuthent). Zapis do /boruta/rfid/<uid>.mfd (+ .keys).
// Tylko słownik (brak nested/darkside — MFRC522 tego nie potrafi).
#pragma once

#include <array>
#include <vector>

#include "core/Module.h"
#include "modules/rfid/Mfrc522.h"

namespace boruta {

class RfidDump : public Module {
 public:
  const char* title() const override { return "RFID / Dump"; }
  uint8_t requiredHw() const override { return HW_RFID_HF; }

  void onEnter() override;
  void handleKey(const InputEvent& ev) override;
  void tick(uint32_t now) override;
  void draw(M5GFX& g) override;

 private:
  void loadKeys();
  bool crackSector(int sector, uint8_t keyOut[6], uint8_t& keyTypeOut);
  void save();

  enum class St { Idle, Running, Done, Unsupported } st_ = St::Idle;

  std::vector<std::array<uint8_t, 6>> keys_;
  int      sdKeys_ = 0;

  RfidUid  uid_;
  PiccType type_ = PiccType::Unknown;
  int      sectorCount_ = 0;
  int      curSector_ = 0;
  int      cracked_ = 0;

  uint8_t  data_[4096];              // do 4K (256 bloków × 16)
  uint8_t  sectorKey_[40][6];
  uint8_t  sectorKeyType_[40];       // 0 = brak, 0x60 = A, 0x61 = B

  String   savedName_;
  uint32_t lastPoll_ = 0;
  uint32_t lastDraw_ = 0;
  int      lastSig_ = -1;
};

}  // namespace boruta
