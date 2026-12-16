// WifiSniffer.h — widok klientów JEDNEGO AP (lock na jego kanale).
// Uruchamiany z WifiDetails (Enter). Survey globalny robi już WifiScan w tle.
#pragma once

#include "core/Module.h"
#include "modules/wifi/PromiscScanner.h"

namespace boruta {

class WifiSniffer : public Module {
 public:
  WifiSniffer(const uint8_t bssid[6], int channel) : channel_(channel) {
    memcpy(target_, bssid, 6);
  }

  const char* title() const override { return "WiFi / Klienci"; }

  void onEnter() override;
  void onExit() override;
  void handleKey(const InputEvent& ev) override;
  void tick(uint32_t now) override;
  void draw(M5GFX& g) override;

 private:
  uint8_t target_[6] = {0};
  int channel_ = 1;
  int scroll_ = 0;
  uint32_t lastDraw_ = 0;
  PromiscScanner scanner_;
};

}  // namespace boruta
