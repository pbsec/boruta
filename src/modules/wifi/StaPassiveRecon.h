// StaPassiveRecon.h — pasywny recon po połączeniu: nasłuch rozgłoszeń mDNS/SSDP/
// LLMNR/NBT-NS (bez wysyłania), budowa inwentarza hostów (IP + protokół/nazwa).
// SSDP: z nagłówka LOCATION wyłuskujemy PORT usługi UPnP (+ typ z ST/NT).
// Zapis pełnego logu do /loot/recon_passive_<ms>.txt.
#pragma once

#include <WiFiUdp.h>
#include <vector>

#include "modules/wifi/StaModule.h"

namespace boruta {

class StaPassiveRecon : public StaModule {
 public:
  const char* title() const override { return "WiFi / Passive recon"; }

 protected:
  const char* barText() const override { return "Passive recon"; }
  void onConnected() override;
  void onDisconnected() override;
  void runningTick(uint32_t now) override;
  void drawRunning(M5GFX& g) override;

 private:
  struct Host { String ip; String info; };
  void observe(const String& ip, const String& proto, const String& token);
  void pumpSock(WiFiUDP& u, const char* proto);   // drenuje całą kolejkę gniazda
  bool pumpOne(WiFiUDP& u, const char* proto);    // 1 pakiet; false = kolejka pusta

  WiFiUDP mdns_, ssdp_, llmnr_, nbns_;
  std::vector<Host> hosts_;
  uint32_t packets_ = 0;
  String logPath_;
};

}  // namespace boruta
