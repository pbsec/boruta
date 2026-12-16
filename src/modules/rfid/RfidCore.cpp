#include "modules/rfid/RfidCore.h"

#include <Wire.h>

namespace boruta {

Mfrc522& rfidDriver() {
  static Mfrc522 drv;
  return drv;
}

static bool g_begun = false;
static bool g_busBegun = false;

void rfidBusBegin() {
  if (g_busBegun) return;
  // Port Grove ADV: SDA=GPIO2, SCL=GPIO1 — OSOBNA szyna od wewnętrznej (klawiatura/IMU/
  // audio na GPIO8/9 obsługiwane własnym sterownikiem M5). Globalny Arduino `Wire` jest
  // wolny, więc begin tu NIE rusza klawiatury. (Obrót ekranu z 0.9.13 = wina biblioteki M5.)
  Wire.begin(2, 1);
  Wire.setClock(100000);
  g_busBegun = true;
}

bool rfidBegin() {
  rfidBusBegin();
  if (!g_begun) g_begun = rfidDriver().begin(0x28, 2, 1);   // begin NIE woła Wire.begin (piny ignorowane)
  return g_begun;
}

bool rfidPresent() {
  // DETEKCJA NIENISZCZĄCA: ACK adresu + odczyt VersionReg na szynie Grove (zero zapisów).
  rfidBusBegin();
  rfidDriver().setAddr(0x28);
  return rfidDriver().probe();
}

}  // namespace boruta
