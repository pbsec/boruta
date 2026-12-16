// RfidCore.h — wspólna instancja czytnika + detekcja sprzętu (WS1850S/MFRC522 @ I2C).
#pragma once

#include "modules/rfid/Mfrc522.h"

namespace boruta {

Mfrc522& rfidDriver();   // wspólna instancja (init raz)
void rfidBusBegin();     // Wire.begin(2,1) raz — szyna Grove ADV (GPIO2=SDA, GPIO1=SCL)
bool rfidBegin();        // bus + pełny init sterownika; true gdy chip obecny
bool rfidPresent();      // bus + nieniszczący probe (detekcja sprzętu w menu)

}  // namespace boruta
