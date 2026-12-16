#include "modules/wifi/SnifferPcap.h"

#include <SD.h>
#include <WiFi.h>
#include <esp_wifi.h>
#include <cstring>

#include "boruta_config.h"
#include "core/ModuleManager.h"
#include "hal/Hal.h"
#include "ui/Theme.h"
#include "ui/Ui.h"

namespace boruta {

namespace {

// Ring surowych ramek (callback promiscuous -> drain w pętli głównej). Bez PSRAM:
// snaplen 400 B (mieści mgmt+IE, pełny EAPOL, nagłówki DATA; większe DATA ucinane —
// payload i tak zaszyfrowany). portMUX chroni wspólny stan.
portMUX_TYPE g_mux = portMUX_INITIALIZER_UNLOCKED;
constexpr int kRing = 40;
constexpr int kSnap = 400;
struct Frm { uint16_t len; uint16_t orig; uint8_t data[kSnap]; };
Frm g_ring[kRing];
volatile int g_head = 0, g_tail = 0;
volatile uint32_t g_drop = 0;
volatile bool g_run = false;

void promiscCb(void* buf, wifi_promiscuous_pkt_type_t type) {
  (void)type;
  if (!g_run) return;
  auto* pk = (wifi_promiscuous_pkt_t*)buf;
  int len = pk->rx_ctrl.sig_len;
  if (len <= 0) return;
  int cp = len > kSnap ? kSnap : len;
  portENTER_CRITICAL(&g_mux);
  int nxt = (g_head + 1) % kRing;
  if (nxt == g_tail) {
    ++g_drop;                                  // ring pełny -> gubimy (uczciwy licznik)
  } else {
    g_ring[g_head].len = (uint16_t)cp;
    g_ring[g_head].orig = (uint16_t)len;
    memcpy(g_ring[g_head].data, pk->payload, cp);
    g_head = nxt;
  }
  portEXIT_CRITICAL(&g_mux);
}

// Nagłówek globalny PCAP (little-endian, linktype 105 = IEEE802.11, snaplen=kSnap).
void pcapGlobalHeader(File& f) {
  uint8_t h[24] = {
    0xD4, 0xC3, 0xB2, 0xA1,   // magic 0xA1B2C3D4
    0x02, 0x00, 0x04, 0x00,   // wersja 2.4
    0, 0, 0, 0,               // thiszone
    0, 0, 0, 0,               // sigfigs
    (uint8_t)(kSnap & 0xFF), (uint8_t)(kSnap >> 8), 0, 0,   // snaplen
    105, 0, 0, 0              // network = LINKTYPE_IEEE802_11
  };
  f.write(h, 24);
}

void pcapRecord(File& f, const uint8_t* d, int len, int orig, uint32_t ms) {
  uint32_t s = ms / 1000, us = (ms % 1000) * 1000;
  uint32_t il = (uint32_t)len, ol = (uint32_t)orig;
  uint8_t h[16];
  memcpy(h + 0, &s, 4); memcpy(h + 4, &us, 4);
  memcpy(h + 8, &il, 4); memcpy(h + 12, &ol, 4);
  f.write(h, 16);
  f.write(d, len);
}

File g_file;   // otwarty w czasie nagrywania

}  // namespace

void SnifferPcap::onEnter() {
  WiFi.mode(WIFI_MODE_STA);
  esp_wifi_start();
  portENTER_CRITICAL(&g_mux); g_head = g_tail = 0; g_drop = 0; portEXIT_CRITICAL(&g_mux);

  wifi_promiscuous_filter_t filt = {};
  filt.filter_mask = WIFI_PROMIS_FILTER_MASK_MGMT | WIFI_PROMIS_FILTER_MASK_DATA;  // bez CTRL (szum)
  esp_wifi_set_promiscuous_filter(&filt);
  esp_wifi_set_promiscuous_rx_cb(&promiscCb);
  esp_wifi_set_promiscuous(true);
  channel_ = 1; hop_ = true;
  esp_wifi_set_channel(channel_, WIFI_SECOND_CHAN_NONE);
  g_run = true;
  lastHop_ = lastDraw_ = millis();
}

void SnifferPcap::onExit() {
  g_run = false;
  esp_wifi_set_promiscuous(false);
  esp_wifi_set_promiscuous_rx_cb(nullptr);
  if (recording_) stopRec();
  WiFi.mode(WIFI_MODE_STA);     // czysty tryb dla następnego modułu
}

void SnifferPcap::startRec() {
  if (!Hal::instance().sdReady()) return;
  Hal::instance().ensureDir(BORUTA_ROOT "/pcap");
  path_ = String(BORUTA_ROOT) + "/pcap/sniff_" + String(millis()) + ".pcap";
  g_file = SD.open(path_, FILE_WRITE);
  if (!g_file && Hal::instance().sdRemount()) g_file = SD.open(path_, FILE_WRITE);
  if (!g_file) { path_ = ""; return; }
  pcapGlobalHeader(g_file);
  recording_ = true;
  bytes_ = 24;
  startMs_ = millis();
  nTotal_ = nMgmt_ = nData_ = nDeauth_ = nEapol_ = nPmkid_ = 0;   // licz od startu nagrania
  portENTER_CRITICAL(&g_mux); g_drop = 0; portEXIT_CRITICAL(&g_mux);
}

void SnifferPcap::stopRec() {
  recording_ = false;
  if (g_file) { g_file.flush(); g_file.close(); }
  Hal::instance().notifyLoot();
}

void SnifferPcap::drain() {
  for (;;) {
    Frm f;
    bool have = false;
    portENTER_CRITICAL(&g_mux);
    if (g_tail != g_head) { f = g_ring[g_tail]; g_tail = (g_tail + 1) % kRing; have = true; }
    portEXIT_CRITICAL(&g_mux);
    if (!have) break;

    // statystyki z JAWNYCH pól (bez deszyfrowania)
    ++nTotal_;
    uint8_t fc = f.data[0];
    uint8_t ftype = (fc >> 2) & 0x03, sub = (fc >> 4) & 0x0F;
    if (ftype == 0) {                                   // management
      ++nMgmt_;
      if (sub == 12 || sub == 10) ++nDeauth_;           // deauth / disassoc
    } else if (ftype == 2) {                            // data
      ++nData_;
      int hdr = 24; if (fc & 0x80) hdr += 2;            // QoS
      int dlen = (int)f.len - hdr;
      const uint8_t* d = f.data + hdr;
      if (dlen >= 8 && d[0] == 0xAA && d[1] == 0xAA && d[2] == 0x03 &&
          d[6] == 0x88 && d[7] == 0x8E) {               // LLC/SNAP + EtherType EAPOL
        ++nEapol_;
        const uint8_t* e = d + 8; int elen = dlen - 8;
        if (elen >= 4 + 99 && e[1] == 3) {              // EAPOL-Key
          const uint8_t* key = e + 4; int keylen = elen - 4;
          uint16_t info = ((uint16_t)key[1] << 8) | key[2];
          bool ack = info & 0x0080, mic = info & 0x0100;
          if (ack && !mic) {                            // M1 -> szukaj PMKID KDE
            uint16_t kdLen = ((uint16_t)key[97] << 8) | key[98];
            const uint8_t* kd = key + 99;
            for (int i = 0; i + 22 <= (int)kdLen && i + 22 <= keylen - 99; ++i)
              if (kd[i] == 0xDD && kd[i+2] == 0x00 && kd[i+3] == 0x0F &&
                  kd[i+4] == 0xAC && kd[i+5] == 0x04) { ++nPmkid_; break; }
          }
        }
      }
    }

    if (recording_ && g_file) {                         // zapis rekordu PCAP
      pcapRecord(g_file, f.data, f.len, f.orig, millis());
      bytes_ += 16 + f.len;
    }
  }
}

void SnifferPcap::tick(uint32_t now) {
  if (hop_ && now - lastHop_ > 250) {                   // HOP po kanałach
    channel_ = (channel_ % 13) + 1;
    esp_wifi_set_channel(channel_, WIFI_SECOND_CHAN_NONE);
    lastHop_ = now;
  }
  drain();
  if (recording_ && g_file && now - lastDraw_ > 1000) g_file.flush();  // okresowy flush
  if (now - lastDraw_ > 500) { lastDraw_ = now; if (mgr_) mgr_->invalidate(); }
}

void SnifferPcap::handleKey(const InputEvent& ev) {
  switch (ev.key) {
    case Key::Back: if (mgr_) mgr_->pop(); return;
    case Key::Select: recording_ ? stopRec() : startRec(); break;   // REC start/stop
    // Kanał w LOCK: ';'=Up / '.'=Down (HAL mapuje je na Key::Up/Down, nie Char!).
    case Key::Up:   if (!hop_) { channel_ = (channel_ >= 13) ? 1 : channel_ + 1;
                                 esp_wifi_set_channel(channel_, WIFI_SECOND_CHAN_NONE); } break;
    case Key::Down: if (!hop_) { channel_ = (channel_ <= 1) ? 13 : channel_ - 1;
                                 esp_wifi_set_channel(channel_, WIFI_SECOND_CHAN_NONE); } break;
    case Key::Char:
      if (ev.ch == 'h') {                                // HOP <-> LOCK
        hop_ = !hop_;
        if (!hop_) esp_wifi_set_channel(channel_, WIFI_SECOND_CHAN_NONE);
      }
      break;
    default: break;
  }
  if (mgr_) mgr_->invalidate();
}

void SnifferPcap::draw(M5GFX& g) {
  auto& hal = Hal::instance();
  ui::drawStatusBar(g, title(), hal.sdReady(), hal.batteryLevel(), hal.isCharging());

  const int top = theme::STATUS_H + 2;
  g.setTextSize(1); g.setTextDatum(top_left);
  ui::clearOnChange(g, (recording_ ? 1 : 0) | (hop_ ? 2 : 0), lastSig_);  // czyść przy zmianie stanu
  int y = top;

  // status + tryb/kanał
  char mode[16];
  if (hop_) snprintf(mode, sizeof(mode), "HOP %d", channel_);
  else      snprintf(mode, sizeof(mode), "LOCK ch%d", channel_);
  // Padding: kanał zmienia się bez zmiany sygnatury clearOnChange, więc krótszy string
  // (np. "LOCK ch1") musi sam skasować ogon dłuższego ("LOCK ch13" -> zostawało "3").
  String m = mode; while (m.length() < 11) m += ' ';
  ui::drawStatusWord(g, y, recording_ ? "REC" : "podglad", recording_ ? theme::DANGER : theme::DIM, 10);
  g.setTextColor(theme::ACCENT, theme::BG); g.drawString(m, 70, y); y += 14;

  uint32_t drop; portENTER_CRITICAL(&g_mux); drop = g_drop; portEXIT_CRITICAL(&g_mux);
  ui::drawField(g, y, "Pakiety", String(nTotal_), theme::FG, 70, 10); y += 11;
  ui::drawField(g, y, "Mgmt/Data", String(nMgmt_) + "/" + String(nData_), theme::FG, 70, 14); y += 11;
  ui::drawField(g, y, "Deauth", String(nDeauth_), nDeauth_ ? theme::WARN : theme::DIM, 70, 8); y += 11;
  ui::drawField(g, y, "Handshake", String(nEapol_) + "  PMKID " + String(nPmkid_),
                nEapol_ ? theme::OK : theme::DIM, 70, 14); y += 11;
  ui::drawField(g, y, "Zgubione", String(drop), drop ? theme::WARN : theme::DIM, 70, 8); y += 11;
  if (recording_) {
    uint32_t sec = (millis() - startMs_) / 1000;
    char tail[40];
    snprintf(tail, sizeof(tail), "%uKB  %02u:%02u", (unsigned)(bytes_ / 1024),
             (unsigned)(sec / 60), (unsigned)(sec % 60));
    ui::drawField(g, y, "Zapis", String(tail), theme::OK, 70, 14); y += 11;
  }

  ui::drawKeyHints2(g, recording_ ? "[`]Wstecz|[OK]Stop" : "[`]Wstecz|[OK]Rec",
                    hop_ ? "[H]op/Lock" : "[H]op/Lock|[;/.]Kanal");
}

}  // namespace boruta
