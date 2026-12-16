// Pwnagotchi.h — autonomiczny zbieracz WPA: hop po kanałach, pasywny przechwyt
// PMKID i 4-way handshake dla WSZYSTKICH słyszanych sieci, opcjonalny deauth
// oportunistyczny (tryb agresywny). HUD z „pupilem" (ASCII) + liczniki.
// Loot: /boruta/loot/hs_<ssid>_<bssid>.22000 (reuse formatu). Dedup trwały na SD.
#pragma once

#include <array>
#include <vector>

#include "core/Module.h"

namespace boruta {

class Pwnagotchi : public Module {
 public:
  const char* title() const override { return "WiFi / Pwnagotchi"; }

  void onEnter() override;
  void onExit() override;
  void handleKey(const InputEvent& ev) override;
  void tick(uint32_t now) override;
  void draw(M5GFX& g) override;

 private:
  void drain(uint32_t now);                 // przenieś obserwacje z callbacku -> stan
  void resolvePending(uint32_t now);        // zapisz oczekujące (gdy znamy SSID)
  bool alreadyCaptured(const uint8_t* bssid) const;
  void markCaptured(const uint8_t* bssid);
  void loadCaptured();
  void aggressiveDeauth(uint32_t now);
  const char* face() const;

  // Oczekujący loot (dopóki nie znamy SSID danego BSSID).
  struct Pending {
    bool     pmkid;                         // true=PMKID, false=4-way
    uint8_t  ap[6], sta[6];
    uint8_t  pmk[16];                       // PMKID
    uint8_t  anonce[32], mic[16], eapol[256]; int eapolLen;
  };
  std::vector<Pending> pending_;
  std::vector<std::array<uint8_t, 6>> captured_;   // BSSID już złapane (dedup, trwałe)

  bool     aggressive_ = false;
  int      channel_ = 1;
  uint32_t startMs_ = 0;
  uint32_t lastHop_ = 0;
  uint32_t lastDraw_ = 0;
  uint32_t lastDeauth_ = 0;
  uint32_t lastCapMs_ = 0;                   // czas ostatniego złapania (mina pupila)

  int hs_ = 0, pmkids_ = 0;                  // liczniki sesji
  String lastSsid_;                          // ostatnia złapana sieć
};

}  // namespace boruta
