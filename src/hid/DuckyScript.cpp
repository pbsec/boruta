#include "hid/DuckyScript.h"

#include <USBHIDKeyboard.h>

namespace boruta {

static bool isModifier(const String& up, uint8_t& out) {
  if (up == "GUI" || up == "WINDOWS" || up == "COMMAND") { out = KEY_LEFT_GUI;  return true; }
  if (up == "CTRL" || up == "CONTROL")                   { out = KEY_LEFT_CTRL; return true; }
  if (up == "ALT"  || up == "OPTION")                    { out = KEY_LEFT_ALT;  return true; }
  if (up == "SHIFT")                                     { out = KEY_LEFT_SHIFT;return true; }
  return false;
}

void DuckyRunner::load(const String& script) {
  lines_.clear();
  int start = 0;
  int n = script.length();
  for (int i = 0; i <= n; ++i) {
    if (i == n || script[i] == '\n') {
      String ln = script.substring(start, i);
      ln.replace("\r", "");
      lines_.push_back(ln);
      start = i + 1;
    }
  }
  reset();
}

void DuckyRunner::reset() {
  idx_ = 0;
  waitUntil_ = 0;
  defaultDelay_ = 0;
  lastLine_ = "";
  status_ = lines_.empty() ? Status::Done : Status::Running;
}

DuckyRunner::Status DuckyRunner::step(ITyper& hid, uint32_t now) {
  if (status_ == Status::Done) return status_;
  if (now < waitUntil_) return Status::Running;
  if (idx_ >= (int)lines_.size()) { status_ = Status::Done; return status_; }

  String line = lines_[idx_++];
  execLine(hid, line, now);
  if (idx_ >= (int)lines_.size()) status_ = Status::Done;
  return status_;
}

void DuckyRunner::execLine(ITyper& hid, const String& rawLine, uint32_t now) {
  String line = rawLine;
  line.trim();
  waitUntil_ = now;  // domyślnie bez dodatkowej zwłoki (ustawiamy niżej)

  if (line.isEmpty()) return;

  int sp = line.indexOf(' ');
  String cmd = (sp < 0) ? line : line.substring(0, sp);
  String rest = (sp < 0) ? "" : line.substring(sp + 1);
  String cmdU = cmd; cmdU.toUpperCase();

  if (cmdU == "REM" || line.startsWith("#")) return;

  if (cmdU == "DELAY") { waitUntil_ = now + (uint32_t)rest.toInt(); return; }
  if (cmdU == "DEFAULTDELAY" || cmdU == "DEFAULT_DELAY") { defaultDelay_ = rest.toInt(); return; }

  if (cmdU == "STRING")   { hid.typeString(rest); waitUntil_ = now + defaultDelay_; lastLine_ = line; return; }
  if (cmdU == "STRINGLN") { hid.typeString(rest); hid.tap(KEY_RETURN); waitUntil_ = now + defaultDelay_; lastLine_ = line; return; }

  if (cmdU == "REPEAT") {
    int cnt = rest.toInt();
    for (int i = 0; i < cnt && !lastLine_.isEmpty(); ++i) execLine(hid, lastLine_, now);
    return;
  }

  // Linia klawiszowa: modyfikatory (rozdzielone spacją lub '-') + opcjonalny klawisz.
  String work = line; work.replace("-", " ");
  uint8_t mods[4]; int nmods = 0; uint8_t finalKey = 0;
  int pos = 0;
  while (pos < (int)work.length()) {
    int s2 = work.indexOf(' ', pos);
    String tok = (s2 < 0) ? work.substring(pos) : work.substring(pos, s2);
    pos = (s2 < 0) ? work.length() : s2 + 1;
    if (tok.isEmpty()) continue;
    String tokU = tok; tokU.toUpperCase();
    uint8_t m;
    if (isModifier(tokU, m)) { if (nmods < 4) mods[nmods++] = m; }
    else { finalKey = hid.keyFromToken(tok); }
  }
  if (nmods > 0 || finalKey) hid.combo(mods, nmods, finalKey);
  waitUntil_ = now + defaultDelay_;
  lastLine_ = line;
}

}  // namespace boruta
