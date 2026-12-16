// RfidView.h — RFID-aware podgląd zrzutu .mfd: UID/SAK z bloku 0, siatka hex per blok
// (trailery wyróżnione), status złamania sektorów z .keys. Zamiast bajtowej papki w SD.
#pragma once

#include <vector>

#include "core/Module.h"

namespace boruta {

class RfidView : public Module {
 public:
  const char* title() const override { return "RFID / Podglad"; }

  void onEnter() override;
  void handleKey(const InputEvent& ev) override;
  void draw(M5GFX& g) override;

 private:
  enum class Mode { Pick, View };
  void loadSelected();
  void drawPick(M5GFX& g);
  void drawDump(M5GFX& g);
  int  visRows() const;

  Mode     mode_ = Mode::Pick;
  std::vector<String> files_;
  int      sel_ = 0;
  String   name_;
  uint8_t  data_[4096];
  int      totalBlocks_ = 0;
  int      sectorCount_ = 0;
  bool     cracked_[40];
  int      scroll_ = 0;
};

}  // namespace boruta
