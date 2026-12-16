// EvilTwin.h — rogue AP z captive portalem. Dwa tryby:
//   * Evil Twin: SSID (opcjonalnie BSSID) klonowany z celu; opcjonalny deauth
//     oryginału i weryfikacja wpisanego PSK o przechwycony PMKID/handshake,
//   * Fake AP:   własny SSID z ustawień (hotspot-przynęta).
// DNS przekierowuje cały ruch na AP, WebServer serwuje portal; POST -> loot.
// (Responder/NetNTLM wydzielony do osobnego modułu STA — po połączeniu do sieci.)
#pragma once

#include <DNSServer.h>
#include <WebServer.h>

#include "core/Module.h"

namespace boruta {

class EvilTwin : public Module {
 public:
  // fakeAp=false -> klon (Evil Twin); fakeAp=true -> własny hotspot (Fake AP).
  // Treść portalu (w tym np. poświadczenia domenowe) ustawia się szablonem .html
  // na SD w Ustawieniach — tryb collect loguje wszystkie pola do eviltwin.log.
  // bssid (opcjonalny, 6 bajtów):
  //   * bez deauth -> klonujemy BSSID celu (MAC softAP),
  //   * z deauth   -> BSSID celu jest CELEM deauth (nasz AP ma własny MAC),
  //     softAP staje na kanale celu i w tle zrzuca klientów oryginału.
  explicit EvilTwin(const String& ssid, bool fakeAp = false, const uint8_t* bssid = nullptr,
                    uint8_t channel = 0, bool deauth = false, const String& portalOverride = "")
      : ssid_(ssid), fakeAp_(fakeAp), channel_(channel), deauthOn_(deauth),
        portalOverride_(portalOverride) {
    if (bssid) { for (int i = 0; i < 6; ++i) bssid_[i] = bssid[i]; haveBssid_ = true; }
  }

  // Tytuł: KARMA (portalOverride ustawiony przez atak KARMA) / Fake AP / Evil Twin.
  const char* title() const override {
    return portalOverride_.length() ? "WiFi / KARMA" : (fakeAp_ ? "WiFi / Fake AP" : "WiFi / Evil Twin");
  }
  void onEnter() override;
  void onExit() override;
  void handleKey(const InputEvent& ev) override;
  void tick(uint32_t now) override;
  void draw(M5GFX& g) override;

 private:
  void loadPortal();
  void handleRoot();
  void handleCapture();
  void handleNotFound();
  void loadVerifyMaterial();     // wczytaj PMKID/handshake z /loot dla tego celu
  bool verifyPass(const String& pass);  // true = hasło potwierdzone materiałem

  String ssid_;
  bool fakeAp_ = false;
  uint8_t bssid_[6] = {0};      // BSSID celu (klon albo cel deauth)
  bool haveBssid_ = false;
  uint8_t channel_ = 0;         // kanał celu (dla trybu deauth)
  bool deauthOn_ = false;       // deauth-assisted: zrzucaj klientów oryginału
  String portalOverride_;       // niepuste = wymuszony portal (atak KARMA)
  uint32_t lastDeauth_ = 0;
  uint32_t deauthSent_ = 0;
  String portalHtml_;
  String portalName_ = "wbudowany";   // źródło szablonu portalu (do ekranu)
  WebServer server_{80};
  DNSServer dns_;
  bool running_ = false;
  uint32_t creds_ = 0;
  String lastCred_;
  uint32_t lastDraw_ = 0;

  // Weryfikacja PSK (materiał z /loot .22000 dla celu).
  enum class PskState { NoMaterial, Await, Wrong, Correct };
  PskState psk_ = PskState::NoMaterial;
  bool cryptoOk_ = true;        // self-test krypto (PBKDF2 znanym wektorem)
  String confirmedPsk_;
  bool    havePmkid_ = false;
  bool    haveHs_ = false;
  uint8_t mAp_[6] = {0}, mSta_[6] = {0};
  uint8_t mPmkid_[16] = {0};
  uint8_t mAnonce_[32] = {0}, mSnonce_[32] = {0}, mMic_[16] = {0};
  uint8_t mEapol_[256] = {0};
  int     mEapolLen_ = 0;
  int     mKeyver_ = 2;
};

}  // namespace boruta
