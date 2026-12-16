#include "modules/MainMenu.h"

#include <WiFi.h>

#include "modules/InfoModule.h"
#include "modules/ModulesMenu.h"
#include "modules/SettingsModule.h"
#include "modules/ble/BleScan.h"
#include "modules/hid/BadUsb.h"
#include "modules/rfid/RfidCore.h"
#include "modules/rfid/RfidScan.h"
#include "modules/tools/SdBrowser.h"
#include "modules/wifi/WifiScan.h"

namespace boruta {

MainMenu::MainMenu() {
  rows_ = {
    H("Ataki"),
    M("WiFi Dashboard", []() -> Module* { return new WifiScan(); }),
    M("BLE Dashboard",  []() -> Module* { return new BleScan(); }),
    M("BadUSB",         []() -> Module* { return new BadUsb(); }),
    MHw("RFID",         HW_RFID_HF, []() -> Module* { return new RfidScan(); }),

    H("Funkcje"),
    M("Modules",        []() -> Module* { return new ModulesMenu(); }),

    H("System"),
    M("File Manager (SD)", []() -> Module* { return new SdBrowser(); }),
    M("Ustawienia",     []() -> Module* { return new SettingsModule(); }),
    M("Info",           []() -> Module* { return new InfoModule(); }),
  };
  initCursor();
}

void MainMenu::onEnter() {
  WiFi.mode(WIFI_OFF);   // powrót do root: radio zbędne, czysty stan
  note_ = "";
  availableHw_ = HW_NONE;                 // detekcja czytnika RFID (nieniszcząca)
  if (rfidPresent()) availableHw_ |= HW_RFID_HF;
}

}  // namespace boruta
