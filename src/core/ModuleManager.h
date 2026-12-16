// ModuleManager.h — stos modułów + pętla wejście/rysowanie.
#pragma once

#include <vector>

#include "core/Module.h"

namespace boruta {

class ModuleManager {
 public:
  // Przejmuje własność wskaźnika (delete przy pop/replace).
  void push(Module* m);
  void pop();
  void replace(Module* m);
  Module* top();

  // Wymuś przerysowanie w najbliższej klatce.
  void invalidate() { dirty_ = true; }

  // Jedna iteracja pętli głównej.
  void loop();

 private:
  std::vector<Module*> stack_;
  bool dirty_ = true;
  Module* lastDrawn_ = nullptr;   // do pełnego czyszczenia ekranu przy zmianie modułu
};

}  // namespace boruta
