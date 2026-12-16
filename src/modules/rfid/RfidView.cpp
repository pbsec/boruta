#include "modules/rfid/RfidView.h"

#include <SD.h>
#include <cstring>

#include "boruta_config.h"
#include "core/ModuleManager.h"
#include "hal/Hal.h"
#include "modules/rfid/RfidMifare.h"
#include "ui/Theme.h"
#include "ui/Ui.h"

namespace boruta {

static const char* H = "0123456789ABCDEF";

void RfidView::onEnter() {
  mode_ = Mode::Pick; sel_ = 0; files_.clear();
  if (!Hal::instance().sdReady()) return;
  File d = SD.open(BORUTA_ROOT "/rfid");
  if (d && d.isDirectory()) {
    for (File f = d.openNextFile(); f && files_.size() < 64; f = d.openNextFile()) {
      String nm = f.name(); nm = nm.substring(nm.lastIndexOf('/') + 1);
      if (!f.isDirectory() && nm.endsWith(".mfd")) files_.push_back(nm);
      f.close();
    }
    d.close();
  }
}

void RfidView::loadSelected() {
  memset(data_, 0, sizeof(data_));
  memset(cracked_, 0, sizeof(cracked_));
  name_ = files_[sel_];
  String base = String(BORUTA_ROOT) + "/rfid/" + name_;
  File f = SD.open(base, FILE_READ);
  if (!f) { totalBlocks_ = 0; return; }
  int n = f.read(data_, sizeof(data_)); f.close();
  totalBlocks_ = n / 16;
  sectorCount_ = (totalBlocks_ >= 256) ? 40 : (totalBlocks_ >= 64) ? 16 : (totalBlocks_ >= 20) ? 5 : (totalBlocks_ / 4);

  // .keys -> które sektory złamane
  String kp = base; kp.replace(".mfd", ".keys");
  File kf = SD.open(kp, FILE_READ);
  if (kf) {
    while (kf.available()) {
      String line = kf.readStringUntil('\n'); line.trim();
      if (line.length() < 2 || line[0] != 'S') continue;
      int sp = line.indexOf(' ');
      int sec = line.substring(1, sp < 0 ? line.length() : sp).toInt();
      if (sec >= 0 && sec < 40 && line.indexOf("---") < 0) cracked_[sec] = true;
    }
    kf.close();
  }
  scroll_ = 0; mode_ = Mode::View;
}

int RfidView::visRows() const {
  return (BORUTA_SCREEN_H - theme::STATUS_H - 2 - theme::FOOTER_H - 14) / 10;  // -14 na nagłówek
}

void RfidView::handleKey(const InputEvent& ev) {
  if (mode_ == Mode::Pick) {
    int n = (int)files_.size();
    switch (ev.key) {
      case Key::Back: if (mgr_) mgr_->pop(); return;
      case Key::Up:   if (sel_ > 0) sel_--; break;
      case Key::Down: if (sel_ < n - 1) sel_++; break;
      case Key::Select: if (n > 0) loadSelected(); break;
      default: break;
    }
    if (mgr_) mgr_->invalidate();
    return;
  }
  // View
  int vis = visRows();
  switch (ev.key) {
    case Key::Back:  mode_ = Mode::Pick; break;
    case Key::Up:    if (scroll_ > 0) scroll_--; break;
    case Key::Down:  if (scroll_ < totalBlocks_ - 1) scroll_++; break;
    case Key::Left:  scroll_ -= vis; if (scroll_ < 0) scroll_ = 0; break;
    case Key::Right: scroll_ += vis; if (scroll_ > totalBlocks_ - 1) scroll_ = totalBlocks_ - 1; break;
    default: break;
  }
  if (mgr_) mgr_->invalidate();
}

void RfidView::drawPick(M5GFX& g) {
  ui::drawList(g, (int)files_.size(), sel_,
    [&](M5GFX& gg, int idx, int x, int y, int w, int h, bool sel) {
      gg.setTextSize(1); gg.setTextDatum(middle_left);
      gg.setTextColor(sel ? theme::ACCENT : theme::FG, sel ? theme::BARBG : theme::BG);
      gg.drawString(files_[idx], x + 6, y + h / 2);
    });
  ui::drawKeyHints(g, "[`]Wstecz|[;/.]Nawig|[OK]Podglad");
}

void RfidView::drawDump(M5GFX& g) {
  const int top = theme::STATUS_H + 2;
  g.fillRect(0, top, BORUTA_SCREEN_W, BORUTA_SCREEN_H - top - theme::FOOTER_H, theme::BG);
  g.setTextSize(1); g.setTextDatum(top_left);

  // nagłówek: UID + SAK z bloku 0
  char hdr[40];
  snprintf(hdr, sizeof(hdr), "UID %02X%02X%02X%02X  SAK %02X  blk %d",
           data_[0], data_[1], data_[2], data_[3], data_[5], totalBlocks_);
  g.setTextColor(theme::ACCENT, theme::BG);
  g.drawString(hdr, 4, top);

  int vis = visRows();
  int y = top + 13;
  for (int i = 0; i < vis && (scroll_ + i) < totalBlocks_; ++i) {
    int b = scroll_ + i;
    char line[48];
    char* p = line;
    p += snprintf(p, 6, "B%02d ", b);
    for (int k = 0; k < 16; ++k) { *p++ = H[data_[b * 16 + k] >> 4]; *p++ = H[data_[b * 16 + k] & 0xF]; }
    *p = 0;
    bool trailer = rfid::blockIsTrailer(b);
    int sec = rfid::blockSector(b);
    uint16_t c = trailer ? (sec < 40 && cracked_[sec] ? theme::OK : theme::WARN) : theme::FG;
    g.setTextColor(c, theme::BG);
    g.drawString(line, 4, y);
    y += 10;
  }
  ui::drawKeyHints(g, "[`]Lista|[;/.]Blok|[,/]Strona");
}

void RfidView::draw(M5GFX& g) {
  auto& hal = Hal::instance();
  ui::drawStatusBar(g, mode_ == Mode::Pick ? "RFID / Podglad" : name_.c_str(),
                    hal.sdReady(), hal.batteryLevel(), hal.isCharging());
  if (mode_ == Mode::Pick) drawPick(g); else drawDump(g);
}

}  // namespace boruta
