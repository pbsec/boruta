// InfoModule.h — ekran Info/About z sekcją odpowiedzialności.
// Zgodnie z decyzją: odpowiedzialność tutaj (nie twarde bramki per akcja).
#pragma once

#include "core/Module.h"

namespace boruta {

class InfoModule : public Module {
 public:
  const char* title() const override { return "Info"; }
  void handleKey(const InputEvent& ev) override;
  void draw(M5GFX& g) override;

 private:
  int scroll_ = 0;
};

}  // namespace boruta
