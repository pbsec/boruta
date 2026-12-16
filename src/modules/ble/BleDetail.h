// BleDetail.h — szczegóły urządzenia BLE (z reklamy): nazwa, MAC, RSSI,
// producent (company ID), typ trackera, UUID usług.
#pragma once

#include "core/Module.h"
#include "modules/ble/BleScan.h"

namespace boruta {

class BleDetail : public Module {
 public:
  explicit BleDetail(const BleDeviceInfo& info) : info_(info) {}

  const char* title() const override { return "BLE / Urzadzenie"; }
  void handleKey(const InputEvent& ev) override;
  void draw(M5GFX& g) override;

 private:
  BleDeviceInfo info_;
};

}  // namespace boruta
