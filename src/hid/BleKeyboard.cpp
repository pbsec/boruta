#include "hid/BleKeyboard.h"

#include <BLEDevice.h>
#include <BLEHIDDevice.h>
#include <BLEServer.h>
#include <BLECharacteristic.h>
#include <BLESecurity.h>
#include <BLEAdvertising.h>
#include <BLEUUID.h>
#include <USBHIDKeyboard.h>   // tylko dla stałych KEY_* (konwencja Arduino) w keyFromToken

#include "core/Settings.h"
#include "modules/ble/BleCore.h"

namespace boruta {

namespace {

// Stan HID jest REZYDENTNY: raz zbudowany serwer/usługa HID żyje do końca sesji
// (bez deinit). Dzięki temu wchodzenie/wychodzenie z BadBLE nie rozwala stosu BLE
// współdzielonego ze Skanem/Spamem.
bool g_conn = false;
bool g_built = false;
bool g_wantAdv = false;        // czy chcemy reklamować HID (tylko podczas ekranu BadBLE)
BLEHIDDevice* g_hid = nullptr;
BLECharacteristic* g_input = nullptr;

class SrvCb : public BLEServerCallbacks {
  void onConnect(BLEServer*) override { g_conn = true; }
  void onDisconnect(BLEServer*) override {
    g_conn = false;
    // Wznów reklamę TYLKO jeśli wciąż jesteśmy w BadBLE (stealth: poza modułem
    // boruta-kb znika i nie zużywa energii na advertising).
    if (g_built && g_wantAdv) BLEDevice::getAdvertising()->start();
  }
};
SrvCb g_srvCb;

// Standardowy report map klawiatury HID (boot keyboard, 8-bajtowy report).
const uint8_t kReportMap[] = {
  0x05,0x01, 0x09,0x06, 0xA1,0x01, 0x05,0x07, 0x19,0xE0, 0x29,0xE7,
  0x15,0x00, 0x25,0x01, 0x75,0x01, 0x95,0x08, 0x81,0x02, 0x95,0x01,
  0x75,0x08, 0x81,0x03, 0x95,0x06, 0x75,0x08, 0x15,0x00, 0x25,0x65,
  0x05,0x07, 0x19,0x00, 0x29,0x65, 0x81,0x00, 0xC0
};

// ascii -> HID usage (+ shift). Zwraca 0 gdy brak odwzorowania (US layout).
uint8_t asciiToUsage(char c, bool& shift) {
  shift = false;
  if (c >= 'a' && c <= 'z') return 0x04 + (c - 'a');
  if (c >= 'A' && c <= 'Z') { shift = true; return 0x04 + (c - 'A'); }
  if (c >= '1' && c <= '9') return 0x1E + (c - '1');
  if (c == '0') return 0x27;
  switch (c) {
    case ' ': return 0x2C; case '\n': return 0x28; case '\t': return 0x2B;
    case '-': return 0x2D; case '=': return 0x2E; case '[': return 0x2F;
    case ']': return 0x30; case '\\': return 0x31; case ';': return 0x33;
    case '\'': return 0x34; case '`': return 0x35; case ',': return 0x36;
    case '.': return 0x37; case '/': return 0x38;
    // znaki z shift
    case '!': shift=true; return 0x1E; case '@': shift=true; return 0x1F;
    case '#': shift=true; return 0x20; case '$': shift=true; return 0x21;
    case '%': shift=true; return 0x22; case '^': shift=true; return 0x23;
    case '&': shift=true; return 0x24; case '*': shift=true; return 0x25;
    case '(': shift=true; return 0x26; case ')': shift=true; return 0x27;
    case '_': shift=true; return 0x2D; case '+': shift=true; return 0x2E;
    case '{': shift=true; return 0x2F; case '}': shift=true; return 0x30;
    case '|': shift=true; return 0x31; case ':': shift=true; return 0x33;
    case '"': shift=true; return 0x34; case '~': shift=true; return 0x35;
    case '<': shift=true; return 0x36; case '>': shift=true; return 0x37;
    case '?': shift=true; return 0x38;
  }
  return 0;
}

// Kod w konwencji Arduino (z keyFromToken) -> (usage, modbit). Zwraca usage; dla
// klawiszy modyfikujących ustawia *mod i zwraca 0.
uint8_t arduinoToUsage(uint8_t k, uint8_t* mod) {
  *mod = 0;
  switch (k) {
    case KEY_LEFT_CTRL:  *mod = 0x01; return 0;
    case KEY_LEFT_SHIFT: *mod = 0x02; return 0;
    case KEY_LEFT_ALT:   *mod = 0x04; return 0;
    case KEY_LEFT_GUI:   *mod = 0x08; return 0;
    case KEY_RIGHT_ALT:  *mod = 0x40; return 0;
    case KEY_RETURN:    return 0x28; case KEY_ESC:   return 0x29;
    case KEY_BACKSPACE: return 0x2A; case KEY_TAB:   return 0x2B;
    case KEY_UP_ARROW:   return 0x52; case KEY_DOWN_ARROW: return 0x51;
    case KEY_LEFT_ARROW: return 0x50; case KEY_RIGHT_ARROW:return 0x4F;
    case KEY_HOME: return 0x4A; case KEY_END: return 0x4D;
    case KEY_DELETE: return 0x4C; case KEY_CAPS_LOCK: return 0x39;
    case KEY_F1: return 0x3A; case KEY_F2: return 0x3B; case KEY_F3: return 0x3C;
    case KEY_F4: return 0x3D; case KEY_F5: return 0x3E; case KEY_F6: return 0x3F;
    case KEY_F7: return 0x40; case KEY_F8: return 0x41; case KEY_F9: return 0x42;
    case KEY_F10: return 0x43; case KEY_F11: return 0x44; case KEY_F12: return 0x45;
  }
  if (k < 0x80) { bool sh; return asciiToUsage((char)k, sh); }  // zwykły znak (bez shift tu)
  return 0;
}

}  // namespace

void BleKeyboard::begin(const char* /*name*/) {
  // Nazwa urządzenia ustawiana jest raz przy init stosu (BleCore, z Settings).
  bleEnsureInit();

  if (!g_built) {
    BLEServer* srv = BLEDevice::createServer();
    srv->setCallbacks(&g_srvCb);
    g_hid = new BLEHIDDevice(srv);
    g_input = g_hid->inputReport(1);
    g_hid->manufacturer()->setValue("boruta");
    g_hid->pnp(0x02, 0xE502, 0xA111, 0x0210);
    g_hid->hidInfo(0x00, 0x01);
    g_hid->reportMap((uint8_t*)kReportMap, sizeof(kReportMap));
    g_hid->startServices();

    // Wymuszenie parowania: bonding + "just works" (IO cap NONE). Po połączeniu
    // host pokazuje popup "Sparuj z <nazwa>". Dystrybucja kluczy enc+id.
    BLESecurity* sec = new BLESecurity();
    sec->setAuthenticationMode(ESP_LE_AUTH_REQ_SC_BOND);
    sec->setCapability(ESP_IO_CAP_NONE);
    sec->setInitEncryptionKey(ESP_BLE_ENC_KEY_MASK | ESP_BLE_ID_KEY_MASK);
    sec->setRespEncryptionKey(ESP_BLE_ENC_KEY_MASK | ESP_BLE_ID_KEY_MASK);

    g_hid->setBatteryLevel(100);
    g_built = true;
  }
  hid_ = g_hid; input_ = g_input;
  g_wantAdv = true;

  // Budujemy dane reklamy HID JAWNIE przy każdym wejściu — inaczej poprzedni
  // moduł (np. Spam) zostawia własny setAdvertisementData i boruta-kb jest
  // niewidoczne. 0x1812 = HID service, 0x03C1 = appearance klawiatury.
  BLEAdvertising* adv = BLEDevice::getAdvertising();
  adv->stop();
  String name = Settings::instance().bleName();
  BLEAdvertisementData ad;
  ad.setFlags(0x06);                                  // LE General Disc + BR/EDR not supported
  ad.setAppearance(0x03C1);
  ad.setCompleteServices(BLEUUID((uint16_t)0x1812));
  adv->setAdvertisementData(ad);
  BLEAdvertisementData sr;                            // nazwa w scan response (oszczędza payload)
  sr.setName(name.c_str());
  adv->setScanResponseData(sr);
  adv->start();
  started_ = true;
}

void BleKeyboard::stop() {
  // Zatrzymaj TYLKO reklamę HID. Stos BLE i obiekt HID zostają rezydentne
  // (bez deinit) — inaczej rozwalilibyśmy BLE współdzielone z innymi modułami.
  g_wantAdv = false;             // nie wznawiaj reklamy po rozłączeniu (stealth)
  BLEAdvertising* adv = BLEDevice::getAdvertising();
  if (adv) adv->stop();
  started_ = false;
}

bool BleKeyboard::connected() const { return g_conn; }

void BleKeyboard::sendReport(uint8_t mods, uint8_t usage) {
  if (!g_input || !g_conn) return;
  // Odstępy > connection interval hosta (macOS/iOS ~15 ms). Zbyt szybka seria
  // notify przepełnia kolejkę GATT i raporty są po cichu gubione — stąd wcześniej
  // "entery przechodzą, tekst nie". Wolniej, ale pewnie.
  uint8_t rep[8] = {mods, 0, usage, 0, 0, 0, 0, 0};
  g_input->setValue(rep, 8); g_input->notify();
  delay(22);                                   // hold
  uint8_t rel[8] = {0,0,0,0,0,0,0,0};
  g_input->setValue(rel, 8); g_input->notify();
  delay(22);                                   // release + odstęp do następnego znaku
}

void BleKeyboard::typeString(const String& s) {
  for (size_t i = 0; i < s.length(); ++i) {
    bool shift = false;
    uint8_t u = asciiToUsage(s[i], shift);
    if (u) sendReport(shift ? 0x02 : 0x00, u);
  }
}

void BleKeyboard::combo(const uint8_t* mods, int nmods, uint8_t finalKey) {
  uint8_t mbits = 0, tmp;
  for (int i = 0; i < nmods; ++i) { arduinoToUsage(mods[i], &tmp); mbits |= tmp; }
  uint8_t usage = 0;
  if (finalKey) { uint8_t m2; usage = arduinoToUsage(finalKey, &m2); mbits |= m2; }
  sendReport(mbits, usage);
}

void BleKeyboard::tap(uint8_t keycode) {
  uint8_t mod; uint8_t u = arduinoToUsage(keycode, &mod);
  sendReport(mod, u);
}

void BleKeyboard::releaseAll() {
  if (!g_input || !g_conn) return;
  uint8_t rel[8] = {0,0,0,0,0,0,0,0};
  g_input->setValue(rel, 8); g_input->notify();
}

// keyFromToken: te same kody co HidTyper (konwencja Arduino) — combo/tap je mapują.
uint8_t BleKeyboard::keyFromToken(const String& t) {
  String u = t; u.toUpperCase();
  if (u == "ENTER" || u == "RETURN") return KEY_RETURN;
  if (u == "TAB")   return KEY_TAB;
  if (u == "SPACE") return ' ';
  if (u == "ESC" || u == "ESCAPE") return KEY_ESC;
  if (u == "DEL" || u == "DELETE") return KEY_DELETE;
  if (u == "BACKSPACE") return KEY_BACKSPACE;
  if (u == "UP" || u == "UPARROW")       return KEY_UP_ARROW;
  if (u == "DOWN" || u == "DOWNARROW")   return KEY_DOWN_ARROW;
  if (u == "LEFT" || u == "LEFTARROW")   return KEY_LEFT_ARROW;
  if (u == "RIGHT" || u == "RIGHTARROW") return KEY_RIGHT_ARROW;
  if (u == "HOME") return KEY_HOME;
  if (u == "END")  return KEY_END;
  if (u == "CAPSLOCK") return KEY_CAPS_LOCK;
  if (u.length() == 2 && u[0] == 'F') { int f = u.substring(1).toInt(); if (f >= 1 && f <= 9) return KEY_F1 + (f - 1); }
  if (u == "F10") return KEY_F10;
  if (u == "F11") return KEY_F11;
  if (u == "F12") return KEY_F12;
  if (t.length() == 1) return (uint8_t)t[0];
  return 0;
}

}  // namespace boruta
