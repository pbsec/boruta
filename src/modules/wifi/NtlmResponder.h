// NtlmResponder.h — współdzielona logika "Respondera": poisoning LLMNR/NBT-NS/mDNS
// + przechwyt NetNTLMv2 z SMB. Używana przez moduł Responder (własny AP) oraz przez
// Evil Twin (poisoning + NTLMv2 równolegle z captive portalem). NIE jest modułem UI —
// wołana z tick() gospodarza na już postawionym AP.
#pragma once

#include <WiFi.h>
#include <WiFiUdp.h>

#include <Arduino.h>

namespace boruta {

class NtlmResponder {
 public:
  void begin(IPAddress selfIp); // uruchom listenery; selfIp = adres, którym kłamiemy w poisoningu
  void stop();
  void pump();                  // wołać często z tick()

  uint32_t poisoned() const { return poisoned_; }
  uint32_t hashes() const { return hashes_; }
  const String& lastUser() const { return lastUser_; }

 private:
  void pumpLlmnr();
  void pumpNbtns();
  void pumpMdns();              // zatruwanie mDNS (5353) — odpowiadamy A=selfIp
  void pumpSmb();
  void pumpHttp();              // WPAD + HTTP-NTLM (401 WWW-Authenticate: NTLM)
  void logHash(const String& line);

  WiFiUDP llmnr_, nbtns_, mdns_;
  WiFiServer smb_{445};
  WiFiServer http_{80};
  IPAddress selfIp_;            // adres zwracany w poisoningu (STA: localIP, AP: softAPIP)
  bool running_ = false;
  uint32_t poisoned_ = 0;
  uint32_t hashes_ = 0;
  String lastUser_;
};

}  // namespace boruta
