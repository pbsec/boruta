#include "modules/ble/BleCore.h"

#include <BLEDevice.h>
#include <BLEScan.h>
#include <BLEAdvertising.h>

#include "core/Settings.h"

namespace boruta {

static bool g_bleInited = false;

void bleEnsureInit() {
  if (g_bleInited) return;
  // Init RAZ, z nazwą urządzenia z ustawień (używana m.in. przy parowaniu BadBLE).
  // Nigdy nie wołamy BLEDevice::deinit — Bluedroid źle znosi cykl init/deinit (crash).
  BLEDevice::init(Settings::instance().bleName().c_str());
  g_bleInited = true;
}

void bleStopAll() {
  if (!g_bleInited) return;
  // Najpierw dokończ ewentualny task GATT (connect/odczyt) z poprzedniego modułu —
  // inaczej uruchomienie skanu/reklamy teraz = dwie równoległe operacje Bluedroid.
  bleAbortGatt();
  // Zwolnij współdzielone zasoby poprzedniego trybu BLE: advertising i skan.
  BLEAdvertising* adv = BLEDevice::getAdvertising();
  if (adv) adv->stop();
  BLEScan* sc = BLEDevice::getScan();
  if (sc) sc->stop();
}

}  // namespace boruta
