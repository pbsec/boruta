// Hal.h — cienka abstrakcja sprzętu nad biblioteką M5Cardputer.
// Cel: moduły boruty NIE zależą bezpośrednio od M5*, tylko od tego API.
// Dzięki temu wymiana płytki/biblioteki = zmiana tylko tutaj.
#pragma once

#include <M5Cardputer.h>
#include <SD.h>
#include <vector>

namespace boruta {

// Logiczne klawisze nawigacji (odseparowane od fizycznego layoutu Cardputera).
enum class Key : uint8_t {
  None,
  Up,      // ';'
  Down,    // '.'
  Left,    // ','
  Right,   // '/'
  Select,  // Enter
  Back,    // '`' (klawisz ESC na Cardputerze)
  Char     // dowolny znak — patrz InputEvent::ch
};

struct InputEvent {
  Key key = Key::None;
  char ch = 0;   // wypełnione gdy key == Key::Char
};

class Hal {
 public:
  static Hal& instance();

  void begin();

  // --- Wyświetlacz ---
  M5GFX& gfx() { return M5Cardputer.Display; }

  // --- Wejście: zwraca zdarzenia "key down" z tej klatki (edge-detected) ---
  std::vector<InputEvent> pollInput();

  // --- Karta SD ---
  bool sdReady() const { return sd_ok_; }
  bool ensureDir(const char* path);
  // Ponowny montaż karty. Po intensywnym WiFi karta na tej płytce potrafi
  // wypaść ze stanu gotowości (SD.open wisi ~kilka s i zwraca błąd) — remount
  // przywraca ją. Zwraca true, gdy karta znów gotowa.
  bool sdRemount();

  // --- Zasilanie / stan ---
  int batteryLevel();              // 0..100, -1 jeśli nieznany
  bool isCharging();

  // Powiadomienie o złapanym loot (handshake, NTLMv2...). Cardputer ADV nie ma
  // silniczka wibracji, więc sygnalizujemy krótkim dźwiękiem (głośnik ES8311).
  void notifyLoot();

  // --- IR (tylko nadawanie — ADV ma emiter IR na GPIO44, 940nm) ---
  // irBegin konfiguruje LEDC (nośna PWM, nie RMT — klawiatura/inne peryferia ADV
  // bywają na RMT), irEnd zwalnia pin. irSendRaw wysyła naprzemienne mark/space
  // (µs): indeks parzysty = mark (nośna ON), nieparzysty = space (OFF).
  void irBegin();
  void irEnd();
  void irSendRaw(const uint16_t* durations, size_t count, uint16_t carrierHz);

 private:
  Hal() = default;
  bool sd_ok_ = false;
  std::vector<char> prev_held_;    // znaki trzymane w poprzedniej klatce (do edge-detekcji)
};

}  // namespace boruta
