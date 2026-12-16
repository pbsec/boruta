// Karma.h — atak KARMA: nasłuch probe requestów (PNL), a potem podszycie się pod
// wołany SSID (otwarty AP + captive portal). Łapie klientów szukających zapamiętanych
// OTWARTYCH sieci. Reużywa sniffer (PromiscScanner) + rogue AP/portal (EvilTwin).
#pragma once

#include "core/Module.h"
#include "modules/wifi/PromiscScanner.h"

namespace boruta {

class Karma : public Module {
 public:
  const char* title() const override { return "WiFi / KARMA"; }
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
