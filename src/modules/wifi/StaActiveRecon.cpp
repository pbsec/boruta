#include "modules/wifi/StaActiveRecon.h"

#include <SD.h>
#include <WiFi.h>
#include <cstring>

#include "lwip/etharp.h"
#include "lwip/netif.h"
#include "lwip/tcpip.h"

#include "boruta_config.h"
#include "hal/Hal.h"
#include "ui/Theme.h"
#include "ui/Ui.h"
#include "util/Oui.h"
#include "core/i18n.h"

namespace boruta {

// Lista portów skanowana TYLKO na żywych hostach (po ARP) — więc może być szczodra.
static const uint16_t kPorts[] = {80, 443, 8080, 22, 445, 3389, 53, 23};
static const int kNPorts = (int)(sizeof(kPorts) / sizeof(kPorts[0]));
static const int kTimeoutMs = 90;            // LAN RTT <10 ms; 90 ms = zapas

static const int kArpWindow = 8;             // ile ARP-requestów na tick (< ARP_TABLE_SIZE)
static const int kArpDelayMs = 30;           // okno na nadejście odpowiedzi
static const int kArpSettleMs = 500;         // dozbieranie odpowiedzi po rozesłaniu całości

// Krótka etykieta usługi po numerze portu (fingerprint bazowy).
static const char* svcName(uint16_t p) {
  switch (p) {
    case 80: case 8080: return "HTTP";
    case 443: return "HTTPS";
    case 22:  return "SSH";
    case 445: return "SMB";
    case 23:  return "Telnet";
    case 3389:return "RDP";
    case 53:  return "DNS";
    default:  return "";
  }
}

// Banner-grab: dla HTTP wysyła HEAD i szuka "Server:", dla usług bannerujących na
// connect (SSH/Telnet) czyta pierwszą linię. Krótkie okno (~250 ms) — tylko porty otwarte.
static String grabBanner(WiFiClient& c, uint16_t port) {
  bool http = (port == 80 || port == 8080);
  if (http) c.print("HEAD / HTTP/1.0\r\n\r\n");
  char buf[256]; int n = 0;
  uint32_t t0 = millis();
  while (millis() - t0 < 250 && n < (int)sizeof(buf) - 1) {
    while (c.available() && n < (int)sizeof(buf) - 1) buf[n++] = (char)c.read();
    if (!c.connected() && !c.available()) break;
    delay(5);
  }
  buf[n] = 0;
  String s(buf);
  if (http) {
    int si = s.indexOf("Server:");
    if (si < 0) si = s.indexOf("server:");
    if (si >= 0) {
      int e = s.indexOf('\r', si); if (e < 0) e = s.indexOf('\n', si); if (e < 0) e = s.length();
      s = s.substring(si + 7, e); s.trim();
    } else s = "";
  } else {
    int e = s.indexOf('\r'); if (e < 0) e = s.indexOf('\n'); if (e >= 0) s = s.substring(0, e);
    s.trim();
  }
  String out; for (size_t i = 0; i < s.length() && out.length() < 32; ++i) {
    char ch = s[i]; out += (ch >= 32 && ch < 127) ? ch : '.';
  }
  return out;
}

// --- mDNS / DNS-SD (faza Mdns) ----------------------------------------------
static inline uint16_t be16(const uint8_t* p) { return (uint16_t)((p[0] << 8) | p[1]); }

// Czytnik nazwy DNS z obsługą kompresji. Zwraca offset PO nazwie w strumieniu
// liniowym (po pierwszym skoku), -1 przy błędzie. Twarde limity = anty-pętla, bez
// odczytu poza buforem (pakiet z sieci jest niezaufany).
static int dnsName(const uint8_t* b, int len, int p, String& name) {
  name = ""; int ret = -1, jumps = 0, guard = 0;
  while (p >= 0 && p < len && guard++ < 128) {
    uint8_t c = b[p];
    if ((c & 0xC0) == 0xC0) {                       // wskaźnik kompresji
      if (p + 1 >= len) break;
      int ptr = ((c & 0x3F) << 8) | b[p + 1];
      if (ret < 0) ret = p + 2;
      if (++jumps > 8) break;
      p = ptr; continue;
    }
    if (c == 0) { if (ret < 0) ret = p + 1; break; }
    int lbl = c; p++;
    if (lbl > 63 || p + lbl > len) break;
    if (name.length()) name += ".";
    for (int i = 0; i < lbl && name.length() < 80; ++i) {
      char ch = (char)b[p + i]; name += (ch >= 32 && ch < 127) ? ch : '.';
    }
    p += lbl;
  }
  return ret;
}

void StaActiveRecon::addSvc(const String& name, int port) {
  if (!name.length()) return;
  String nm = name; if (nm.length() > 40) nm = nm.substring(0, 40);
  for (auto& s : svcs_) {
    if (s.name == nm) { if (s.port < 0 && port >= 0) s.port = port; return; }   // uzupełnij port
  }
  if (svcs_.size() >= 48) return;
  svcs_.push_back({nm, port});
  if (Hal::instance().sdReady() && logPath_.length()) {
    File f = SD.open(logPath_, FILE_APPEND);
    if (!f && Hal::instance().sdRemount()) f = SD.open(logPath_, FILE_APPEND);
    if (f) { f.println(String("mDNS ") + nm + (port >= 0 ? ":" + String(port) : "")); f.close(); }
  }
}

void StaActiveRecon::mdnsStart() {
  mdns_.beginMulticast(IPAddress(224, 0, 0, 251), 5353);
  mdnsOpen_ = true;
  mdnsStart_ = millis();
  // Zapytania PTR: meta DNS-SD + popularne typy usług (prowokujemy odpowiedzi).
  static const char* kQ[] = {
    "_services._dns-sd._udp.local", "_http._tcp.local", "_ssh._tcp.local",
    "_printer._tcp.local", "_ipp._tcp.local", "_workstation._tcp.local",
    "_smb._tcp.local", "_googlecast._tcp.local", "_raop._tcp.local", "_rfb._tcp.local"};
  for (auto* q : kQ) {
    uint8_t o[96]; int p = 12;
    memset(o, 0, 12); o[5] = 1;                     // QDCOUNT=1
    const char* s = q;
    while (*s && p < 88) {
      const char* dot = strchr(s, '.');
      int lbl = dot ? (int)(dot - s) : (int)strlen(s);
      if (lbl > 63) lbl = 63;
      if (p + 1 + lbl > 88) break;
      o[p++] = (uint8_t)lbl; memcpy(o + p, s, lbl); p += lbl;
      s += lbl; if (*s == '.') s++;
    }
    o[p++] = 0; o[p++] = 0; o[p++] = 12; o[p++] = 0; o[p++] = 0x01;   // QTYPE=PTR QCLASS=IN
    mdns_.beginPacket(IPAddress(224, 0, 0, 251), 5353);
    mdns_.write(o, p); mdns_.endPacket();
  }
}

void StaActiveRecon::mdnsPump() {
  for (int guard = 0; guard < 8; ++guard) {         // zdejmij do 8 pakietów na tick
    int sz = mdns_.parsePacket();
    if (sz <= 12) break;
    uint8_t buf[600];
    int n = mdns_.read(buf, sizeof(buf));
    if (n < 12) break;
    int qd = be16(buf + 4), an = be16(buf + 6), ns = be16(buf + 8), ar = be16(buf + 10);
    int total = an + ns + ar; if (total < 0) total = 0; if (total > 64) total = 64;
    int p = 12;
    String nm;
    for (int i = 0; i < qd && p >= 0 && p < n; ++i) { p = dnsName(buf, n, p, nm); if (p < 0) break; p += 4; }
    for (int i = 0; i < total && p >= 0 && p + 10 <= n; ++i) {
      String owner; p = dnsName(buf, n, p, owner); if (p < 0 || p + 10 > n) break;
      int type = be16(buf + p); int rdlen = be16(buf + p + 8); p += 10;
      if (rdlen < 0 || p + rdlen > n) break;
      if (type == 33 && rdlen >= 6) addSvc(owner, be16(buf + p + 4));   // SRV -> port
      else if (type == 12) { String inst; dnsName(buf, n, p, inst); addSvc(inst, -1); }  // PTR
      p += rdlen;
    }
  }
}

void StaActiveRecon::onConnected() {
  IPAddress ip = WiFi.localIP();
  net_[0] = ip[0]; net_[1] = ip[1]; net_[2] = ip[2];   // /24: trzy oktety sieci
  self_ = ip[3];
  phase_ = Phase::Arp;
  arpCur_ = 1;
  arpSettle_ = 0;
  tcpIdx_ = 0;
  done_ = false;
  found_ = 0;
  hosts_.clear();
  svcs_.clear();
  mdnsOpen_ = false;
  lastPhase_ = -1;
  scroll_ = 0;
  lastIp_ = "";
  logPath_ = String(BORUTA_DIR_LOOT) + "/recon_active_" + String(millis()) + ".txt";
  if (Hal::instance().sdReady()) {
    Hal::instance().ensureDir(BORUTA_DIR_LOOT);
    File f = SD.open(logPath_, FILE_WRITE);
    if (!f && Hal::instance().sdRemount()) f = SD.open(logPath_, FILE_WRITE);
    if (f) {
      f.println(String("# active recon ") + ssid_ + " net=" +
                String(net_[0]) + "." + net_[1] + "." + net_[2] + ".0/24  (ARP+TCP+mDNS)");
      f.close();
    }
  }
}

void StaActiveRecon::addHost(uint8_t octet, const uint8_t* mac) {
  if (octet == 0 || octet == 255 || octet == self_) return;
  for (auto& h : hosts_) if (h.octet == octet) return;      // dedup
  if (hosts_.size() >= 254) return;
  Host h;
  h.octet = octet;
  memcpy(h.mac, mac, 6);
  h.ip = String(net_[0]) + "." + net_[1] + "." + net_[2] + "." + octet;
  h.vendor = String(oui::lookup(mac));
  h.ports = "-";
  hosts_.push_back(h);
}

// Przejrzyj tablicę ARP lwip; dołóż nowe stabilne wpisy z naszej /24.
void StaActiveRecon::harvestArp() {
  for (int i = 0; i < ARP_TABLE_SIZE; ++i) {
    ip4_addr_t* ipa = nullptr; struct netif* nif = nullptr; struct eth_addr* eth = nullptr;
    LOCK_TCPIP_CORE();
    int st = etharp_get_entry((size_t)i, &ipa, &nif, &eth);
    UNLOCK_TCPIP_CORE();
    if (st != 1 || !ipa || !eth) continue;
    uint32_t a = ipa->addr;                        // network byte order: [o0][o1][o2][o3]
    uint8_t o0 = a & 0xFF, o1 = (a >> 8) & 0xFF, o2 = (a >> 16) & 0xFF, o3 = (a >> 24) & 0xFF;
    if (o0 != net_[0] || o1 != net_[1] || o2 != net_[2]) continue;   // tylko nasza /24
    addHost(o3, eth->addr);
  }
}

// Rozeslij okno ARP-requestów na kolejne oktety (nieblokująco), potem drobny delay.
void StaActiveRecon::sendArpWindow() {
  struct netif* nif = netif_default;
  for (int k = 0; k < kArpWindow && arpCur_ <= 254; ++k, ++arpCur_) {
    if (arpCur_ == self_) continue;
    ip4_addr_t t; IP4_ADDR(&t, net_[0], net_[1], net_[2], (uint8_t)arpCur_);
    lastIp_ = String(net_[0]) + "." + net_[1] + "." + net_[2] + "." + arpCur_;
    if (nif) { LOCK_TCPIP_CORE(); etharp_request(nif, &t); UNLOCK_TCPIP_CORE(); }
  }
  delay(kArpDelayMs);
}

// Skan portów jednego oktetu. true = znaleziono otwarty port. Wspólne dla fazy Tcp
// (hosty z ARP) i fazy TcpSweep (fallback).
bool StaActiveRecon::scanPorts(uint8_t octet, String& openPorts, String& svc, String& banner) {
  IPAddress target(net_[0], net_[1], net_[2], octet);
  for (int i = 0; i < kNPorts; ++i) {
    WiFiClient c;
    if (c.connect(target, kPorts[i], kTimeoutMs)) {
      if (openPorts.length()) openPorts += ",";
      openPorts += String(kPorts[i]);
      const char* sn = svcName(kPorts[i]);
      if (sn[0] && svc.indexOf(sn) < 0) { if (svc.length()) svc += "/"; svc += sn; }
      String b = grabBanner(c, kPorts[i]);
      if (b.length() && banner.length() < 32) { if (banner.length()) banner += " "; banner += b; }
    }
    c.stop();
  }
  return openPorts.length() > 0;
}

void StaActiveRecon::logHost(const String& ip, const uint8_t* mac, const String& openPorts,
                             const String& svc, const String& banner) {
  if (!Hal::instance().sdReady() || !logPath_.length()) return;
  File f = SD.open(logPath_, FILE_APPEND);
  if (!f && Hal::instance().sdRemount()) f = SD.open(logPath_, FILE_APPEND);
  if (!f) return;
  String macs = "??:??:??:??:??:??";
  if (mac) { char b[18]; snprintf(b, sizeof(b), "%02X:%02X:%02X:%02X:%02X:%02X",
             mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]); macs = b; }
  f.println(ip + " " + macs +
            (openPorts.length() ? " - " + openPorts + (svc.length() ? " [" + svc + "]" : "") +
                                   (banner.length() ? " " + banner : "")
                                 : " - brak otwartych portow"));
  f.close();
}

