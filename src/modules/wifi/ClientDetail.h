// ClientDetail.h — szczegóły klienta WiFi: MAC, vendor oraz jego PNL
// (sieci, których szuka directed probe'ami — historyczne połączenia).
#pragma once

#include "core/Module.h"

namespace boruta {

class ClientDetail : public Module {
 public:
  explicit ClientDetail(const uint8_t mac[6]) { memcpy(mac_, mac, 6); }

  const char* title() const override { return "WiFi / Klient"; }
  void onEnter() override;
  void handleKey(const InputEvent& ev) override;
  void draw(M5GFX& g) override;

 private:
  uint8_t mac_[6];
  int scroll_ = 0;
};

}  // namespace boruta
