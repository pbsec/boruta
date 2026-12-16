// BleMenu.h — rozdzielacz sekcji BLE: Skan urządzeń, Spam Pairing, BadBLE.
// (Spoof i DoS uruchamiane z ekranu szczegółów urządzenia po skanie.)
#pragma once

#include "core/Module.h"

namespace boruta {

class BleMenu : public Module {
 public:
  const char* title() const override { return "Bluetooth (BLE)"; }
  void handleKey(const InputEvent& ev) override;
  void draw(M5GFX& g) override;

 private:
  int selected_ = 0;
};

}  // namespace boruta
