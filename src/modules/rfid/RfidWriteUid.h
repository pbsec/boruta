// RfidWriteUid.h — RFID #6: zapis UID (blok 0) na magic card (gen1a). DESTRUKCYJNE.
// Na zwykłej karcie blok 0 jest zablokowany — wymaga magic card.
#pragma once

#include "core/Module.h"
#include "modules/rfid/Mfrc522.h"

namespace boruta {

class RfidWriteUid : public Module {
 public:
  const char* title() const override { return "RFID / Zapis UID"; }
  uint8_t requiredHw() const override { return HW_RFID_HF; }

  void onEnter() override;
  void handleKey(const InputEvent& ev) override;
  void tick(uint32_t now) override;
  void draw(M5GFX& g) override;

 private:
  void doWrite();

  RfidUid  cur_;
  bool     haveCard_ = false;
  String   buf_;                 // wpisywany UID (hex, do 8 znaków = 4 bajty)
  String   msg_;
  uint16_t msgColor_ = 0;
  uint32_t lastPoll_ = 0;
  uint32_t lastDraw_ = 0;
  int      lastSig_ = -1;
};

}  // namespace boruta
