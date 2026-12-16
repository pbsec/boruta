#include "hid/UsbMsc.h"

#include <SD.h>
#include <USBMSC.h>

namespace boruta {

static USBMSC g_msc;
static bool g_registered = false;
static bool g_armed = false;

// Odczyt/zapis całych 512-bajtowych sektorów karty (offset wewnątrz sektora = 0
// w normalnym użyciu MSC). bufsize jest wielokrotnością rozmiaru sektora.
static int32_t mscRead(uint32_t lba, uint32_t offset, void* buffer, uint32_t bufsize) {
  (void)offset;
  uint32_t n = bufsize / 512;
  uint8_t* b = (uint8_t*)buffer;
  for (uint32_t i = 0; i < n; ++i)
    if (!SD.readRAW(b + i * 512, lba + i)) return -1;
  return (int32_t)bufsize;
}

static int32_t mscWrite(uint32_t lba, uint32_t offset, uint8_t* buffer, uint32_t bufsize) {
  (void)offset;
  uint32_t n = bufsize / 512;
  for (uint32_t i = 0; i < n; ++i)
    if (!SD.writeRAW(buffer + i * 512, lba + i)) return -1;
  return (int32_t)bufsize;
}

void usbMscBegin(bool present) {
  uint32_t secSize = SD.sectorSize();
  uint32_t secCount = (uint32_t)SD.numSectors();
  if (secSize == 0 || secCount == 0) return;   // brak karty -> nie wystawiaj dysku

  g_msc.vendorID("boruta");
  g_msc.productID("SD");
  g_msc.productRevision("1.0");
  g_msc.onRead(mscRead);
  g_msc.onWrite(mscWrite);
  // Stan nośnika USTAWIAMY PRZED begin() (kanoniczny wzorzec ESP32 USBMSC) — host
  // (Windows i macOS) czyta go przy enumeracji. Ustawianie po begin()/USB.begin()
  // bywało ignorowane (macOS) albo psuło enumerację composite.
  g_msc.mediaPresent(present);
  g_msc.begin(secCount, (uint16_t)secSize);    // PRZED USB.begin()
  g_registered = true;
  g_armed = present;
}

bool usbMscAvailable() { return g_registered; }

void usbMscPresent(bool on) {
  if (!g_registered) return;
  g_msc.mediaPresent(on);
  g_armed = on;
}

bool usbMscArmed() { return g_armed; }

}  // namespace boruta
