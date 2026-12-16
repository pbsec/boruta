// StaResponder.h — Responder jako moduł STA: po połączeniu uruchamia poisoning
// LLMNR/NBT-NS + przechwyt NetNTLMv2 (SMB) na prawdziwym LAN-ie. Łączenie/scan/
// auto-reconnect zapewnia baza StaModule. Tylko do autoryzowanych testów.
#pragma once

#include "modules/wifi/NtlmResponder.h"
#include "modules/wifi/StaModule.h"

namespace boruta {

class StaResponder : public StaModule {
 public:
  const char* title() const override { return "WiFi / Responder (STA)"; }

 protected:
  const char* barText() const override { return "Responder (STA)"; }
  void onConnected() override;
  void onDisconnected() override;
  void runningTick(uint32_t now) override;
  void drawRunning(M5GFX& g) override;

 private:
  NtlmResponder ntlm_;
};

}  // namespace boruta
