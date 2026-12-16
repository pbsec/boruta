// Deauth.h — wysyłka ramek deauth/disassoc do ZAZNACZONYCH AP z koszyka celów.
// Demonstruje model celowania: moduł nie wybiera celów, tylko konsumuje TargetStore.
#pragma once

#include <vector>

#include "core/Module.h"
#include "core/TargetStore.h"

namespace boruta {

class Deauth : public Module {
 public:
  const char* title() const override { return "WiFi / Deauth"; }

  void onEnter() override;
  void onExit() override;
  void handleKey(const InputEvent& ev) override;
  void tick(uint32_t now) override;
  void draw(M5GFX& g) override;

 private:
  std::vector<TargetAP> targets_;   // migawka zaznaczonych AP
  bool running_ = false;
  uint32_t sent_ = 0;
  size_t cursor_ = 0;
  uint32_t lastDraw_ = 0;
};

}  // namespace boruta
