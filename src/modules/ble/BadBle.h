// BadBle.h — wstrzykiwanie keystroke przez BLE-HID (DuckyScript). Analogicznie do
// BadUSB, ale transportem jest BLE: host musi sparować się z klawiaturą "boruta-kb".
#pragma once

#include <vector>

#include "core/Module.h"
#include "hid/BleKeyboard.h"
#include "hid/DuckyScript.h"

namespace boruta {

class BadBle : public Module {
 public:
  const char* title() const override { return "BLE / BadBLE"; }
  void onEnter() override;
  void onExit() override;
  void handleKey(const InputEvent& ev) override;
  void tick(uint32_t now) override;
  void draw(M5GFX& g) override;

 private:
  struct Item { String name; bool builtin; const char* script; String path; };
  void loadList();
  String readPayload(const Item& it);
  void run(const Item& it);

  std::vector<Item> items_;
  int selected_ = 0;
  bool running_ = false;
  bool runCleared_ = false;   // anty-migotanie: czyść ekran run tylko raz
  BleKeyboard kb_;
  DuckyRunner runner_;
  String runningName_;
  uint32_t lastDraw_ = 0;
};

}  // namespace boruta
