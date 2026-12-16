// Hid.h — warstwa USB-HID (klawiatura) z abstrakcją sposobu wpisywania znaków
// narodowych (zależnego od OS/układu hosta):
//   US      — ASCII; diakrytyki pomijane.
//   PL      — AltGr (host = "Polski (programisty)"; Windows/Linux).
//   LINUX   — Unicode przez Ctrl+Shift+U <hex> (aplikacje GTK/IBus).
//   MAC     — Unicode przez Option+<hex> (host = układ "Unicode Hex Input").
#pragma once

#include <Arduino.h>

#include "hid/ITyper.h"

namespace boruta {

enum class Layout : uint8_t { US, PL, LINUX, MAC };

class HidTyper : public ITyper {
 public:
  void begin();                       // inicjalizuje USB-HID (raz)
  bool ready() const { return started_; }

  void setLayout(Layout l) { layout_ = l; }
  void cycleLayout() { layout_ = (Layout)(((uint8_t)layout_ + 1) % 4); }
  Layout layout() const { return layout_; }
  const char* layoutName() const {
    switch (layout_) { case Layout::PL: return "WIN_PL"; case Layout::LINUX: return "LNX";
                       case Layout::MAC: return "MAC"; default: return "WIN_EN"; }
  }

  // Pisanie łańcucha UTF-8 (obsługa polskich znaków w trybie PL).
  void typeString(const String& s) override;

  // Pojedynczy klawisz specjalny lub znak po tokenie DuckyScript (ENTER, GUI, a...).
  uint8_t keyFromToken(const String& tok) override;

  // Wciśnij kombinację: modyfikatory + klawisz końcowy (keycode lub 0).
  void combo(const uint8_t* mods, int nmods, uint8_t finalKey) override;

  void tap(uint8_t keycode) override;
  void releaseAll() override;

 private:
  void typePolish(uint8_t b0, uint8_t b1);
  void typeUnicode(uint32_t cp);     // LINUX/MAC: wpisz znak po codepoincie

  bool started_ = false;
  Layout layout_ = Layout::US;
};

// Współdzielona instancja — inicjalizowana raz w setup() (enumeracja HID na boot).
HidTyper& hidTyper();

}  // namespace boruta
