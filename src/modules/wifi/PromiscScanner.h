// PromiscScanner.h — silnik pasywnego sniffera 802.11 (promiscuous).
// Współdzielony przez skaner WiFi (survey w tle) i widok klientów (target).
// Tylko JEDEN aktywny na raz (globalny callback + bufory).
//  - Survey: hop po kanałach, parsowanie beaconów (WPS/PMF) + zbieranie stacji.
//  - Target: lock na kanale AP, stacje danego BSSID + WPS/PMF tego AP.
// Wyniki trafiają do TargetStore (flagi AP + lista stacji) przez drain().
#pragma once

#include <Arduino.h>

namespace boruta {

class PromiscScanner {
 public:
  enum class Mode { Survey, Target };

  void begin(Mode mode, const uint8_t* bssid = nullptr, int channel = 1);
  void stop();
  void hopIfDue(uint32_t now);   // survey: zmiana kanału; target: no-op
  void drain();                  // obserwacje z callbacka -> TargetStore
  int  channel() const { return channel_; }

 private:
  Mode mode_ = Mode::Survey;
  int channel_ = 1;
  uint32_t lastHop_ = 0;
  bool active_ = false;
};

}  // namespace boruta
