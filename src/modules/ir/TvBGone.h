// TvBGone.h — sekwencyjny nadajnik kodów "power" (wyłącz TV). Działa na gołym ADV
// (emiter IR na GPIO44). Baza: wbudowana (TvCodes.h) + opcjonalnie SD
// (/boruta/ir/codes.csv). Record&Replay (wymaga odbiornika IR) — backlog.
#pragma once

#include <vector>

#include "core/Module.h"
#include "modules/ir/IrProtocol.h"
#include "modules/ir/TvCodes.h"

namespace boruta {

class TvBGone : public Module {
 public:
  const char* title() const override { return "IR / TV-B-Gone"; }

  void onEnter() override;
  void onExit() override;
  void handleKey(const InputEvent& ev) override;
  void tick(uint32_t now) override;
  void draw(M5GFX& g) override;

 private:
  struct Entry { ir::TvCode code; uint8_t region; const char* brand; };

  void loadSdCodes();                 // doładuj /boruta/ir/codes.csv (jeśli jest)
  bool matchesRegion(uint8_t r) const;
  void sendOne(const ir::TvCode& c);  // zbuduj + wyślij (z powtórkami)
  int  nextIndex(int from) const;     // następny pasujący do regionu (-1 = koniec)

  std::vector<Entry> codes_;
  uint8_t region_ = ir::REG_ALL;      // filtr sweepu
  bool    running_ = false;
  bool    done_ = false;
  int     idx_ = -1;                  // bieżący indeks w codes_
  int     sent_ = 0;                  // ile kodów wysłano w tej rundzie
  int     total_ = 0;                 // ile pasuje do regionu
  int     sdCount_ = 0;               // ile doczytano z SD
  const char* curBrand_ = "";
  uint32_t lastSend_ = 0;
  uint32_t lastDraw_ = 0;
};

}  // namespace boruta
