// BadUsb.h — wybór i uruchamianie payloadów DuckyScript (USB-HID).
// Źródła: wbudowane recon (1/layout, output na SD boruty) + pliki /boruta/badusb/*.txt.
#pragma once

#include <vector>

#include "core/Module.h"
#include "hid/DuckyScript.h"
#include "hid/Hid.h"

namespace boruta {

class BadUsb : public Module {
 public:
  const char* title() const override { return "HID / BadUSB"; }

  void onEnter() override;
  void onExit() override;
  void handleKey(const InputEvent& ev) override;
  void tick(uint32_t now) override;
  void draw(M5GFX& g) override;

 private:
  // os: "win" | "linux" | "mac" | "all" — filtrowane wg aktywnego trybu [l].
  struct Item { String name; bool builtin; const char* script; String path; String os; };

  static const char* osForLayout();            // bieżący tryb [l] -> docelowy OS
  static String osFromHeader(const String& firstLine);  // "REM OS: win" -> "win"
  void loadList();
  String readPayload(const Item& it);
  void run(const Item& it);
  void drawList(M5GFX& g);
  void drawRun(M5GFX& g);

  std::vector<Item> items_;
  int selected_ = 0;
  bool running_ = false;
  bool hostReady_ = false;    // czy host wyenumerował klawiaturę (tud_mounted) — dopiero wtedy wpisujemy
  bool runCleared_ = false;   // anty-migotanie: czyść ekran run tylko raz (przy wejściu)

  DuckyRunner runner_;
  String runningName_;
  String note_;               // komunikat na liście (np. brak SD dla recon)
  uint32_t lastDraw_ = 0;
};

}  // namespace boruta
