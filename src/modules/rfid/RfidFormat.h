// RfidFormat.h — RFID #7: wyzeruj MIFARE Classic 1K (dane -> 0x00, trailer -> fabryczny).
// gen1a: przez backdoor; zwykła karta: auth kluczem FF. Blok 0 (UID) zostaje. DESTRUKCYJNE.
#pragma once

#include "core/Module.h"
#include "modules/rfid/Mfrc522.h"

namespace boruta {

class RfidFormat : public Module {
 public:
  const char* title() const override { return "RFID / Format"; }
  uint8_t requiredHw() const override { return HW_RFID_HF; }

  void onEnter() override;
  void handleKey(const InputEvent& ev) override;
  void tick(uint32_t now) override;
  void draw(M5GFX& g) override;

 private:
  enum class St { Idle, Confirm, Running, Done, Unsupported } st_ = St::Idle;
  RfidUid  uid_;
  bool     gen1a_ = false;
  int      sectorCount_ = 0;
  int      curSector_ = 0;
  int      done_ = 0;
  uint32_t lastPoll_ = 0;
  uint32_t lastDraw_ = 0;
  int      lastSig_ = -1;
};

}  // namespace boruta
