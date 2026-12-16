// RfidScan.h — RFID #1: wykrywanie i odczyt karty HF (UID, typ, ATQA, SAK) + loot.
#pragma once

#include "core/Module.h"
#include "modules/rfid/Mfrc522.h"

namespace boruta {

class RfidScan : public Module {
 public:
  const char* title() const override { return "RFID / Skan"; }
  uint8_t requiredHw() const override { return HW_RFID_HF; }

  void onEnter() override;
  void handleKey(const InputEvent& ev) override;
  void tick(uint32_t now) override;
  void draw(M5GFX& g) override;

 private:
  void saveLoot();

  bool     reader_ = false;
  RfidUid  last_;
  PiccType lastType_ = PiccType::Unknown;
  bool     haveCard_ = false;
  int      count_ = 0;
  uint32_t lastPoll_ = 0;
  uint32_t lastDraw_ = 0;
  String   lastUidHex_;
  int      lastSig_ = -1;        // anty-residue (clearOnChange)
};

}  // namespace boruta
