#include "modules/wifi/PromiscScanner.h"

#include <WiFi.h>
#include <esp_wifi.h>
#include <cstring>

#include "core/TargetStore.h"

namespace boruta {

namespace {

struct StaObs  { uint8_t client[6]; uint8_t bssid[6]; int8_t rssi; };
struct BconObs { uint8_t bssid[6]; Tri wps; Tri pmf; Tri wpsLocked; };
struct PrbObs  { uint8_t client[6]; char ssid[33]; uint8_t len; };
struct DclObs  { uint8_t bssid[6]; char ssid[33]; };   // de-cloak: BSSID -> odkryty SSID

constexpr int kRing = 128;
portMUX_TYPE g_mux = portMUX_INITIALIZER_UNLOCKED;   // chroni tylko bufory o stałym rozmiarze (bez alokacji)

StaObs  g_sta[kRing];  volatile int g_staHead = 0, g_staTail = 0;
BconObs g_bcn[kRing];  volatile int g_bcnHead = 0, g_bcnTail = 0;
PrbObs  g_prb[kRing];  volatile int g_prbHead = 0, g_prbTail = 0;
DclObs  g_dcl[kRing];  volatile int g_dclHead = 0, g_dclTail = 0;

uint8_t g_targetBssid[6] = {0};
bool    g_targetMode = false;

inline bool isMulticast(const uint8_t* a) { return (a[0] & 0x01) != 0; }
inline bool isZero(const uint8_t* a) {
  for (int i = 0; i < 6; ++i) if (a[i]) return false;
  return true;
}

void pushSta(const uint8_t* client, const uint8_t* bssid, int8_t rssi) {
  int next = (g_staHead + 1) % kRing;
  if (next == g_staTail) return;
  memcpy(g_sta[g_staHead].client, client, 6);
  memcpy(g_sta[g_staHead].bssid, bssid, 6);
  g_sta[g_staHead].rssi = rssi;
  g_staHead = next;
}

void pushBcn(const uint8_t* bssid, Tri wps, Tri pmf, Tri wpsLocked) {
  int next = (g_bcnHead + 1) % kRing;
  if (next == g_bcnTail) return;
  memcpy(g_bcn[g_bcnHead].bssid, bssid, 6);
  g_bcn[g_bcnHead].wps = wps;
  g_bcn[g_bcnHead].pmf = pmf;
  g_bcn[g_bcnHead].wpsLocked = wpsLocked;
  g_bcnHead = next;
}

void parseBeacon(const uint8_t* p, int len) {
  if (len < 36) return;
  const uint8_t* bssid = p + 16;        // addr3
  Tri wps = Tri::No, pmf = Tri::No, wpsLocked = Tri::Unknown;
  int i = 36;
  while (i + 2 <= len) {
    uint8_t id = p[i], tlen = p[i + 1];
    const uint8_t* d = p + i + 2;
    if (i + 2 + tlen > len) break;
    if (id == 0x30 && tlen >= 2) {       // RSN
      int o = 2;
      if (o + 4 <= tlen) o += 4;
      if (o + 2 <= tlen) { int pw = d[o] | (d[o + 1] << 8); o += 2 + 4 * pw; }
      if (o + 2 <= tlen) { int ak = d[o] | (d[o + 1] << 8); o += 2 + 4 * ak; }
      if (o + 2 <= tlen) { pmf = (d[o] & 0x80) ? Tri::Yes : Tri::No; }  // MFPC
    } else if (id == 0xDD && tlen >= 4) {
      if (d[0] == 0x00 && d[1] == 0x50 && d[2] == 0xF2 && d[3] == 0x04) {
        wps = Tri::Yes;
        wpsLocked = Tri::No;                 // domyślnie odblokowany
        // Atrybuty WPS (type 2B BE, len 2B BE, value) od d+4; szukamy 0x1057.
        int j = 4;
        while (j + 4 <= tlen) {
          uint16_t at = (d[j] << 8) | d[j + 1];
          uint16_t al = (d[j + 2] << 8) | d[j + 3];
          if (j + 4 + al > tlen) break;
          if (at == 0x1057 && al >= 1) wpsLocked = d[j + 4] ? Tri::Yes : Tri::No;  // AP Setup Locked
          j += 4 + al;
        }
      }
    }
    i += 2 + tlen;
  }
  pushBcn(bssid, wps, pmf, wpsLocked);
}

void pushPrb(const uint8_t* client, const uint8_t* ssid, uint8_t slen) {
  int next = (g_prbHead + 1) % kRing;
  if (next == g_prbTail) return;
  memcpy(g_prb[g_prbHead].client, client, 6);
  if (slen > 32) slen = 32;
  memcpy(g_prb[g_prbHead].ssid, ssid, slen);
  g_prb[g_prbHead].ssid[slen] = 0;
  g_prb[g_prbHead].len = slen;
  g_prbHead = next;
}

// Probe request: klient rozgłasza SSID, którego szuka (element jego PNL).
void parseProbeReq(const uint8_t* p, int len) {
  if (len < 26) return;
  const uint8_t* client = p + 10;        // addr2 = nadawca (klient)
  if (isMulticast(client) || isZero(client)) return;
  // SSID IE tuż za nagłówkiem (24 B): id(0)=SSID, len, dane
  uint8_t id = p[24], slen = p[25];
  if (id != 0 || slen == 0 || slen > 32) return;  // pomijamy wildcard (broadcast)
  if (26 + slen > len) return;
  pushPrb(client, p + 26, slen);
}

void pushDcl(const uint8_t* bssid, const char* ssid) {
  int next = (g_dclHead + 1) % kRing;
  if (next == g_dclTail) return;
  memcpy(g_dcl[g_dclHead].bssid, bssid, 6);
  strncpy(g_dcl[g_dclHead].ssid, ssid, 32);
  g_dcl[g_dclHead].ssid[32] = 0;
  g_dclHead = next;
}

// Wyciągnij SSID (IE id 0) zaczynając od `off`; zwraca true gdy niepuste.
bool extractSsid(const uint8_t* p, int len, int off, char* out) {
  while (off + 2 <= len) {
    uint8_t id = p[off], l = p[off + 1];
    if (off + 2 + l > len) break;
    if (id == 0) {
      if (l == 0 || l > 32) return false;      // puste = nadal ukryta
      memcpy(out, p + off + 2, l); out[l] = 0;
      return true;
    }
    off += 2 + l;
  }
  return false;
}

// De-cloak: Probe Response (IE od 36) i Association Request (IE od 28) niosą SSID.
void parseProbeResp(const uint8_t* p, int len) {
  if (len < 38) return;
  char ssid[33];
  if (extractSsid(p, len, 36, ssid)) pushDcl(p + 16, ssid);   // addr3 = BSSID
}
void parseAssocReq(const uint8_t* p, int len) {
  if (len < 30) return;
  char ssid[33];
  if (extractSsid(p, len, 28, ssid)) pushDcl(p + 16, ssid);   // addr3 = BSSID
}

void parseData(const uint8_t* p, int len, int8_t rssi) {
  if (len < 24) return;
  uint8_t b1 = p[1];
  bool toDS = b1 & 0x01, fromDS = b1 & 0x02;
  const uint8_t* a1 = p + 4;
  const uint8_t* a2 = p + 10;
  const uint8_t *client = nullptr, *bssid = nullptr;
  if (toDS && !fromDS)      { bssid = a1; client = a2; }
  else if (!toDS && fromDS) { bssid = a2; client = a1; }
  else return;
  if (isMulticast(client) || isZero(client) || isMulticast(bssid)) return;
  if (g_targetMode && memcmp(bssid, g_targetBssid, 6) != 0) return;
  pushSta(client, bssid, rssi);
}

void promiscCb(void* buf, wifi_promiscuous_pkt_type_t type) {
  auto* ppkt = (wifi_promiscuous_pkt_t*)buf;
  const uint8_t* p = ppkt->payload;
  int len = ppkt->rx_ctrl.sig_len;
  int8_t rssi = ppkt->rx_ctrl.rssi;
  if (len < 4) return;
  uint8_t subtype = (p[0] >> 4) & 0x0F;
  uint8_t ftype = (p[0] >> 2) & 0x03;

  portENTER_CRITICAL(&g_mux);
  if (type == WIFI_PKT_MGMT && ftype == 0 && subtype == 8) parseBeacon(p, len);
  else if (type == WIFI_PKT_MGMT && ftype == 0 && subtype == 4) parseProbeReq(p, len);
  else if (type == WIFI_PKT_MGMT && ftype == 0 && subtype == 5) parseProbeResp(p, len);  // de-cloak
  else if (type == WIFI_PKT_MGMT && ftype == 0 && subtype == 0) parseAssocReq(p, len);   // de-cloak
  else if (type == WIFI_PKT_DATA) parseData(p, len, rssi);
  portEXIT_CRITICAL(&g_mux);
}

}  // namespace

void PromiscScanner::begin(Mode mode, const uint8_t* bssid, int channel) {
  mode_ = mode;
  if (mode == Mode::Target && bssid) {
    memcpy(g_targetBssid, bssid, 6);
    g_targetMode = true;
    channel_ = channel > 0 ? channel : 1;
  } else {
    g_targetMode = false;
    channel_ = 1;
  }
  // opróżnij bufory
  portENTER_CRITICAL(&g_mux);
  g_staHead = 0; g_staTail = 0;
  g_bcnHead = 0; g_bcnTail = 0;
  g_prbHead = 0; g_prbTail = 0;
  g_dclHead = 0; g_dclTail = 0;
  portEXIT_CRITICAL(&g_mux);

  wifi_promiscuous_filter_t filt = {};
  filt.filter_mask = WIFI_PROMIS_FILTER_MASK_MGMT | WIFI_PROMIS_FILTER_MASK_DATA;
  esp_wifi_set_promiscuous_filter(&filt);
  esp_wifi_set_promiscuous_rx_cb(&promiscCb);
  esp_wifi_set_promiscuous(true);
  esp_wifi_set_channel(channel_, WIFI_SECOND_CHAN_NONE);
  lastHop_ = millis();
  active_ = true;
}

void PromiscScanner::stop() {
  if (!active_) return;
  esp_wifi_set_promiscuous(false);
  esp_wifi_set_promiscuous_rx_cb(nullptr);
  active_ = false;
}

void PromiscScanner::hopIfDue(uint32_t now) {
  if (!active_ || mode_ != Mode::Survey) return;
  if (now - lastHop_ > 280) {
    channel_ = (channel_ % 13) + 1;
    esp_wifi_set_channel(channel_, WIFI_SECOND_CHAN_NONE);
    lastHop_ = now;
  }
}

void PromiscScanner::drain() {
  auto& store = TargetStore::instance();
  // Kopiujemy po jednej obserwacji pod blokadą (POD, bez alokacji), a operacje
  // na TargetStore (std::vector/String) wykonujemy JUŻ POZA sekcją krytyczną.
  for (;;) {
    StaObs o; bool have = false;
    portENTER_CRITICAL(&g_mux);
    if (g_staTail != g_staHead) { o = g_sta[g_staTail]; g_staTail = (g_staTail + 1) % kRing; have = true; }
    portEXIT_CRITICAL(&g_mux);
    if (!have) break;
    store.upsertStation(o.client, o.bssid, o.rssi);
  }
  for (;;) {
    BconObs o; bool have = false;
    portENTER_CRITICAL(&g_mux);
    if (g_bcnTail != g_bcnHead) { o = g_bcn[g_bcnTail]; g_bcnTail = (g_bcnTail + 1) % kRing; have = true; }
    portEXIT_CRITICAL(&g_mux);
    if (!have) break;
    store.setApFlags(o.bssid, o.wps, o.pmf, o.wpsLocked);
  }
  for (;;) {
    PrbObs o; bool have = false;
    portENTER_CRITICAL(&g_mux);
    if (g_prbTail != g_prbHead) { o = g_prb[g_prbTail]; g_prbTail = (g_prbTail + 1) % kRing; have = true; }
    portEXIT_CRITICAL(&g_mux);
    if (!have) break;
    store.addProbe(o.client, String(o.ssid));
  }
  for (;;) {
    DclObs o; bool have = false;
    portENTER_CRITICAL(&g_mux);
    if (g_dclTail != g_dclHead) { o = g_dcl[g_dclTail]; g_dclTail = (g_dclTail + 1) % kRing; have = true; }
    portEXIT_CRITICAL(&g_mux);
    if (!have) break;
    store.setApSsid(o.bssid, String(o.ssid));   // de-cloak: uzupełnij nazwę ukrytej sieci
  }
}

}  // namespace boruta
