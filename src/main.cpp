// main.cpp — punkt wejścia boruty.
#include <Arduino.h>

#include "boruta_config.h"
#include "core/ModuleManager.h"
#include "core/Settings.h"
#include "hal/Hal.h"
#include "hid/Hid.h"
#include "modules/Disclaimer.h"
#include "modules/MainMenu.h"
#include "ui/Theme.h"

using namespace boruta;

static ModuleManager g_manager;

// --- Ekran bootowania z paskiem postępu i etapem ---
static void drawBoot(const char* stage, int pct) {
  auto& g = Hal::instance().gfx();
  g.fillScreen(theme::BG);

  // logo
  g.setTextDatum(middle_center);
  g.setTextColor(theme::ACCENT, theme::BG);
  g.setTextSize(3);
  g.drawString(BORUTA_NAME, BORUTA_SCREEN_W / 2, 40);
  g.setTextSize(1);
  g.setTextColor(theme::DIM, theme::BG);
  g.drawString(BORUTA_VERSION, BORUTA_SCREEN_W / 2, 64);

  // pasek postępu
  const int barW = 180, barH = 10;
  const int bx = (BORUTA_SCREEN_W - barW) / 2, by = 92;
  g.drawRect(bx, by, barW, barH, theme::DIM);
  int fill = (pct < 0) ? 0 : (pct > 100 ? 100 : pct);
  g.fillRect(bx + 1, by + 1, (barW - 2) * fill / 100, barH - 2, theme::ACCENT);

  // etykieta etapu
  g.setTextDatum(middle_center);
  g.setTextColor(theme::FG, theme::BG);
  g.drawString(stage, BORUTA_SCREEN_W / 2, by + barH + 12);
}

static void boot() {
  drawBoot("Start...", 10);
  Settings::instance().begin();      // wczytaj ustawienia
  drawBoot("USB-HID...", 50);
  boruta::hidTyper().begin();        // enumeracja USB-HID na starcie
  drawBoot("Gotowe", 100);
  delay(300);
}

void setup() {
  Hal::instance().begin();
  boot();
  g_manager.push(new MainMenu());
  // Disclaimer (odpowiedzialne uzycie) tylko przy 1. uruchomieniu — na wierzchu menu.
  if (!Settings::instance().accepted()) g_manager.push(new Disclaimer());
}

void loop() {
  g_manager.loop();
  delay(5);  // oddech dla WiFi/RTOS; input i tak jest edge-detected
}
