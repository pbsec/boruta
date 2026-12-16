// BleKeyboard.h — klawiatura BLE-HID (dla BadBLE). Implementuje ITyper, więc
// działa z tym samym interpreterem DuckyScript co BadUSB. Host paruje z urządzeniem
// o nazwie reklamowanej w begin(), po czym przyjmuje wstrzykiwane keystroke'y.
//
// VERIFY (eksperymentalne): wymaga sparowania; mapowanie klawiszy = układ US.
#pragma once

#include "hid/ITyper.h"

class BLEHIDDevice;
class BLECharacteristic;

namespace boruta {

class BleKeyboard : public ITyper {
 public:
  void begin(const char* name);     // start BLE-HID + advertising (connectable undirected)
  void stop();
  bool connected() const;

  void typeString(const String& s) override;
  uint8_t keyFromToken(const String& tok) override;   // zwraca kody w konwencji Arduino
  void combo(const uint8_t* mods, int nmods, uint8_t finalKey) override;
  void tap(uint8_t keycode) override;
  void releaseAll() override;

 private:
  void sendReport(uint8_t mods, uint8_t usage);
  BLEHIDDevice* hid_ = nullptr;
  BLECharacteristic* input_ = nullptr;
  bool started_ = false;
};

}  // namespace boruta