// Faza 2: host potwierdzony przez ARP — skanujemy porty (host zostaje na liście nawet
// bez otwartych portów, bo ARP potwierdził że żyje).
void StaActiveRecon::tcpScanHost(Host& h) {
  lastIp_ = h.ip;
  String openPorts, svc, banner;
  bool open = scanPorts(h.octet, openPorts, svc, banner);
  h.scanned = true;
  h.ports = open ? (svc.length() ? openPorts + " " + svc : openPorts) : "(brak portow)";
  if (open) ++found_;
  logHost(h.ip + " [" + h.vendor + "]", h.mac, openPorts, svc, banner);
}

// Fallback (ARP nic nie dał): skan 1 IP; zapisujemy TYLKO jeśli jest otwarty port
// (bez ARP nie potwierdzimy życia inaczej).
void StaActiveRecon::tcpSweepStep(uint8_t octet) {
  if (octet == self_) return;
  String ip = String(net_[0]) + "." + net_[1] + "." + net_[2] + "." + octet;
  lastIp_ = ip;
  String openPorts, svc, banner;
  if (!scanPorts(octet, openPorts, svc, banner)) return;
  ++found_;
  Host h; h.octet = octet; h.ip = ip; h.scanned = true;
  h.vendor = "?"; h.ports = svc.length() ? openPorts + " " + svc : openPorts;
  if (hosts_.size() < 254) hosts_.push_back(h);
  logHost(ip, nullptr, openPorts, svc, banner);
}

