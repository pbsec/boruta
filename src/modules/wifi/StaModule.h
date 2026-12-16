// StaModule.h — wspólna baza modułów "po połączeniu" (STA): skan sieci, wybór,
// auto-reconnect z zapamiętanych poświadczeń (lub prompt o hasło), łączenie.
// Po połączeniu woła hooki podklasy (onConnected/runningTick/drawRunning).
// Podklasy: Responder, Passive recon, Active recon (i przyszłe ofensywne).
#pragma once

#include "core/Module.h"
#include "modules/wifi/PromiscScanner.h"

namespace boruta {

class StaModule : public Module {
 public:
  void onEnter() override;
  void onExit() override;
  void handleKey(const InputEvent& ev) override;
  void tick(uint32_t now) override;
  void draw(M5GFX& g) override;

 protected:
  enum class St { Scanning, Pick, Ssid, Pass, Connecting, Running, Failed };

  // Hooki podklasy:
  virtual void onConnected() {}                 // mamy IP — start funkcji
  virtual void onDisconnected() {}              // stop funkcji (wyjście/rozłączenie)
  virtual void runningTick(uint32_t now) {}     // logika w trybie pracy
  virtual void runningKey(const InputEvent& ev) {}   // klawisze w trybie pracy (np. scroll)
  virtual void drawRunning(M5GFX& g) = 0;       // rysowanie ciała w trybie pracy
  virtual const char* barText() const = 0;      // tytuł paska statusu

  void startScan();
  void connect(bool fromSaved);

  St st_ = St::Scanning;
  String ssid_;
  bool open_ = false;
  String pass_;
  String ssidBuf_;                 // bufor wpisywania SSID sieci ukrytej

 private:
  void proceedAfterPick();         // po ustaleniu ssid_/open_: auto-reconnect / open / prompt
  void stopSniff();                // zatrzymaj nasłuch de-cloak
  PromiscScanner sniff_;           // de-cloak w tle na ekranie wyboru
  bool sniffing_ = false;
  int nFound_ = 0;
  int sel_ = 0;
  uint32_t connDeadline_ = 0;
  bool triedSaved_ = false;        // bieżąca próba z zapamiętanego PSK
  uint32_t scanStart_ = 0;         // start bieżącego skanu (self-heal zawieszonego skanu)
  uint32_t lastDraw_ = 0;
  int lastDrawnSt_ = -1;            // anty-migotanie: czyść obszar tylko przy zmianie stanu
};

}  // namespace boruta
