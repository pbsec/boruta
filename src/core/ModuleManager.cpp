#include "core/ModuleManager.h"

#include "ui/Theme.h"

namespace boruta {

void ModuleManager::push(Module* m) {
  if (!m) return;
  if (!stack_.empty()) stack_.back()->onExit();
  m->setManager(this);
  stack_.push_back(m);
  m->onEnter();
  dirty_ = true;
}

void ModuleManager::pop() {
  if (stack_.size() <= 1) return;   // nie zdejmuj root (pusty stos = czarny ekran)
  Module* m = stack_.back();
  m->onExit();
  stack_.pop_back();
  delete m;
  if (!stack_.empty()) stack_.back()->onEnter();
  dirty_ = true;
}

void ModuleManager::replace(Module* m) {
  if (!stack_.empty()) {
    Module* old = stack_.back();
    old->onExit();
    stack_.pop_back();
    delete old;
  }
  push(m);
}

Module* ModuleManager::top() {
  return stack_.empty() ? nullptr : stack_.back();
}

void ModuleManager::loop() {
  Module* m = top();
  if (!m) return;

  // Wejście
  auto events = Hal::instance().pollInput();
  for (const auto& ev : events) {
    m->handleKey(ev);
    dirty_ = true;
    // top() mógł się zmienić (push/pop w handleKey) — przerwij dyspozycję.
    if (top() != m) { m = top(); break; }
  }
  if (!m) return;

  // Logika czasowa
  m->tick(millis());

  // Rysowanie tylko gdy potrzeba
  if (dirty_) {
    // Przy zmianie aktywnego modułu czyścimy cały ekran raz (koniec „nałożonego"
    // poprzedniego ekranu — moduły rysują tylko swoje obszary, bez pełnego clear).
    // Czyścimy kolorem TŁA MOTYWU (nie czernią) — inaczej dla motywów o jasnym/
    // kolorowym tle (Light, Cyberpunk) przerwy między napisami zostają czarne,
    // bo moduły rysują „w miejscu" i nie malują całego tła.
    if (m != lastDrawn_) { Hal::instance().gfx().fillScreen(theme::BG); lastDrawn_ = m; }
    m->draw(Hal::instance().gfx());
    dirty_ = false;
  }
}

}  // namespace boruta