void StaActiveRecon::runningTick(uint32_t now) {
  if (phase_ == Phase::Arp) {
    if (arpCur_ <= 254) {
      sendArpWindow();
      harvestArp();
    } else {
      if (arpSettle_ == 0) arpSettle_ = now;
      harvestArp();                                 // dozbieranie spóźnionych odpowiedzi
      if (now - arpSettle_ > kArpSettleMs) {
        // ARP dał hosty -> skan ich portów; ARP pusty -> fallback pełny TCP-sweep /24.
        phase_ = hosts_.empty() ? Phase::TcpSweep : Phase::Tcp;
        tcpIdx_ = 0; sweepCur_ = 1;
      }
    }
    return;
  }
  if (phase_ == Phase::Tcp) {
    if (tcpIdx_ < (int)hosts_.size()) { tcpScanHost(hosts_[tcpIdx_]); ++tcpIdx_; }
    else { phase_ = Phase::Mdns; mdnsStart(); }
    return;
  }
  if (phase_ == Phase::TcpSweep) {
    if (sweepCur_ <= 254) { tcpSweepStep((uint8_t)sweepCur_); ++sweepCur_; }
    else { phase_ = Phase::Mdns; mdnsStart(); }
    return;
  }
  if (phase_ == Phase::Mdns) {
    mdnsPump();
    if (now - mdnsStart_ > 4000) {                  // okno nasłuchu DNS-SD
      if (mdnsOpen_) { mdns_.stop(); mdnsOpen_ = false; }
      phase_ = Phase::Done; done_ = true;
    }
    return;
  }
}

