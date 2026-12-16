// BleImpersonate.h — dwa ataki celowane na urządzenie BLE wybrane ze skanu:
//   Spoof: rozgłaszanie się jako to urządzenie (jego nazwa, losowy/ustawiony MAC),
//   DoS:   wielokrotne próby połączenia do celu (obciążenie/zakłócenie).
//
// VERIFY (eksperymentalne): skuteczność BLE-DoS na ESP32 jest ograniczona.
#pragma once

#include "core/Module.h"
#include "modules/ble/BleScan.h"

class BLEClient;

namespace boruta {

class BleImpersonate : public Module {
 public:
  enum class Mode { Spoof, Dos };
  BleImpersonate(const BleDeviceInfo& info, Mode mode) : info_(info), mode_(mode) {}

  const char* title() const override { return mode_ == Mode::Spoof ? "BLE / Spoof" : "BLE / DoS"; }
  void onEnter() override;
  void onExit() override;
  void handleKey(const InputEvent& ev) override;
  void tick(uint32_t now) override;
  void draw(M5GFX& g) override;

 private:
  void saveSpoofData();   // zrzut przechwyconych zapisów centrali -> /loot
  BleDeviceInfo info_;
  Mode mode_;
  bool running_ = true;
  uint32_t count_ = 0;
  uint32_t last_ = 0;
  uint32_t lastDraw_ = 0;
  BLEClient* client_ = nullptr;   // jeden, reużywany klient (bez wycieku w DoS)
};

}  // namespace boruta
