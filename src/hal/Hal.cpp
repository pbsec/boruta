#include "hal/Hal.h"

#include <algorithm>

#include "boruta_config.h"
#include "core/Settings.h"

namespace boruta {

// UWAGA (VERIFY dla ADV): piny SPI karty SD. Wartości poniżej to układ
// oryginalnego Cardputera; dla ADV potwierdź w dokumentacji M5 / schemacie.
// Jeśli M5Cardputer wystawia własny init SD, można go użyć zamiast tego.
static constexpr int kSdSck  = 40;
static constexpr int kSdMiso = 39;
static constexpr int kSdMosi = 14;
static constexpr int kSdCs   = 12;

Hal& Hal::instance() {
  static Hal hal;
  return hal;
}

void Hal::begin() {
  auto cfg = M5.config();
  M5Cardputer.begin(cfg, /*enableKeyboard=*/true);

  // Landscape 240x135. Samokorekta orientacji: niektóre wersje biblioteki M5 zmieniają
  // natywną orientację panelu ADV i wtedy rotacja 1 wychodzi PIONOWO. Wymuszamy poziom —
  // ustaw rotację i jeśli ekran jest wyższy niż szerszy, przejdź na prostopadłą rotację.
  auto& disp = M5Cardputer.Display;
  disp.setRotation(1);
  if (disp.width() < disp.height()) {
    disp.setRotation(0);                // panel natywnie landscape -> 0 daje 240x135
    if (disp.width() < disp.height()) disp.setRotation(3);  // awaryjnie druga landscape
  }
  // Domyślny font (Font0, 6x8) — ostry/czytelny. Polskie znaki: bazowa litera Font0 +
  // dorysowany diakrytyk (ui::drawAuto) — ten sam rozmiar 1:1 co reszta tekstu.
  disp.setBrightness(120);
  disp.fillScreen(TFT_BLACK);

  M5Cardputer.Speaker.begin();         // głośnik ES8311 — bez tego tone() milczy
  M5Cardputer.Speaker.setVolume(55);

  // SD po współdzielonym SPI
  SPI.begin(kSdSck, kSdMiso, kSdMosi, kSdCs);
  sd_ok_ = SD.begin(kSdCs, SPI, 25000000);
  if (sd_ok_) {
    ensureDir(BORUTA_ROOT);
    ensureDir(BORUTA_DIR_CONFIG);
    ensureDir(BORUTA_DIR_LOOT);
  }
}

bool Hal::ensureDir(const char* path) {
  if (!sd_ok_) return false;
  if (SD.exists(path)) return true;
  return SD.mkdir(path);
}

bool Hal::sdRemount() {
  // NIE ruszamy SPI (może współdzielić szynę z ekranem) — tylko re-init karty.
  // Po WiFi karta bywa kapryśna: kilka prób z odstępem i niższym zegarem.
  SD.end();
  delay(60);
  for (int i = 0; i < 4; ++i) {
    if (SD.begin(kSdCs, SPI, 20000000)) { sd_ok_ = true; return true; }
    SD.end();
    delay(120);
  }
  sd_ok_ = false;
  return false;
}

std::vector<InputEvent> Hal::pollInput() {
  std::vector<InputEvent> out;
  M5Cardputer.update();

  if (!M5Cardputer.Keyboard.isChange()) {
    // Brak zmiany stanu klawiszy — nic nowego.
    // (Trzymanie klawisza nie generuje powtórzeń; autorepeat dodamy później.)
    return out;
  }

  auto st = M5Cardputer.Keyboard.keysState();

  // Zbierz aktualnie trzymane znaki (typ elementu zależy od wersji biblioteki).
  auto held = st.word;

  // Edge-detekcja: znak jest "nowo wciśnięty", jeśli nie był trzymany w poprzedniej klatce.
  auto wasHeld = [&](char c) {
    return std::find(prev_held_.begin(), prev_held_.end(), c) != prev_held_.end();
  };

  for (char c : held) {
    if (wasHeld(c)) continue;
    switch (c) {
      case ';': out.push_back({Key::Up, c});    break;
      case '.': out.push_back({Key::Down, c});  break;
      case ',': out.push_back({Key::Left, c});  break;
      case '/': out.push_back({Key::Right, c}); break;
      case '`': out.push_back({Key::Back, c});  break;
      default:  out.push_back({Key::Char, c});  break;
    }
  }

  // Enter/Backspace poza strumieniem znaków (flagi klawiatury, edge-detekcja).
  static bool prevEnter = false, prevDel = false;
  if (st.enter && !prevEnter) out.push_back({Key::Select, '\n'});
  prevEnter = st.enter;
  if (st.del && !prevDel) out.push_back({Key::Char, (char)8});   // backspace -> edycja tekstu
  prevDel = st.del;

  prev_held_.assign(held.begin(), held.end());
  return out;
}

int Hal::batteryLevel() {
  // Odczyt ADC baterii jest zaszumiony i „skacze". Czytamy rzadko (co ~5 s),
  // wygładzamy (EMA) i zaokrąglamy do 5% — stabilny wskaźnik zamiast migotania.
  static int smoothed = -1;
  static uint32_t lastRead = 0;
  uint32_t now = millis();
  if (smoothed < 0 || now - lastRead > 5000) {
    lastRead = now;
    int raw = M5.Power.getBatteryLevel();   // -1 jeśli brak pomiaru
    if (raw < 0) return -1;
    smoothed = (smoothed < 0) ? raw : (smoothed * 3 + raw) / 4;
  }
  if (smoothed < 0) return -1;
  int rounded = ((smoothed + 2) / 5) * 5;    // do najbliższych 5%
  return rounded > 100 ? 100 : rounded;
}

bool Hal::isCharging() {
  return M5.Power.isCharging();
}

// --- IR TX (GPIO44) ---
static constexpr int     kIrPin  = 44;    // ADV: emiter IR (tylko TX), 940nm
static constexpr uint8_t kIrDuty = 128;   // ~50% z 8-bit (nośna)
static uint16_t s_irFreq = 0;             // aktualna częstotliwość nośnej LEDC

void Hal::irBegin() {
  ledcAttach(kIrPin, 38000, 8);
  ledcWrite(kIrPin, 0);                   // nośna OFF
  s_irFreq = 38000;
}

void Hal::irEnd() {
  ledcWrite(kIrPin, 0);
  ledcDetach(kIrPin);
  s_irFreq = 0;
}

void Hal::irSendRaw(const uint16_t* durations, size_t count, uint16_t carrierHz) {
  if (carrierHz == 0) carrierHz = 38000;
  if (carrierHz != s_irFreq) { ledcChangeFrequency(kIrPin, carrierHz, 8); s_irFreq = carrierHz; }
  for (size_t i = 0; i < count; ++i) {
    ledcWrite(kIrPin, (i & 1) ? 0 : kIrDuty);   // parzyste = mark (nośna ON), nieparzyste = space
    uint32_t us = durations[i];
    // delayMicroseconds jest pewne ~do 16 ms; dłuższe przerwy dzielimy.
    while (us > 16000) { delayMicroseconds(16000); us -= 16000; }
    if (us) delayMicroseconds(us);
  }
  ledcWrite(kIrPin, 0);                    // na koniec nośna OFF
}

void Hal::notifyLoot() {
  if (!Settings::instance().beepEnabled()) return;
  // Krótki, dyskretny sygnał sukcesu. Bez blokującego delay() — notifyLoot() bywa
  // wołane z tick() podczas aktywnego przechwytu, a 250 ms delay zacinało UI/input.
  // tone(freq, ms) gra asynchronicznie, więc tylko go zlecamy i wracamy.
  M5Cardputer.Speaker.setVolume(55);
  M5Cardputer.Speaker.tone(2400, 120);
}

}  // namespace boruta
