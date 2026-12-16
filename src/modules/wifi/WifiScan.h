// WifiScan.h — skaner sieci WiFi. Punkt wejścia do recon.
// Aktywny skan buduje listę AP, a potem w TLE rusza survey (promiscuous):
// klienci per sieć i flagi WPS/PMF dolewają się automatycznie, bez trybu ręcznego.
#pragma once

#include "core/Module.h"
#include "modules/wifi/PromiscScanner.h"

namespace boruta {

class WifiScan : public Module {
 public:
  const char* title() const override { return "WiFi / Skan"; }

  void onEnter() override;
  void onExit() override;
  void handleKey(const InputEvent& ev) override;
  void tick(uint32_t now) override;
  void draw(M5GFX& g) override;

 private:
  void startScan();     // aktywny skan (async)
  void beginSurvey();   // promiscuous w tle

  bool scanning_ = false;
  bool surveying_ = false;
  bool scannedOnce_ = false;   // czy TA instancja zrobiła już realny skan (świeże wejście vs powrót z podekranu)
  int  selected_ = 0;
  uint32_t started_ = 0;
  uint32_t lastDraw_ = 0;
  PromiscScanner scanner_;
};

}  // namespace boruta
