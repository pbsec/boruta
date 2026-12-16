// Disclaimer.h — ekran odpowiedzialnego użycia, pokazywany RAZ przy pierwszym boocie
// (flaga w NVS). Akceptacja [OK] zapisuje zgodę i zdejmuje ekran.
#pragma once

#include "core/Module.h"

namespace boruta {

class Disclaimer : public Module {
 public:
  const char* title() const override { return "Odpowiedzialne uzycie"; }
  void handleKey(const InputEvent& ev) override;
  void draw(M5GFX& g) override;
};

}  // namespace boruta
