// UsbMsc.h — wystawienie karty SD jako dysku USB (Mass Storage), composite z HID.
// Wołane PRZED USB.begin() (rejestracja interfejsu MSC). Gdy brak karty — pomijane.
// Pozwala payloadom BadUSB kierować output na dysk boruty (karta SD), bez pliku
// na systemie ofiary. Backend: surowe sektory przez SD.readRAW/writeRAW.
#pragma once

namespace boruta {
void usbMscBegin(bool present = false);   // rejestruje MSC (jeśli karta); present=stan nośnika PRZED begin()
bool usbMscAvailable();      // true gdy MSC zarejestrowane (karta była obecna)
void usbMscPresent(bool on); // pokaż/ukryj nośnik hostowi (mount/unmount na żądanie)
bool usbMscArmed();          // czy nośnik aktualnie widoczny
}
