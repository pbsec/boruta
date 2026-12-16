// Handshake.h — przechwyt WPA: PMKID (z M1) i/lub 4-way handshake (M1..M2 wystarcza
// do MIC). Lock na kanale zaznaczonego AP, opcjonalny auto-deauth, by wymusić
// ponowne połączenie klienta. Zapis w formacie hashcat 22000 do loot.
//
// VERIFY (eksperymentalne): parsowanie EAPOL-Key wrażliwe na warianty; testować
// na własnej sieci (zaznacz AP w skanerze -> Handshake).
#pragma once

#include <vector>

#include "core/Module.h"
#include "core/TargetStore.h"

namespace boruta {

class Handshake : public Module {
 public:
  const char* title() const override { return "WiFi / Handshake"; }
  void onEnter() override;
  void onExit() override;
  void handleKey(const InputEvent& ev) override;
  void tick(uint32_t now) override;
  void draw(M5GFX& g) override;

 private:
  void focusTarget(int idx);   // ustaw bieżący cel: kanał + reset stanu łapania
  void deauthBurst();          // deauth: broadcast + CELOWANY (unicast) do klientów
  void solicitPmkid();         // clientless PMKID: auth+assoc do AP (hcxdumptool-style)
  void savePmkid();
  void saveEapol();
  void savePcap();          // surowe ramki EAPOL (M1/M2) -> .pcap (linktype 105)

  std::vector<TargetAP> targets_;   // wszystkie zaznaczone AP (rotacja po kolei)
  int  curIdx_ = 0;
  bool savedP_ = false, savedH_ = false;   // czy zapisano dla BIEŻĄCEGO celu
  int  capturedCount_ = 0;                 // ile celów z lootem (PMKID lub HS)
  bool haveTarget_ = false;
  bool autoDeauth_ = true;
  bool pmkidSolicit_ = true;   // clientless PMKID: aktywna solicytacja (auth+assoc)
  uint32_t lastDeauth_ = 0;
  uint32_t lastSolicit_ = 0;
  uint32_t lastSwitch_ = 0;
  uint32_t lastDraw_ = 0;
  uint8_t selfMac_[6] = {0};   // nasz MAC STA (nadawca ramek auth/assoc)
  String savedFile_;        // basename ostatnio zapisanego pliku (do pokazania)
};

}  // namespace boruta
