// WifiDetails.h — drill-down pojedynczej sieci: szczegóły + klienci + akcje.
// MVP: lista stacji jest placeholderem; wypełni ją sniffer ramek danych (v1).
#pragma once

#include "core/Module.h"

namespace boruta {

class WifiDetails : public Module {
 public:
  explicit WifiDetails(int apIndex) : apIndex_(apIndex) {}

  const char* title() const override { return "WiFi / Szczegoly"; }

  void onEnter() override;
  void handleKey(const InputEvent& ev) override;
  void draw(M5GFX& g) override;

 private:
  int apIndex_;
};

}  // namespace boruta
