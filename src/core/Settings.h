// Settings.h — globalne ustawienia, trwałe w NVS (Preferences).
// Support OUI (vendor), nazwa Fake AP, plik szablonu captive portalu.
#pragma once

#include <Arduino.h>

namespace boruta {

class Settings {
 public:
  static Settings& instance() { static Settings s; return s; }

  void begin();
  void save();

  // OUI pochodzi z wbudowanej tablicy flash (zero kosztu) — zawsze włączone.
  bool ouiEnabled() const { return true; }

  bool beepEnabled() const { return beepEnabled_; }
  void setBeepEnabled(bool v) { beepEnabled_ = v; save(); }

  const String& apName() const { return apName_; }
  void setApName(const String& v) { apName_ = v; save(); }

  // Portal per moduł: wartość to nazwa wbudowanego szablonu ("@wifi_pass",
  // "@ad_login", "@generic") albo plik z /boruta/portals/.
  const String& portalFakeAp() const { return portalFakeAp_; }
  void setPortalFakeAp(const String& v) { portalFakeAp_ = v; save(); }
  const String& portalEvilTwin() const { return portalEvilTwin_; }
  void setPortalEvilTwin(const String& v) { portalEvilTwin_ = v; save(); }
  const String& portalKarma() const { return portalKarma_; }
  void setPortalKarma(const String& v) { portalKarma_ = v; save(); }

  // Nazwa urządzenia BLE-HID (BadBLE). Zmiana wymaga restartu (nazwa stosu BLE
  // ustawiana jest raz przy inicjalizacji — patrz BleCore).
  const String& bleName() const { return bleName_; }
  void setBleName(const String& v) { bleName_ = v; save(); }

  // USB Mass Storage (SD jako dysk) — composite z HID. Zmiana wymaga restartu.
  bool usbMscEnabled() const { return usbMsc_; }
  void setUsbMscEnabled(bool v) { usbMsc_ = v; save(); }

  // Motyw UI (TH_* z Theme.h). setTheme aplikuje od razu i zapisuje.
  int  theme() const { return theme_; }
  void setTheme(int v);

  // Język UI (LANG_EN/LANG_PL). setLanguage aplikuje od razu i zapisuje.
  int  language() const { return lang_; }
  void setLanguage(int v);

  // Akceptacja disclaimera (popup przy 1. boocie).
  bool accepted() const { return accepted_; }
  void setAccepted(bool v) { accepted_ = v; save(); }

 private:
  Settings() = default;
  bool   beepEnabled_ = true;
  String apName_ = "boruta-net";
  String portalFakeAp_ = "@generic";
  String portalEvilTwin_ = "@wifi_pass";
  String portalKarma_ = "@generic";
  String bleName_ = "boruta-kb";
  bool   usbMsc_ = false;
  int    theme_ = 0;              // TH_Boruta
  int    lang_ = 0;              // LANG_EN (domyślnie)
  bool   accepted_ = false;       // disclaimer zaakceptowany
  bool   loaded_ = false;
};

}  // namespace boruta
