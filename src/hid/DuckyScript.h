// DuckyScript.h — prosty interpreter DuckyScript (podzbiór), wykonywany krokowo.
// Obsługa: REM/#, DELAY, DEFAULTDELAY, STRING, STRINGLN, ENTER/TAB/SPACE/ESC/strzałki,
// GUI/CTRL/ALT/SHIFT + kombinacje, REPEAT n.
#pragma once

#include <Arduino.h>

#include <vector>

#include "hid/ITyper.h"

namespace boruta {

class DuckyRunner {
 public:
  enum class Status { Idle, Running, Done };

  void load(const String& script);     // dzieli na linie
  void reset();
  Status step(ITyper& hid, uint32_t now);  // wykonuje bieżącą linię jeśli minął DELAY

  int line() const { return idx_; }
  int total() const { return (int)lines_.size(); }

 private:
  void execLine(ITyper& hid, const String& line, uint32_t now);

  std::vector<String> lines_;
  int idx_ = 0;
  uint32_t waitUntil_ = 0;
  uint32_t defaultDelay_ = 0;
  String lastLine_;
  Status status_ = Status::Idle;
};

}  // namespace boruta
