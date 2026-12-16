// BleCore.h — centralne zarządzanie stosem BLE. Stos inicjalizujemy RAZ i nigdy
// nie deinitujemy (Bluedroid źle znosi wielokrotny init/deinit -> crash). Każdy
// moduł BLE przy wejściu i wyjściu woła bleStopAll(), by zwolnić współdzielone
// zasoby (advertising, skan) poprzedniego trybu.
#pragma once

namespace boruta {

void bleEnsureInit();   // init BLE jeśli jeszcze nie (nazwa urządzenia z Settings)
void bleStopAll();      // zatrzymaj advertising i skan (reset aktywności BLE)
void bleAbortGatt();    // dokończ (join) ewentualny trwający task GATT — zapobiega
                        // dwóm równoległym operacjom Bluedroid (crash). Zdefiniowany
                        // w BleGatt.cpp; wołany z bleStopAll().

}  // namespace boruta
