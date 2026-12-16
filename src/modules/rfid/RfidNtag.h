// RfidNtag.h — RFID #3: odczyt/dump NTAG21x i MIFARE Ultralight (bez Crypto1).
// GET_VERSION -> pojemność, odczyt stron (READ 0x30 zwraca 4 strony), zapis .bin.
#pragma once

#include "core/Module.h"
#include "modules/rfid/Mfrc522.h"

namespace boruta {

class RfidNtag : public Module {
 public:
  const char* title() const override { return "RFID / NTAG"; }
  uint8_t requiredHw() const override { return HW_RFID_HF; }

  void onEnter() override;
  void handleKey(const InputEvent& ev) override;
  void tick(uint32_t now) override;
  void draw(M5GFX& g) override;

 private:
  void save();

  enum class St { Idle, Done, Unsupported } st_ = St::Idle;
  RfidUid  uid_;
  int      totalPages_ = 0;
  int      readPages_ = 0;
  const char* model_ = "";
  uint8_t  data_[1024];              // do NTAG216 (231 stron × 4 = 924 B)
  String   savedName_;
  uint32_t lastPoll_ = 0;
  uint32_t lastDraw_ = 0;
  int      lastSig_ = -1;
};

}  // namespace boruta
