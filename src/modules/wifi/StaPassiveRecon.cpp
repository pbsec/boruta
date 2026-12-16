#include "modules/wifi/StaPassiveRecon.h"

#include <SD.h>
#include <WiFi.h>

#include "boruta_config.h"
#include "hal/Hal.h"
#include "ui/Theme.h"
#include "ui/Ui.h"
#include "core/i18n.h"

namespace boruta {

// Wyłuskaj port usługi z URL-a SSDP LOCATION (np. http://192.168.1.10:8080/desc.xml).
// Brak jawnego portu -> domyślny wg schematu (http=80, https=443). 0 = nie udało się.
static int ssdpPort(const String& url) {
  int defPort = 80, hostStart = 0;
  int sch = url.indexOf("://");
  if (sch >= 0) {
    String s = url.substring(0, sch); s.toLowerCase();
    if (s == "https") defPort = 443;
    hostStart = sch + 3;
  }
  int pathStart = url.indexOf('/', hostStart);
  if (pathStart < 0) pathStart = url.length();
  String hostport = url.substring(hostStart, pathStart);     // host[:port]
  int colon = hostport.lastIndexOf(':');
  if (colon >= 0) {
    int p = hostport.substring(colon + 1).toInt();
    if (p > 0 && p <= 65535) return p;
  }
  return defPort;
}

void StaPassiveRecon::onConnected() {
  hosts_.clear();
  packets_ = 0;
  logPath_ = String(BORUTA_DIR_LOOT) + "/recon_passive_" + String(millis()) + ".txt";
  if (Hal::instance().sdReady()) {
    Hal::instance().ensureDir(BORUTA_DIR_LOOT);
    File f = SD.open(logPath_, FILE_WRITE);
    if (!f && Hal::instance().sdRemount()) f = SD.open(logPath_, FILE_WRITE);
    if (f) { f.println(String("# passive recon ") + ssid_ + " ip=" + WiFi.localIP().toString()); f.close(); }
  }
  // Nasłuch rozgłoszeń (bez wysyłania).
  mdns_.beginMulticast(IPAddress(224, 0, 0, 251), 5353);
  ssdp_.beginMulticast(IPAddress(239, 255, 255, 250), 1900);
  llmnr_.beginMulticast(IPAddress(224, 0, 0, 252), 5355);
  nbns_.begin(137);
}

void StaPassiveRecon::onDisconnected() {
  mdns_.stop(); ssdp_.stop(); llmnr_.stop(); nbns_.stop();
}

void StaPassiveRecon::observe(const String& ip, const String& proto, const String& token) {
  ++packets_;
  // dopisz do logu (pełny ślad)
  if (Hal::instance().sdReady() && logPath_.length()) {
    File f = SD.open(logPath_, FILE_APPEND);
    if (!f && Hal::instance().sdRemount()) f = SD.open(logPath_, FILE_APPEND);
    if (f) { f.println(ip + " - " + proto + (token.length() ? " - " + token : "")); f.close(); }
  }
  // unikalne hosty na ekran
  for (auto& h : hosts_) {
    if (h.ip == ip) {
      if (token.length() && h.info.indexOf(token) < 0 && h.info.length() < 40) {
        if (h.info.length()) h.info += ",";
        h.info += token;
      }
      return;
    }
  }
  if (hosts_.size() < 64) {
    String info = proto;
    if (token.length()) info += ":" + token;
    hosts_.push_back({ip, info});
  }
}

void StaPassiveRecon::pumpSock(WiFiUDP& u, const char* proto) {
  // Drenuj WSZYSTKIE pakiety czekające w kolejce gniazda (nie jeden na tick) —
  // inaczej przy krótkim bursie rozgłoszeń kolejka się przepełnia i gubimy ślady.
  for (int guard = 0; guard < 16; ++guard) {
    if (!pumpOne(u, proto)) break;
  }
}

bool StaPassiveRecon::pumpOne(WiFiUDP& u, const char* proto) {
  int sz = u.parsePacket();
  if (sz <= 0) return false;
  uint8_t buf[512];
  int n = u.read(buf, sizeof(buf) - 1);
  if (n < 0) n = 0;
  buf[n] = 0;
  String ip = u.remoteIP().toString();
  String token;

  if (strcmp(proto, "SSDP") == 0) {
    // LOCATION -> port usługi (UPnP opisuje się pod http://IP:port/...). Dodatkowo
    // z ST/NT/SERVER bierzemy krótki typ usługi jako kontekst. Wynik (port [+ typ])
    // trafia przez observe() do /loot/recon_passive_<ms>.txt.
    String s((const char*)buf);
    int li = s.indexOf("LOCATION:"); if (li < 0) li = s.indexOf("Location:");
    if (li >= 0) {
      int e = s.indexOf('\r', li); if (e < 0) e = s.indexOf('\n', li); if (e < 0) e = s.length();
      String url = s.substring(li + 9, e); url.trim();
      int port = ssdpPort(url);
      if (port > 0) token = "port " + String(port);
    }
    // typ usługi/urządzenia z ST: / NT: (urn:...:device:MediaServer:1 -> "MediaServer")
    int ti = s.indexOf("urn:");
    if (ti >= 0) {
      int devp = s.indexOf(":device:", ti);
      int svcp = s.indexOf(":service:", ti);
      int base = devp >= 0 ? devp + 8 : (svcp >= 0 ? svcp + 9 : -1);
      if (base >= 0) {
        int col = s.indexOf(':', base);
        int end = (col >= 0) ? col : s.indexOf('\r', base);
        if (end < 0) end = base;
        String type = s.substring(base, end); type.trim();
        if (type.length() && type.length() < 20) {
          if (token.length()) token += " "; token += type;
        }
      }
    }
    if (token.length() > 32) token = token.substring(0, 32);
  } else {
    // mDNS/LLMNR/NBNS: poszukaj czytelnego fragmentu nazwy (heurystyka).
    String run;
    for (int i = 0; i < n; ++i) {
      char c = (char)buf[i];
      if (c >= 32 && c <= 126 && c != '\t') run += c;
      else { if (run.length() >= 4 && (run.indexOf('.') >= 0 || run.indexOf('-') >= 0)) { token = run; break; } run = ""; }
    }
    if (token.length() > 24) token = token.substring(0, 24);
  }
  observe(ip, proto, token);
  return true;
}

void StaPassiveRecon::runningTick(uint32_t) {
  pumpSock(mdns_, "mDNS");
  pumpSock(ssdp_, "SSDP");
  pumpSock(llmnr_, "LLMNR");
  pumpSock(nbns_, "NBNS");
}

void StaPassiveRecon::drawRunning(M5GFX& g) {
  const int top = theme::STATUS_H + 2;
  g.setTextSize(1); g.setTextDatum(top_left);
  // Anty-migotanie: StaModule czyści obszar tylko przy zmianie stanu, więc tu
  // rysujemy w miejscu — każdą wartość/wiersz dopychamy spacjami (kasuje stare).
  auto padS = [](String s, int n) { while ((int)s.length() < n) s += ' '; return s; };
  int y = top;
  g.setTextColor(theme::DIM, theme::BG); g.drawString(tr("Hosty"), 6, y);
  g.setTextColor(theme::OK, theme::BG); g.drawString(padS(String((int)hosts_.size()), 5), 56, y);
  g.setTextColor(theme::DIM, theme::BG); g.drawString(tr("Pakiety"), 96, y);
  g.setTextColor(theme::FG, theme::BG); g.drawString(padS(String((int)packets_), 6), 150, y);
  y += 14;

  // ostatnie hosty (do wysokości ekranu)
  int maxRows = (BORUTA_SCREEN_H - theme::FOOTER_H - y) / 11;
  int startIdx = (int)hosts_.size() - maxRows; if (startIdx < 0) startIdx = 0;
  for (int i = startIdx; i < (int)hosts_.size(); ++i) {
    g.setTextColor(theme::ACCENT, theme::BG); g.drawString(padS(hosts_[i].ip, 14), 6, y);
    g.setTextColor(theme::DIM, theme::BG);
    String info = hosts_[i].info; if (info.length() > 22) info = info.substring(0, 22);
    g.drawString(padS(info, 24), 92, y);
    y += 11;
  }
  ui::drawKeyHints(g, "[`]Wstecz (stop)  -> /loot");
}

}  // namespace boruta
