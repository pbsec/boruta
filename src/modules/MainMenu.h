// MainMenu.h — root boruty (zwięzły): sekcja "Ataki" z dashboardami recon
// (WiFi/BLE) + RFID, wejście do pełnego katalogu "Modules", oraz System.
#pragma once

#include "boruta_config.h"
#include "modules/GroupedMenu.h"

namespace boruta {

class MainMenu : public GroupedMenu {
 public:
  MainMenu();

  const char* title() const override { return BORUTA_NAME; }
  void onEnter() override;

 protected:
  const char* barText() const override { return BORUTA_NAME " " BORUTA_VERSION; }
};

}  // namespace boruta