void StaActiveRecon::runningKey(const InputEvent& ev) {
  if (!done_) return;                      // podczas skanu lista auto-podąża za dnem
  if (ev.key == Key::Up)   { if (scroll_ > 0) scroll_--; }
  else if (ev.key == Key::Down) ++scroll_; // clamp w drawRunning wg długości listy
}

void StaActiveRecon::drawRunning(M5GFX& g) {
  const int top = theme::STATUS_H + 2;
  g.setTextSize(1); g.setTextDatum(top_left);
  auto padS = [](String s, int n) { while ((int)s.length() < n) s += ' '; return s; };
  // Anty-resztki: StaModule czyści tylko przy zmianie stanu (Running jest jeden na
  // wszystkie fazy), więc przy zmianie FAZY (hosty->usługi, inny układ kolumn) czyścimy
  // obszar sami — inaczej ogony starych wierszy zostają (np. "t-w)" w kolumnie portu).
  if ((int)phase_ != lastPhase_) {
    g.fillRect(0, top, BORUTA_SCREEN_W, BORUTA_SCREEN_H - top - theme::FOOTER_H, theme::BG);
    lastPhase_ = (int)phase_;
  }
  int y = top;

  ui::drawAuto(g, tr("Siec"), 6, y, theme::DIM);
  g.setTextColor(theme::ACCENT, theme::BG);
  g.drawString(String(net_[0]) + "." + net_[1] + "." + net_[2] + ".0/24", 56, y); y += 12;

  // pasek fazy (TCP* = fallback sweep gdy ARP nic nie dał; mDNS = enum usług)
  const char* ph = (phase_ == Phase::Arp) ? "ARP " :
                   (phase_ == Phase::Tcp) ? "TCP " :
                   (phase_ == Phase::TcpSweep) ? "TCP*" :
                   (phase_ == Phase::Mdns) ? "mDNS" : "Gotowe";
  g.setTextColor(theme::DIM, theme::BG); g.drawString(ph, 6, y);
  g.setTextColor(phase_ == Phase::Done ? theme::OK : theme::WARN, theme::BG);
  if (phase_ == Phase::Arp)
    g.drawString(padS(String(arpCur_ > 254 ? 254 : arpCur_) + "/254", 8), 56, y);
  else if (phase_ == Phase::Tcp)
    g.drawString(padS(String(tcpIdx_) + "/" + String((int)hosts_.size()), 8), 56, y);
  else if (phase_ == Phase::TcpSweep)
    g.drawString(padS(String(sweepCur_ > 254 ? 254 : sweepCur_) + "/254", 8), 56, y);
  else
    g.drawString(padS(" ", 8), 56, y);

  // W fazie mDNS / po niej pokazujemy USŁUGI; wcześniej HOSTY.
  bool showSvc = (phase_ == Phase::Mdns) || (phase_ == Phase::Done && !svcs_.empty());
  ui::drawAuto(g, showSvc ? tr("Uslugi") : tr("Hosty"), 120, y, theme::DIM);
  g.setTextColor(theme::OK, theme::BG);
  if (showSvc) g.drawString(padS(String((int)svcs_.size()), 7), 162, y);
  else         g.drawString(padS(String((int)hosts_.size()) + " /" + String(found_), 7), 162, y);
  y += 14;

  int maxRows = (BORUTA_SCREEN_H - theme::FOOTER_H - y) / 11; if (maxRows < 1) maxRows = 1;
  int N = showSvc ? (int)svcs_.size() : (int)hosts_.size();
  int maxStart = N - maxRows; if (maxStart < 0) maxStart = 0;
  // Podczas skanu lista auto-podąża za dnem; po skończeniu (done_) użytkownik przewija
  // [;/.] (patrz runningKey). Twarde clampy -> zawsze poprawny zakres.
  int startIdx;
  if (!done_) { startIdx = maxStart; scroll_ = maxStart; }
  else { if (scroll_ > maxStart) scroll_ = maxStart; if (scroll_ < 0) scroll_ = 0; startIdx = scroll_; }
  int endIdx = startIdx + maxRows; if (endIdx > N) endIdx = N;

  if (showSvc) {
    for (int i = startIdx; i < endIdx; ++i) {
      String nm = svcs_[i].name; if (nm.length() > 26) nm = nm.substring(0, 26);
      g.setTextColor(theme::ACCENT, theme::BG); g.drawString(padS(nm, 27), 6, y);
      g.setTextColor(theme::FG, theme::BG);
      String pr = svcs_[i].port >= 0 ? (":" + String(svcs_[i].port)) : String("-");
      g.drawString(padS(pr, 8), 172, y);     // pad -> kasuje ogon dłuższego portu przy scrollu
      y += 11;
    }
  } else {
    for (int i = startIdx; i < endIdx; ++i) {
      const Host& h = hosts_[i];
      g.setTextColor(theme::ACCENT, theme::BG); g.drawString(padS(h.ip, 15), 6, y);
      g.setTextColor(h.scanned ? theme::FG : theme::DIM, theme::BG);
      String info = h.scanned ? h.ports : h.vendor;
      if (info.length() > 20) info = info.substring(0, 20);
      g.drawString(padS(info, 22), 112, y);
      y += 11;
    }
  }

  // wskaźnik "więcej" gdy lista nie mieści się (po skanie)
  bool more = done_ && N > maxRows;
  ui::drawKeyHints(g, done_ ? (more ? "[`]Wstecz [;/.]Przew -> /loot" : "[`]Wstecz  -> /loot")
                            : "[`]Przerwij  -> /loot");
}

}  // namespace boruta
