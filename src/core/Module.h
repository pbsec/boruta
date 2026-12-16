// Module.h — bazowy interfejs modułu funkcjonalnego.
// Każda funkcja boruty (skaner WiFi, BadUSB, RFID...) to Module.
#pragma once

#include "hal/Hal.h"

namespace boruta {

class ModuleManager;

// Wymagany sprzęt — moduł bez swojego sprzętu jest wyszarzony w menu.
enum HwReq : uint8_t {
  HW_NONE      = 0,
  HW_SUBGHZ    = 1 << 0,  // cap CC1101
  HW_RFID_HF   = 1 << 2,  // PN532 / MFRC522
  HW_RFID_LF   = 1 << 3,  // reader 125 kHz
  HW_GPS       = 1 << 4,  // cap LoRa (GNSS) lub Grove GPS
  HW_IR_RX     = 1 << 5,  // odbiornik IR (ADV ma tylko emiter TX) — pod Record&Replay
};

class Module {
 public:
  virtual ~Module() = default;

  virtual const char* title() const = 0;
  virtual uint8_t requiredHw() const { return HW_NONE; }

  // Cykl życia
  virtual void onEnter() {}
  virtual void onExit() {}

  // Zdarzenia wejścia (po jednym na "key down")
  virtual void handleKey(const InputEvent& ev) {}

  // Logika czasowa (skan w tle, animacje); now = millis()
  virtual void tick(uint32_t now) {}

  // Rysowanie pełnego ekranu modułu
  virtual void draw(M5GFX& g) = 0;

  void setManager(ModuleManager* m) { mgr_ = m; }

 protected:
  ModuleManager* mgr_ = nullptr;
};

}  // namespace boruta
