// WpaCrypto.h — weryfikacja kandydata PSK względem przechwyconego materiału WPA.
// Dwie drogi (obie najpierw liczą PMK = PBKDF2-HMAC-SHA1(pass, ssid, 4096, 32)):
//   * PMKID:  PMKID' = HMAC-SHA1-128(PMK, "PMK Name"||AP||STA)  — clientless, szybkie,
//   * 4-way:  PTK via PRF-512 -> KCK -> MIC(HMAC-MD5/SHA1 nad EAPOL z wyzerowanym MIC).
// Implementacja na mbedTLS (bundlowane w SDK). Tylko do autoryzowanych testów.
#pragma once

#include <Arduino.h>

namespace boruta {
namespace wpa {

// PMK = PBKDF2-HMAC-SHA1(passphrase, ssid, 4096, 32). false przy błędzie.
bool pmk(const String& pass, const String& ssid, uint8_t out[32]);

// Self-test znanym wektorem IEEE ("password"/"IEEE"). true = krypto liczy poprawnie.
bool selftest();

// PMKID = HMAC-SHA1-128(PMK, "PMK Name" || AP || STA).
void pmkid(const uint8_t pmk[32], const uint8_t ap[6], const uint8_t sta[6], uint8_t out[16]);

// Weryfikacja hasła po PMKID.
bool verifyPmkid(const String& pass, const String& ssid,
                 const uint8_t ap[6], const uint8_t sta[6], const uint8_t pmkid[16]);

// Weryfikacja hasła po MIC z 4-way handshake (keyver: 1=HMAC-MD5, 2=HMAC-SHA1).
bool verifyMic(const String& pass, const String& ssid,
               const uint8_t ap[6], const uint8_t sta[6],
               const uint8_t anonce[32], const uint8_t snonce[32],
               const uint8_t* eapol, int eapolLen, int keyver, const uint8_t mic[16]);

}  // namespace wpa
}  // namespace boruta
