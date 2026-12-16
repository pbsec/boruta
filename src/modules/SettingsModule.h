// SettingsModule.h — ustawienia pogrupowane w kategorie (Ogolne / WiFi / BLE),
// wszystko w jednym widoku z separatorami. Pozycje:
//   Ogolne: Beep na loot (on/off)
//   WiFi:   Nazwa Fake AP (tekst), Portal (wybor pliku z /boruta/portals/)
//   BLE:    Nazwa BadBLE (tekst) — nazwa urzadzenia BLE-HID (po zmianie restart)
#pragma once

#include <vector>

#include "core/Module.h"

namespace boruta {

class SettingsModule : public Module {
 public:
  const char* title() const override { return "Ustawienia"; }
  void handleKey(const InputEvent& ev) override;
  void draw(M5GFX& g) override;

  // Rodzaj ustawienia (akcja po [OK]). Publiczne — używane przez tablicę układu
  // wierszy w pliku .cpp.
  enum Kind { K_Beep = 0, K_ApName = 1, K_PortalFake = 2, K_PortalTwin = 3, K_BleName = 4, K_UsbMsc = 5, K_Theme = 6, K_Lang = 7, K_PortalKarma = 8 };

 private:
  enum class Mode { List, EditText, PickPortal };

  void loadPortals();           // wczytaj listę .html z /boruta/portals/
  void moveSel(int dir);        // nawigacja pomijająca nagłówki kategorii

  Mode mode_ = Mode::List;
  int  selected_ = 1;           // indeks w tablicy wierszy (1 = pierwsze ustawienie)
  int  editKind_ = K_ApName;    // które pole tekstowe edytujemy
  int  pickKind_ = K_PortalFake;// dla którego modułu wybieramy portal
  String buf_;                  // bufor edycji tekstu
  std::vector<String> portals_; // wbudowane (@...) + pliki do pickera
  int  pickSel_ = 0;
  int  scroll_ = 0;             // okno przewijania listy ustawień (fix: BLE poza ekranem)
};

}  // namespace boruta
