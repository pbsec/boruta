// SnifferPcap.h — sniffer 802.11 (promiscuous) z zrzutem do .pcap na SD.
// Tryby: HOP (kanały 1-13) i LOCK (jeden kanał). Statystyki z JAWNYCH ramek
// (mgmt/data z bitów FC, deauth, EAPOL/PMKID) — bez deszyfrowania payloadu WPA2.
// PCAP linktype 105 (IEEE802.11) -> Wireshark / hcxtools. Reuse wzorca promiscuous.
#pragma once

#include "core/Module.h"

namespace boruta {

class SnifferPcap : public Module {
 public:
  const char* title() const override { return "WiFi / Sniffer PCAP"; }
  void onEnter() override;
  void onExit() override;
  void handleKey(const InputEvent& ev) override;
  void tick(uint32_t now) override;
  void draw(M5GFX& g) override;

 private:
  void startRec();     // otwórz .pcap + nagłówek globalny
  void stopRec();       // zamknij plik
  void drain();         // ring -> statystyki (+ zapis rekordów gdy REC)

  bool recording_ = false;
  bool hop_ = true;
  int  channel_ = 1;
  uint32_t lastHop_ = 0, lastDraw_ = 0, startMs_ = 0;

  // statystyki (z jawnych ramek)
  uint32_t nTotal_ = 0, nMgmt_ = 0, nData_ = 0, nDeauth_ = 0, nEapol_ = 0, nPmkid_ = 0;
  uint32_t bytes_ = 0;
  String path_;
  int lastSig_ = -1;   // anty-migotanie: czyść obszar przy zmianie REC/HOP
};

}  // namespace boruta
