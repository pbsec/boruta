// BleScan.h — skaner BLE: nazwa, MAC, RSSI, vendor, detekcja trackerów.
#pragma once

#include <Arduino.h>

#include <vector>

#include "core/Module.h"

namespace boruta {

// Informacje o urządzeniu BLE z reklam (advertisement).
struct BleDeviceInfo {
  String mac;
  String name;
  int rssi = 0;
  uint8_t addrType = 0;    // esp_ble_addr_type_t (public/random) — do connect/GATT
  uint16_t company = 0;    // ID producenta z manufacturer data (0 = brak)
  String tracker;          // niepuste = wykryty tracker (AirTag/FindMy, Tile, ...)
  String svc;              // skrót UUID usług
  String mfg;              // SUROWE manufacturer data (binarne, length-safe) — do profile-spoof
};

class BleScan : public Module {
 public:
  const char* title() const override { return "BLE / Skan"; }

  void onEnter() override;
  void onExit() override;
  void handleKey(const InputEvent& ev) override;
  void tick(uint32_t now) override;
  void draw(M5GFX& g) override;

 private:
  void buildOrder();            // indeksy g_devs posortowane wg RSSI malejąco (caller trzyma lock)

  int selected_ = 0;            // pozycja kursora w POSORTOWANEJ liście
  String selMac_;               // MAC zaznaczonego — stabilny kursor mimo wahań RSSI
  std::vector<int> order_;      // mapowanie: pozycja na liście -> indeks w g_devs
  uint32_t lastInput_ = 0;      // ostatni klawisz — podczas nawigacji ZAMRAŻAMY sort
  uint32_t lastDraw_ = 0;
};

}  // namespace boruta
