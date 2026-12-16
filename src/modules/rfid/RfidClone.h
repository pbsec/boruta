// RfidClone.h — RFID #5: zapis zrzutu .mfd na magic card (gen1a), pełny klon (z UID).
// Trailery łatane kluczem z .keys (żeby klon był używalny). Tylko gen1a. DESTRUKCYJNE.
#pragma once

#include <vector>

#include "core/Module.h"
#include "modules/rfid/Mfrc522.h"

namespace boruta {

class RfidClone : public Module {
 public:
  const char* title() const override { return "RFID / Klon"; }
  uint8_t requiredHw() const override { return HW_RFID_HF; }

  void onEnter() override;
  void handleKey(const InputEvent& ev) override;
  void tick(uint32_t now) override;
  void draw(M5GFX& g) override;

 private:
  enum class St { Pick, Confirm, Running, Done, Fail } st_ = St::Pick;

  void loadSelected();
  void drawPick(M5GFX& g);

  std::vector<String> files_;
  int      sel_ = 0;
  String   name_;
  uint8_t  data_[4096];
  int      sectorCount_ = 0;
  uint8_t  key_[40][6];
  bool     haveKey_[40];

  RfidUid  tgt_;
  bool     gen1a_ = false;        // tryb karty: gen1a (backdoor) vs gen2 (auth+write)
  int      gen_ = 2;              // 1=gen1a, 2=gen2/gen3-fallback, 4=gen4 (UMC, zapis bez auth)
  int      curSector_ = 0;
  int      written_ = 0;
  String   msg_;
  uint32_t lastDraw_ = 0;
  int      lastSig_ = -1;
};

}  // namespace boruta
