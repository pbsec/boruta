// ModulesMenu.h — pełny katalog funkcji security, pogrupowany wg radia
// (WiFi / BLE / RFID / IR). Wejście z root ("Modules").
#pragma once

#include "modules/GroupedMenu.h"

namespace boruta {

class ModulesMenu : public GroupedMenu {
 public:
  ModulesMenu();

  const char* title() const override { return "Modules"; }
  void onEnter() override;   // nieniszcząca detekcja RFID -> odszarzenie wpisów

 protected:
  const char* barText() const override { return "Modules"; }
};

}  // namespace boruta
