// BleGatt.h — połączenie z urządzeniem BLE, enumeracja usług/charakterystyk,
// automatyczny odczyt wartości (nieautoryzowany read) oraz zapis do writable
// charakterystyk (nieautoryzowany write). Łączenie i zapis biegną w osobnych
// taskach (blokują), UI pokazuje postęp. Stos BLE rezydentny (patrz BleCore).
#pragma once

#include "core/Module.h"

namespace boruta {

class BleGatt : public Module {
 public:
  BleGatt(const String& mac, uint8_t addrType) : mac_(mac), addrType_(addrType) {}

  const char* title() const override { return "BLE / GATT"; }
  void onEnter() override;
  void onExit() override;
  void handleKey(const InputEvent& ev) override;
  void tick(uint32_t now) override;
  void draw(M5GFX& g) override;

 private:
  enum class Mode { List, Write };

  void startWrite();            // wyślij zapis bieżącego bufora do wybranej charakterystyki

  String mac_;
  uint8_t addrType_;
  Mode mode_ = Mode::List;
  int sel_ = 0;                 // kursor po węzłach (usługi/charakterystyki)
  int scroll_ = 0;
  uint32_t lastDraw_ = 0;

  // Edycja zapisu
  String wbuf_;                 // wpisywana wartość
  bool   whex_ = false;         // tryb HEX (inaczej ASCII)
  String wSvc_, wChr_;          // UUID usługi/charakterystyki do zapisu
};

}  // namespace boruta
