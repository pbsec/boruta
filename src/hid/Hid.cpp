#include "hid/Hid.h"

#include <USB.h>
#include <USBCDC.h>
#include <USBHIDKeyboard.h>

#include "core/Settings.h"
#include "hid/UsbMsc.h"

namespace boruta {

static USBHIDKeyboard* kb = nullptr;  // alokowany TYLKO w trybie HID (brak rejestracji interfejsu HID w trybie MSC)
static USBCDC usbSerial;   // CDC obok HID -> urządzenie widoczne jako port szeregowy

HidTyper& hidTyper() {
  static HidTyper inst;
  return inst;
}

void HidTyper::begin() {
  if (started_) return;
  usbSerial.begin();                     // CDC: serial dla flash/monitor — ZAWSZE
  // BEZ composite HID+MSC (to był powód niedziałającego USB). Urządzenie jest ALBO
  // klawiaturą HID (BadUSB) ALBO dyskiem MSC (SD Viewer) — wybór na starcie wg
  // ustawienia. CDC+HID oraz CDC+MSC są stabilne; CDC+HID+MSC nie było. Zmiana ON/OFF
  // zaczyna działać po RESTARCIE (USB.begin() jest jednorazowe). Nośnik MSC prezentowany
  // od razu (mediaPresent przed begin) -> widoczny przy enumeracji na Windows i macOS.
  if (Settings::instance().usbMscEnabled()) usbMscBegin(/*present=*/true);   // tryb SD Viewer
  else { kb = new USBHIDKeyboard(); kb->begin(); }                                // tryb BadUSB (HID)
  USB.begin();
  delay(800);  // czas na enumerację przez hosta (macOS bywa wolniejszy)
  started_ = true;
}

void HidTyper::releaseAll() { if (!kb) return; kb->releaseAll(); }

void HidTyper::tap(uint8_t keycode) { if (!kb) return;
  kb->press(keycode);
  delay(6);
  kb->release(keycode);
}

void HidTyper::combo(const uint8_t* mods, int nmods, uint8_t finalKey) {
  if (!kb) return;
  for (int i = 0; i < nmods; ++i) kb->press(mods[i]);
  if (finalKey) kb->press(finalKey);
  delay(10);
  kb->releaseAll();
}

// Mapa polskich liter UTF-8 -> (bazowy klawisz US, wersalik) dla układu programisty.
struct PlMap { uint8_t b0, b1; char base; bool upper; };
static const PlMap kPl[] = {
  {0xC4, 0x85, 'a', false}, {0xC4, 0x84, 'a', true},   // ą Ą
  {0xC4, 0x87, 'c', false}, {0xC4, 0x86, 'c', true},   // ć Ć
  {0xC4, 0x99, 'e', false}, {0xC4, 0x98, 'e', true},   // ę Ę
  {0xC5, 0x82, 'l', false}, {0xC5, 0x81, 'l', true},   // ł Ł
  {0xC5, 0x84, 'n', false}, {0xC5, 0x83, 'n', true},   // ń Ń
  {0xC3, 0xB3, 'o', false}, {0xC3, 0x93, 'o', true},   // ó Ó
  {0xC5, 0x9B, 's', false}, {0xC5, 0x9A, 's', true},   // ś Ś
  {0xC5, 0xBA, 'x', false}, {0xC5, 0xB9, 'x', true},   // ź Ź (AltGr+x)
  {0xC5, 0xBC, 'z', false}, {0xC5, 0xBB, 'z', true},   // ż Ż (AltGr+z)
};

void HidTyper::typePolish(uint8_t b0, uint8_t b1) { if (!kb) return;
  for (auto& m : kPl) {
    if (m.b0 == b0 && m.b1 == b1) {
      kb->press(KEY_RIGHT_ALT);                 // AltGr
      if (m.upper) kb->press(KEY_LEFT_SHIFT);
      kb->press((uint8_t)m.base);
      delay(8);
      kb->releaseAll();
      return;
    }
  }
}

// Transliteracja polskich znaków UTF-8 -> litera bazowa ASCII (tryb US).
// Lepsze niż pomijanie: tekst pozostaje czytelny na każdym hoście.
static char translitPl(uint8_t b0, uint8_t b1) {
  struct M { uint8_t b0, b1; char base; };
  static const M t[] = {
    {0xC4,0x85,'a'},{0xC4,0x84,'A'},{0xC4,0x87,'c'},{0xC4,0x86,'C'},
    {0xC4,0x99,'e'},{0xC4,0x98,'E'},{0xC5,0x82,'l'},{0xC5,0x81,'L'},
    {0xC5,0x84,'n'},{0xC5,0x83,'N'},{0xC3,0xB3,'o'},{0xC3,0x93,'O'},
    {0xC5,0x9B,'s'},{0xC5,0x9A,'S'},{0xC5,0xBA,'z'},{0xC5,0xB9,'Z'},
    {0xC5,0xBC,'z'},{0xC5,0xBB,'Z'},
  };
  for (auto& m : t) if (m.b0 == b0 && m.b1 == b1) return m.base;
  return 0;
}

// Wpisanie znaku Unicode po codepoincie:
//  LINUX: Ctrl+Shift+U, cyfry hex, spacja/Enter (IBus/GTK).
//  MAC:   Option przytrzymany, cyfry hex (host = układ "Unicode Hex Input"; tylko BMP).
void HidTyper::typeUnicode(uint32_t cp) { if (!kb) return;
  char hexs[9];
  snprintf(hexs, sizeof(hexs), "%x", (unsigned)cp);
  if (layout_ == Layout::LINUX) {
    kb->press(KEY_LEFT_CTRL); kb->press(KEY_LEFT_SHIFT); kb->press('u');
    delay(6); kb->releaseAll(); delay(6);
    for (char* h = hexs; *h; ++h) { kb->write(*h); delay(3); }
    kb->write(' ');                              // zatwierdź sekwencję
  } else {                                      // MAC
    // Unicode Hex Input obsługuje 4 cyfry hex (BMP). Dla >0xFFFF pomijamy.
    if (cp > 0xFFFF) return;
    char h4[5]; snprintf(h4, sizeof(h4), "%04x", (unsigned)cp);
    kb->press(KEY_LEFT_ALT);                     // Option
    for (char* h = h4; *h; ++h) { kb->press(*h); delay(4); kb->release(*h); delay(2); }
    kb->releaseAll();
  }
}

void HidTyper::typeString(const String& s) { if (!kb) return;
  int n = s.length();
  int i = 0;
  while (i < n) {
    uint8_t c = (uint8_t)s[i];
    if (c < 0x80) {
      kb->write(c);                              // US: wbudowana mapa ASCII
      ++i;
    } else {
      // Dekoduj codepoint UTF-8 (1..4 bajty) i przesuń indeks o jego długość.
      uint32_t cp = 0; int len = 1;
      if ((c & 0xE0) == 0xC0 && i + 1 < n) { cp = ((c & 0x1F) << 6) | ((uint8_t)s[i+1] & 0x3F); len = 2; }
      else if ((c & 0xF0) == 0xE0 && i + 2 < n) { cp = ((c & 0x0F) << 12) | (((uint8_t)s[i+1] & 0x3F) << 6) | ((uint8_t)s[i+2] & 0x3F); len = 3; }
      else if ((c & 0xF8) == 0xF0 && i + 3 < n) { cp = ((c & 0x07) << 18) | (((uint8_t)s[i+1] & 0x3F) << 12) | (((uint8_t)s[i+2] & 0x3F) << 6) | ((uint8_t)s[i+3] & 0x3F); len = 4; }
      uint8_t c2 = (i + 1 < n) ? (uint8_t)s[i + 1] : 0;

      if (layout_ == Layout::PL) {
        typePolish(c, c2);                      // AltGr (host = ukl. programisty)
      } else if (layout_ == Layout::LINUX) {
        if (cp) typeUnicode(cp);                // Ctrl+Shift+U (IBus/GTK)
      } else {
        // US oraz MAC: transliteracja ą->a, ł->l... — ZAWSZE czytelna, niezależna od
        // ustawień hosta. (macOS Option+hex dawał śmieci bez klawiatury „Unicode Hex
        // Input"; prawdziwe PL na Macu wymaga niszowego layoutu, więc nie domyślnie.)
        char base = translitPl(c, c2);
        if (base) kb->write(base);
      }
      i += len;
    }
    delay(4);
  }
}

uint8_t HidTyper::keyFromToken(const String& t) {
  String u = t; u.toUpperCase();
  if (u == "ENTER" || u == "RETURN") return KEY_RETURN;
  if (u == "TAB")       return KEY_TAB;
  if (u == "SPACE")     return ' ';
  if (u == "ESC" || u == "ESCAPE") return KEY_ESC;
  if (u == "DEL" || u == "DELETE") return KEY_DELETE;
  if (u == "BACKSPACE") return KEY_BACKSPACE;
  if (u == "UP" || u == "UPARROW")       return KEY_UP_ARROW;
  if (u == "DOWN" || u == "DOWNARROW")   return KEY_DOWN_ARROW;
  if (u == "LEFT" || u == "LEFTARROW")   return KEY_LEFT_ARROW;
  if (u == "RIGHT" || u == "RIGHTARROW") return KEY_RIGHT_ARROW;
  if (u == "HOME")  return KEY_HOME;
  if (u == "END")   return KEY_END;
  if (u == "CAPSLOCK") return KEY_CAPS_LOCK;
  if (u.length() == 2 && u[0] == 'F') { int f = u.substring(1).toInt(); if (f >= 1 && f <= 9) return KEY_F1 + (f - 1); }
  if (u == "F10") return KEY_F10;
  if (u == "F11") return KEY_F11;
  if (u == "F12") return KEY_F12;
  if (t.length() == 1) return (uint8_t)t[0];     // zwykły znak
  return 0;
}

}  // namespace boruta
