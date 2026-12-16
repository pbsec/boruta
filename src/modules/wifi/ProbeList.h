// ProbeList.h — globalna lista klientów rozsyłających directed probe'y (PNL).
// Prowadzi własny survey (promiscuous), by łapać probe'y na żywo.
// Select -> ClientDetail (MAC, vendor, historyczne sieci).
#pragma once

#include "core/Module.h"
#include "modules/wifi/PromiscScanner.h"

namespace boruta {

class ProbeList : public Module {
 public:
  const char* title() const override { return "WiFi / Probe (PNL)"; }
  void onEnter() override;
  void onExit() override;
  void handleKey(const InputEvent& ev) override;
  void tick(uint32_t now) override;
  void draw(M5GFX& g) override;

 private:
  int selected_ = 0;
  uint32_t lastDraw_ = 0;
  PromiscScanner scanner_;
};

}  // namespace boruta
