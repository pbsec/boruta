#include "crypto/WpaCrypto.h"

#include <string.h>

#include <mbedtls/md.h>

namespace boruta {
namespace wpa {

// PBKDF2-HMAC-SHA1 zaimplementowane ręcznie na mbedtls_md (HMAC jest zawsze
// dostępne; nie zależymy od modułu PKCS5, który bywa wyłączony w konfiguracji
// mbedTLS w SDK — to była najpewniejsza przyczyna fałszywych "złe hasło").
bool pmk(const String& pass, const String& ssid, uint8_t out[32]) {
  const mbedtls_md_info_t* info = mbedtls_md_info_from_type(MBEDTLS_MD_SHA1);
  if (!info) return false;

  mbedtls_md_context_t ctx;
  mbedtls_md_init(&ctx);
  if (mbedtls_md_setup(&ctx, info, /*hmac=*/1) != 0) { mbedtls_md_free(&ctx); return false; }
  if (mbedtls_md_hmac_starts(&ctx, (const unsigned char*)pass.c_str(), pass.length()) != 0) {
    mbedtls_md_free(&ctx); return false;
  }

  const unsigned char* salt = (const unsigned char*)ssid.c_str();
  int slen = ssid.length();
  // dkLen=32, SHA1=20 -> 2 bloki (bierzemy pierwsze 32 B z 40).
  for (uint32_t block = 1; block <= 2; ++block) {
    uint8_t be[4] = {(uint8_t)(block >> 24), (uint8_t)(block >> 16),
                     (uint8_t)(block >> 8), (uint8_t)block};
    uint8_t U[20], T[20];
    mbedtls_md_hmac_reset(&ctx);
    mbedtls_md_hmac_update(&ctx, salt, slen);
    mbedtls_md_hmac_update(&ctx, be, 4);
    mbedtls_md_hmac_finish(&ctx, U);
    memcpy(T, U, 20);
    for (int it = 1; it < 4096; ++it) {
      mbedtls_md_hmac_reset(&ctx);
      mbedtls_md_hmac_update(&ctx, U, 20);
      mbedtls_md_hmac_finish(&ctx, U);
      for (int k = 0; k < 20; ++k) T[k] ^= U[k];
    }
    int off = (block - 1) * 20;
    int n = (off + 20 <= 32) ? 20 : (32 - off);
    memcpy(out + off, T, n);
  }
  mbedtls_md_free(&ctx);
  return true;
}

bool selftest() {
  // Wektor IEEE 802.11i: PBKDF2("password","IEEE",4096,32).
  static const uint8_t kExpect[32] = {
    0xf4,0x2c,0x6f,0xc5,0x2d,0xf0,0xeb,0xef, 0x9e,0xbb,0x4b,0x90,0xb3,0x8a,0x5f,0x90,
    0x2e,0x83,0xfe,0x1b,0x13,0x5a,0x70,0xe2, 0x3a,0xed,0x76,0x2e,0x97,0x10,0xa1,0x2e };
  uint8_t k[32];
  if (!pmk("password", "IEEE", k)) return false;
  return memcmp(k, kExpect, 32) == 0;
}

static bool hmac(mbedtls_md_type_t t, const uint8_t* key, int klen,
                 const uint8_t* in, int ilen, uint8_t* out) {
  const mbedtls_md_info_t* mi = mbedtls_md_info_from_type(t);
  if (!mi) return false;                 // algorytm wyłączony w konfiguracji mbedTLS
  return mbedtls_md_hmac(mi, key, klen, in, ilen, out) == 0;
}

void pmkid(const uint8_t pmk_[32], const uint8_t ap[6], const uint8_t sta[6], uint8_t out[16]) {
  uint8_t buf[20];
  memcpy(buf, "PMK Name", 8);
  memcpy(buf + 8, ap, 6);
  memcpy(buf + 14, sta, 6);
  uint8_t r[20];
  hmac(MBEDTLS_MD_SHA1, pmk_, 32, buf, 20, r);
  memcpy(out, r, 16);
}

bool verifyPmkid(const String& pass, const String& ssid,
                 const uint8_t ap[6], const uint8_t sta[6], const uint8_t pmkidIn[16]) {
  uint8_t k[32]; if (!pmk(pass, ssid, k)) return false;
  uint8_t calc[16]; pmkid(k, ap, sta, calc);
  return memcmp(calc, pmkidIn, 16) == 0;
}

// PRF-512(PMK, "Pairwise key expansion", B) -> 64 B (KCK = pierwsze 16).
static void prf512(const uint8_t pmk_[32], const uint8_t* b, int blen, uint8_t out[64]) {
  static const char* A = "Pairwise key expansion";
  int alen = (int)strlen(A);
  uint8_t buf[128]; uint8_t r[20];
  for (uint8_t i = 0; i < 4; ++i) {
    int o = 0;
    memcpy(buf, A, alen); o = alen;
    buf[o++] = 0x00;
    memcpy(buf + o, b, blen); o += blen;
    buf[o++] = i;
    hmac(MBEDTLS_MD_SHA1, pmk_, 32, buf, o, r);
    memcpy(out + i * 20, r, (i < 3) ? 20 : 4);   // 3*20 + 4 = 64
  }
}

bool verifyMic(const String& pass, const String& ssid,
               const uint8_t ap[6], const uint8_t sta[6],
               const uint8_t anonce[32], const uint8_t snonce[32],
               const uint8_t* eapol, int eapolLen, int keyver, const uint8_t mic[16]) {
  if (eapolLen <= 0 || eapolLen > 256) return false;
  uint8_t k[32]; if (!pmk(pass, ssid, k)) return false;

  // B = min(AP,STA)||max(AP,STA)||min(AN,SN)||max(AN,SN)  (porównanie numeryczne = memcmp)
  uint8_t b[76];
  if (memcmp(ap, sta, 6) < 0) { memcpy(b, ap, 6); memcpy(b + 6, sta, 6); }
  else                        { memcpy(b, sta, 6); memcpy(b + 6, ap, 6); }
  if (memcmp(anonce, snonce, 32) < 0) { memcpy(b + 12, anonce, 32); memcpy(b + 44, snonce, 32); }
  else                                { memcpy(b + 12, snonce, 32); memcpy(b + 44, anonce, 32); }

  uint8_t ptk[64]; prf512(k, b, 76, ptk);        // KCK = ptk[0..15]

  uint8_t calc[20];
  mbedtls_md_type_t t = (keyver == 1) ? MBEDTLS_MD_MD5 : MBEDTLS_MD_SHA1;
  if (!hmac(t, ptk, 16, eapol, eapolLen, calc)) return false;   // np. MD5 wyłączone
  return memcmp(calc, mic, 16) == 0;             // SHA1 -> pierwsze 16 B
}

}  // namespace wpa
}  // namespace boruta
