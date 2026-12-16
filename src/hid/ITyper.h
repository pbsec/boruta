// ITyper.h — wspólny interfejs "piszącego" dla interpretera DuckyScript.
// Implementacje: HidTyper (USB-HID, BadUSB) oraz BleKeyboard (BLE-HID, BadBLE).
// Keycody są wewnętrznie spójne per implementacja (keyFromToken i combo/tap z tej
// samej instancji), więc interpreter nie musi znać różnic USB vs BLE.
#pragma once

#include <Arduino.h>

namespace boruta {

class ITyper {
 public:
  virtual ~ITyper() {}
  virtual void typeString(const String& s) = 0;
  virtual uint8_t keyFromToken(const String& tok) = 0;
  virtual void combo(const uint8_t* mods, int nmods, uint8_t finalKey) = 0;
  virtual void tap(uint8_t keycode) = 0;
  virtual void releaseAll() = 0;
};

}  // namespace boruta
