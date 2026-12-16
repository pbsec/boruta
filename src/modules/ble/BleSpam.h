// BleSpam.h — spam powiadomień parowania BLE (raw advertising):
//   Apple (Continuity popupy), Android (Fast Pair), Windows (Swift Pair), All.
// Rozgłasza co kilkadziesiąt ms losowy pakiet z losowym adresem MAC.
//
// VERIFY (eksperymentalne): skuteczność zależy od wersji OS/łatek; część systemów
// filtruje te pakiety. Tylko autoryzowane testy.
#pragma once

#include "core/Module.h"

namespace boruta {

class BleSpam : public Module {
 public:
  enum class Mode { Apple, Android, Windows, All };

  const char* title() const override { return "BLE / Spam Pairing"; }
  void onEnter() override;
  void onExit() override;
  void handleKey(const InputEvent& ev) override;
  void tick(uint32_t now) override;
  void draw(M5GFX& g) override;

 private:
  void advertiseOnce();

  Mode mode_ = Mode::All;
  bool running_ = true;
  uint32_t sent_ = 0;
  uint32_t lastAdv_ = 0;
  uint32_t lastDraw_ = 0;
};

}  // namespace boruta
