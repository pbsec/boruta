#include "modules/ir/TvBGone.h"

#include <SD.h>
#include <WiFi.h>

#include "boruta_config.h"
#include "core/ModuleManager.h"
#include "hal/Hal.h"
#include "ui/Theme.h"
#include "ui/Ui.h"

namespace boruta {

using ir::TvCode;

static const char* regionName(uint8_t r) {
  return r == ir::REG_EU ? "EU" : r == ir::REG_US ? "US" : "All";
}

void TvBGone::onEnter() {
  // Radio off — stabilniejsze timingi mark/space (bit-bang) i tak IR nie potrzebuje WiFi/BLE.
  WiFi.mode(WIFI_OFF);
  Hal::instance().irBegin();

  codes_.clear();
  for (size_t i = 0; i < ir::kTvCodeCount; ++i) {
    const ir::TvEntry& e = ir::kTvCodes[i];
    codes_.push_back({ {e.proto, e.carrier, e.addr, e.cmd}, e.region, e.brand });
  }
  loadSdCodes();

  running_ = false;
  done_ = false;
  idx_ = -1;
  sent_ = 0;
  curBrand_ = "";
  // policz pasujące do bieżącego regionu
  total_ = 0;
  for (auto& e : codes_) if (matchesRegion(e.region)) ++total_;
}

void TvBGone::onExit() {
  Hal::instance().irEnd();
}

bool TvBGone::matchesRegion(uint8_t r) const {
  if (region_ == ir::REG_ALL) return true;
  return r == region_ || r == ir::REG_ALL;
}

// Doładuj kody z SD: wiersze "proto,carrier,addrHex,cmdHex,region" (# = komentarz).
void TvBGone::loadSdCodes() {
  sdCount_ = 0;
  if (!Hal::instance().sdReady()) return;
  String path = String(BORUTA_ROOT) + "/ir/codes.csv";
  if (!SD.exists(path)) return;
  File f = SD.open(path, FILE_READ);
  if (!f) return;
  while (f.available() && codes_.size() < 400) {
    String line = f.readStringUntil('\n'); line.trim();
    if (line.isEmpty() || line[0] == '#') continue;
    // podziel po przecinkach (max 5 pól)
    int p[4]; int pc = 0;
    for (int i = 0; i < (int)line.length() && pc < 4; ++i) if (line[i] == ',') p[pc++] = i;
    if (pc < 4) continue;
    auto fld = [&](int a, int b) { return line.substring(a, b); };
    long proto   = fld(0, p[0]).toInt();
    long carrier = fld(p[0] + 1, p[1]).toInt();
    long addr    = strtol(fld(p[1] + 1, p[2]).c_str(), nullptr, 16);
    long cmd     = strtol(fld(p[2] + 1, p[3]).c_str(), nullptr, 16);
    long region  = fld(p[3] + 1, line.length()).toInt();
    if (proto < 0 || proto >= ir::P_COUNT) continue;
    codes_.push_back({ {(uint8_t)proto, (uint16_t)carrier, (uint32_t)addr, (uint16_t)cmd},
                       (uint8_t)region, "SD" });
    ++sdCount_;
  }
  f.close();
}

int TvBGone::nextIndex(int from) const {
  for (int i = from; i < (int)codes_.size(); ++i)
    if (matchesRegion(codes_[i].region)) return i;
  return -1;
}

void TvBGone::sendOne(const TvCode& c) {
  uint16_t buf[400];
  size_t n = ir::buildFrame(c, buf, sizeof(buf) / sizeof(buf[0]));
  if (n == 0) return;
  uint16_t carrier = c.carrier ? c.carrier : ir::defaultCarrier(c.proto);
  uint8_t rep = ir::defaultRepeats(c.proto);
  for (uint8_t r = 0; r < rep; ++r) {
    Hal::instance().irSendRaw(buf, n, carrier);
    delay(40);   // odstęp między ramkami (powtórki)
  }
}

void TvBGone::handleKey(const InputEvent& ev) {
  switch (ev.key) {
    case Key::Back: if (mgr_) mgr_->pop(); return;
    case Key::Select:
      // start/stop sweep
      if (running_) { running_ = false; }
      else {
        running_ = true; done_ = false; sent_ = 0; idx_ = -1;
        total_ = 0; for (auto& e : codes_) if (matchesRegion(e.region)) ++total_;
      }
      break;
    case Key::Left:
    case Key::Right:
      // cykl regionu (tylko gdy nie nadajemy)
      if (!running_) {
        region_ = (region_ + 1) % 3;
        total_ = 0; for (auto& e : codes_) if (matchesRegion(e.region)) ++total_;
      }
      break;
    default:
      if (ev.key == Key::Char && ev.ch == 'r' && !running_) {
        region_ = (region_ + 1) % 3;
        total_ = 0; for (auto& e : codes_) if (matchesRegion(e.region)) ++total_;
      }
      break;
  }
  if (mgr_) mgr_->invalidate();
}

void TvBGone::tick(uint32_t now) {
  if (running_) {
    int next = nextIndex(idx_ + 1);
    if (next < 0) {                 // koniec rundy
      running_ = false; done_ = true;
      if (mgr_) mgr_->invalidate();
      return;
    }
    idx_ = next;
    curBrand_ = codes_[idx_].brand;
    sendOne(codes_[idx_].code);
    ++sent_;
    lastSend_ = now;
    // NIE odświeżamy po każdym kodzie — redraw jest throttlowany niżej (koniec migania).
  }
  if (now - lastDraw_ > 250) { lastDraw_ = now; if (mgr_) mgr_->invalidate(); }
}

void TvBGone::draw(M5GFX& g) {
  auto& hal = Hal::instance();
  ui::drawStatusBar(g, title(), hal.sdReady(), hal.batteryLevel(), hal.isCharging());

  const int top = theme::STATUS_H + 2;
  g.setTextSize(1);
  g.setTextDatum(top_left);

  // Rysujemy „w miejscu" tekstem z tłem (opaque) — bez pełnego fillRect, więc nie ma
  // czarnego błysku. Wartości dopychamy spacjami, by skasować dłuższy poprzedni tekst.
  // drawField trs etykietę+wartość i rysuje przez drawAuto (lokalizacja + PL 1:1).
  auto padRow = [&](int yy, const char* label, const String& val, uint16_t vc) {
    ui::drawField(g, yy, label, val, vc, 70, 26);
  };

  int y = top;
  ui::drawStatusWord(g, y, running_ ? "NADAJE" : (done_ ? "gotowe" : "zatrzymane"),
                     running_ ? theme::DANGER : (done_ ? theme::OK : theme::DIM), 12);
  y += 14;
  padRow(y, "Region", String(regionName(region_)), theme::ACCENT); y += 12;
  padRow(y, "Kodow",  String(total_) + (sdCount_ ? (" (+" + String(sdCount_) + " SD)") : String("")), theme::FG); y += 12;
  padRow(y, "Postep", String(sent_) + "/" + String(total_), theme::FG); y += 12;
  padRow(y, "Marka",  (running_ || done_) ? String(curBrand_) : String(""), theme::FG); y += 12;

  // pasek postępu — rysowany w miejscu (wypełnienie + reszta tłem), bez pełnego clear
  int bx = 6, by = y + 2, bw = BORUTA_SCREEN_W - 12, bh = 8;
  g.drawRect(bx, by, bw, bh, theme::DIM);
  int fill = total_ > 0 ? (bw - 2) * sent_ / total_ : 0;
  if (fill > bw - 2) fill = bw - 2;
  g.fillRect(bx + 1, by + 1, fill, bh - 2, running_ ? theme::DANGER : theme::OK);
  g.fillRect(bx + 1 + fill, by + 1, (bw - 2) - fill, bh - 2, theme::BG);

  g.setTextColor(theme::WARN, theme::BG);

  // footer: drawKeyHints sam czyści swój pasek (BARBG), więc nie dublujemy clear
  ui::drawKeyHints(g, running_ ? "[`]Wstecz|[OK]Stop"
                                : "[`]Wstecz|[OK]Start|[,/]Region");
}

}  // namespace boruta
