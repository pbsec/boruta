// StaCreds.h — zapamiętane poświadczenia sieci (SSID -> PSK) w NVS, do
// automatycznego łączenia STA przy kolejnych wejściach. Prosty magazyn:
// jeden blob "ssid\tpsk\n...". Limit rozmiaru pilnowany przy zapisie.
#pragma once

#include <Arduino.h>
#include <vector>

namespace boruta {

class StaCreds {
 public:
  static StaCreds& instance() { static StaCreds s; return s; }

  void begin();                                  // wczytaj z NVS (raz)
  String get(const String& ssid);               // PSK lub "" gdy brak
  void put(const String& ssid, const String& psk);  // dodaj/zaktualizuj + zapis
  void forget(const String& ssid);              // usuń + zapis

 private:
  struct Cred { String ssid; String psk; };
  void save();

  std::vector<Cred> items_;
  bool loaded_ = false;
};

}  // namespace boruta
