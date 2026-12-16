#include "modules/ble/BleGatt.h"

#include <BLEDevice.h>
#include <SD.h>
#include <WiFi.h>

#include <cstdlib>
#include <vector>

#include "boruta_config.h"
#include "core/ModuleManager.h"
#include "hal/Hal.h"
#include "modules/ble/BleCore.h"
#include "ui/Theme.h"
#include "ui/Ui.h"
#include "core/i18n.h"

// VERIFY: łączenie BLE (connect/GATT) jest wrażliwe — typ adresu (public/random),
// urządzenia niełączalne, timeouty. Ten moduł jest izolowany: BLE żyje tylko tutaj.
// Zapis (write) jest EKSPERYMENTALNY i tylko do autoryzowanych testów.
namespace boruta {

namespace {

enum class State { Connecting, Done, Failed };
enum class WState { Idle, Running, Done };

// Węzeł listy: usługa albo charakterystyka (z UUID do ewentualnego zapisu).
struct Node {
  bool   isSvc = false;
  bool   writable = false;
  String text;      // gotowy do wyświetlenia
  String svc;       // UUID usługi (dla write)
  String chr;       // UUID charakterystyki (dla write)
  String notif;     // ostatnia wartość z notify/indicate (żywa) — "" dopóki brak
};

SemaphoreHandle_t g_lock = nullptr;
std::vector<Node> g_nodes;
String   g_summary;
String   g_dumpFile;   // basename zrzutu GATT -> /loot (do pokazania w UI)
volatile State g_state = State::Connecting;
volatile bool g_stop = false;
volatile bool g_taskDone = true;   // true = brak trwającego taska (ważne dla bleAbortGatt)

String   g_mac;
uint8_t  g_addrType = 0;

// Stan zapisu (osobny task)
volatile WState g_wstate = WState::Idle;
volatile bool g_wtaskDone = true;
bool     g_wok = false;
String   g_wmsg;
String   g_wSvc, g_wChr;
std::vector<uint8_t> g_wData;

const char* propFlags(BLERemoteCharacteristic* c) {
  static char buf[8];
  int i = 0;
  if (c->canRead())   buf[i++] = 'R';
  if (c->canWrite())  buf[i++] = 'W';
  if (c->canNotify()) buf[i++] = 'N';
  if (c->canIndicate()) buf[i++] = 'I';
  buf[i] = 0;
  return buf;
}

// Skróć pełny 128-bit UUID (36 zn.) do postaci mieszczącej się na ekranie wraz z
// flagami [RWN] i wartością. Pierwsze 8 hex to zwykle unikalna część vendorowa —
// wystarcza do identyfikacji/wyboru węzła. Krótkie (16-bit) UUID zostają bez zmian.
String shortUuid(const String& u) {
  if (u.length() <= 10) return u;
  return u.substring(0, 8) + "..";                     // 8 hex + '..'
}

int uuid16(BLEUUID u) {
  String s = String(u.toString().c_str()); s.toLowerCase();
  if (s.length() == 36 && s.startsWith("0000") &&
      s.endsWith("-0000-1000-8000-00805f9b34fb"))
    return (int)strtol(s.substring(4, 8).c_str(), nullptr, 16);
  return -1;
}

const char* serviceName(int id) {
  switch (id) {
    case 0x1800: return "Generic Access";
    case 0x1801: return "Generic Attribute";
    case 0x1802: return "Immediate Alert";
    case 0x1803: return "Link Loss";
    case 0x1804: return "Tx Power";
    case 0x1805: return "Current Time";
    case 0x1809: return "Health Thermometer";
    case 0x180A: return "Device Information";
    case 0x180D: return "Heart Rate";
    case 0x180F: return "Battery";
    case 0x1810: return "Blood Pressure";
    case 0x1812: return "HID";
    case 0x1816: return "Cycling Speed";
    case 0x1818: return "Cycling Power";
    case 0x1819: return "Location/Navigation";
    case 0x181A: return "Environmental";
    case 0x181C: return "User Data";
    case 0x1822: return "Pulse Oximeter";
    case 0xFE9F: return "Google";
    case 0xFD6F: return "Exposure Notify";
    default: return nullptr;
  }
}

const char* charName(int id) {
  switch (id) {
    case 0x2A00: return "Device Name";
    case 0x2A01: return "Appearance";
    case 0x2A04: return "Conn Params";
    case 0x2A05: return "Service Changed";
    case 0x2A19: return "Battery Level";
    case 0x2A23: return "System ID";
    case 0x2A24: return "Model Number";
    case 0x2A25: return "Serial Number";
    case 0x2A26: return "Firmware Rev";
    case 0x2A27: return "Hardware Rev";
    case 0x2A28: return "Software Rev";
    case 0x2A29: return "Manufacturer";
    case 0x2A2A: return "IEEE Reg Cert";
    case 0x2A50: return "PnP ID";
    case 0x2A37: return "Heart Rate Meas";
    case 0x2A6E: return "Temperature";
    case 0x2A6F: return "Humidity";
    case 0x2A2B: return "Current Time";
    default: return nullptr;
  }
}

String valuePreview(const String& raw, int cid) {
  if (raw.length() == 0) return "(puste/odmowa)";
  if (cid == 0x2A19 && raw.length() >= 1) return String((uint8_t)raw[0]) + "%";
  if (cid == 0x2A01 && raw.length() >= 2)
    return String("0x") + String((uint16_t)((uint8_t)raw[0] | ((uint8_t)raw[1] << 8)), HEX);
  bool printable = true;
  for (size_t i = 0; i < raw.length() && i < 26; ++i) {
    char c = raw[i]; if (c < 32 || c > 126) { printable = false; break; }
  }
  if (printable) {
    String s = raw; if (s.length() > 26) s = s.substring(0, 26) + "..";
    return String("\"") + s + "\"";
  }
  String h;
  for (size_t i = 0; i < raw.length() && i < 10; ++i) {
    char b[4]; snprintf(b, sizeof(b), "%02X", (uint8_t)raw[i]); h += b; h += ' ';
  }
  if (raw.length() > 10) h += "..";
  h.trim();
  return h;
}

// Callback notyfikacji/indications (kontekst taska BLE). Aktualizuje żywą wartość
// węzła o pasującym UUID charakterystyki. g_nodes jest już opublikowane (patrz niżej).
void notifyCb(BLERemoteCharacteristic* ch, uint8_t* data, size_t len, bool isNotify) {
  (void)isNotify;
  String uuid = String(ch->getUUID().toString().c_str());
  String raw; raw.reserve(len);
  for (size_t i = 0; i < len; ++i) raw += (char)data[i];
  String prev = valuePreview(raw, -1);
  if (!g_lock) return;
  xSemaphoreTake(g_lock, portMAX_DELAY);
  for (auto& n : g_nodes)
    if (!n.isSvc && n.chr == uuid) { n.notif = prev; break; }
  xSemaphoreGive(g_lock);
}

// Zrzut profilu GATT (usługi/char/flagi/wartości + notify) do /loot. Snapshot tekstów
// pod mutexem, zapis na SD poza sekcją krytyczną (I/O nie blokuje callbacku notify).
void dumpGattToSd() {
  if (!Hal::instance().sdReady() || !g_lock) return;
  std::vector<String> lines; String hdr;
  xSemaphoreTake(g_lock, portMAX_DELAY);
  if (g_nodes.empty()) { xSemaphoreGive(g_lock); return; }
  hdr = String("# GATT ") + g_mac + "  " + g_summary;
  for (auto& n : g_nodes) {
    String full = n.isSvc ? n.svc : n.chr;        // PEŁNY UUID (nie skrócony jak na ekranie)
    String t = n.text; t.trim();
    String l = (n.isSvc ? "SVC " : "CHR ") + full + "  " + t;
    if (n.notif.length()) l += " ~" + n.notif;
    lines.push_back(l);
  }
  xSemaphoreGive(g_lock);

  Hal::instance().ensureDir(BORUTA_DIR_LOOT);
  String mac = g_mac; mac.replace(":", "");
  String path = String(BORUTA_DIR_LOOT) + "/gatt_" + mac + "_" + String(millis()) + ".txt";
  File f = SD.open(path, FILE_WRITE);
  if (!f && Hal::instance().sdRemount()) f = SD.open(path, FILE_WRITE);
  if (!f) return;
  f.println(hdr);
  for (auto& l : lines) f.println(l);
  f.close();
  Hal::instance().notifyLoot();
  xSemaphoreTake(g_lock, portMAX_DELAY);
  g_dumpFile = path.substring(path.lastIndexOf('/') + 1);
  xSemaphoreGive(g_lock);
}

void gattTask(void*) {
  std::vector<Node> nodes;
  std::vector<BLERemoteCharacteristic*> notifyChars;   // char. z notify/indicate
  int nSvc = 0, nChr = 0, nRd = 0, nWr = 0, reads = 0;
  BLEClient* client = BLEDevice::createClient();
  bool ok = false;
  if (!g_stop) {
    BLEAddress addr(g_mac, g_addrType);
    ok = client->connect(addr, g_addrType, 4000);
    if (!ok && !g_stop) ok = client->connect(addr, 0xFF, 4000);
  }

  if (ok && !g_stop) {
    auto* services = client->getServices();
    if (services) {
      for (auto& sv : *services) {
        if (g_stop) break;
        BLERemoteService* svc = sv.second;
        ++nSvc;
        String svcUuid = String(svc->getUUID().toString().c_str());
        int sid = uuid16(svc->getUUID());
        const char* sn = sid >= 0 ? serviceName(sid) : nullptr;
        Node snode; snode.isSvc = true; snode.svc = svcUuid;
        if (sn) snode.text = sn;
        else if (sid >= 0) { char b[8]; snprintf(b, sizeof(b), "0x%04X", sid); snode.text = b; }
        else snode.text = shortUuid(svcUuid);
        nodes.push_back(snode);

        auto* chars = svc->getCharacteristics();
        if (chars) {
          for (auto& ch : *chars) {
            if (g_stop) break;
            BLERemoteCharacteristic* rc = ch.second;
            ++nChr;
            bool canW = rc->canWrite();
            if (rc->canRead()) ++nRd;
            if (canW) ++nWr;
            int cid = uuid16(rc->getUUID());
            const char* cn = cid >= 0 ? charName(cid) : nullptr;
            String t = "  ";
            if (cn) t += cn;
            else if (cid >= 0) { char b[8]; snprintf(b, sizeof(b), "0x%04X", cid); t += b; }
            else t += shortUuid(String(rc->getUUID().toString().c_str()));
            t += " ["; t += propFlags(rc); t += "]";

            if (rc->canRead() && reads < 24 && !g_stop) {
              ++reads;
              String v = String(rc->readValue().c_str());
              t += " = " + valuePreview(v, cid);
            }
            Node cnode;
            cnode.isSvc = false; cnode.writable = canW; cnode.text = t;
            cnode.svc = svcUuid; cnode.chr = String(rc->getUUID().toString().c_str());
            nodes.push_back(cnode);
            if (rc->canNotify() || rc->canIndicate()) notifyChars.push_back(rc);   // do subskrypcji
          }
        }
      }
    }
    char sum[52];
    snprintf(sum, sizeof(sum), "%d usl / %d char  R:%d W:%d", nSvc, nChr, nRd, nWr);
    // Publikujemy listę i stan OD RAZU (jeszcze połączeni) — żeby UI pokazał węzły, a
    // callback notify miał co aktualizować podczas okna nasłuchu.
    xSemaphoreTake(g_lock, portMAX_DELAY);
    g_summary = sum;
    g_nodes = nodes;
    g_state = State::Done;
    xSemaphoreGive(g_lock);

    // Subskrypcja notify/indicate: wiele czujników wystawia dane TYLKO przez notify
    // (nie read). Rejestrujemy callback (zapisuje CCCD) i czekamy krótkie okno, aby
    // złapać żywe wartości; potem wyrejestrowujemy.
    if (!notifyChars.empty() && !g_stop) {
      for (auto* rc : notifyChars)
        rc->registerForNotify(notifyCb, rc->canNotify());   // true=notify, false=indicate
      uint32_t t0 = millis();
      while (!g_stop && millis() - t0 < 4000) delay(50);
      // Przy aborcie (g_stop) NIE piszemy CCCD (odsubskrypcja) — i tak zaraz disconnect,
      // a zbędne operacje BLE w trakcie przejścia (np. do modułu WiFi) tylko ryzykują.
      if (!g_stop) for (auto* rc : notifyChars) rc->registerForNotify(nullptr);
    }
  }

  if (client->isConnected()) client->disconnect();
  delete client;

  // Gdy połączenie się nie powiodło, opublikuj stan Failed (dla ok==true już wyżej).
  if (!ok) {
    xSemaphoreTake(g_lock, portMAX_DELAY);
    g_state = State::Failed;
    xSemaphoreGive(g_lock);
  }

  g_taskDone = true;
  vTaskDelete(nullptr);
}

void writeTask(void*) {
  bool ok = false; String msg;
  BLEClient* c = BLEDevice::createClient();
  BLEAddress addr(g_mac, g_addrType);
  bool conn = c->connect(addr, g_addrType, 4000);
  if (!conn) conn = c->connect(addr, 0xFF, 4000);
  if (conn) {
    BLERemoteService* svc = c->getService(BLEUUID(g_wSvc.c_str()));
    if (svc) {
      BLERemoteCharacteristic* ch = svc->getCharacteristic(BLEUUID(g_wChr.c_str()));
      if (ch) {
        int sz = (int)g_wData.size();
        // writeValue() nie zwraca błędu ATT — "wysłane" != "przyjęte". Weryfikujemy
        // ODCZYTEM ZWROTNYM w tym samym połączeniu (wiele char., m.in. Device Name,
        // bywa read-only lub resetuje wartość — wtedy odczyt pokaże starą wartość).
        ch->writeValue(g_wData.data(), g_wData.size(), true);
        if (ch->canRead()) {
          String rb = String(ch->readValue().c_str());
          bool match = ((int)rb.length() == sz);
          for (int i = 0; match && i < sz; ++i)
            if ((uint8_t)rb[i] != g_wData[i]) match = false;
          ok = match;
          msg = match ? String("OK: zweryfikowano ") + sz + "B"
                      : String("Odrzucone: urządzenie nie przyjęło");
        } else {
          ok = true;                                   // brak odczytu -> nie da się potwierdzić
          msg = String("Wysłano ") + sz + "B (brak odczytu)";
        }
      } else msg = "brak charakterystyki";
    } else msg = "brak usługi";
  } else msg = "brak połączenia";
  if (c->isConnected()) c->disconnect();
  delete c;

  xSemaphoreTake(g_lock, portMAX_DELAY);
  g_wmsg = msg; g_wok = ok; g_wstate = WState::Done;
  xSemaphoreGive(g_lock);
  g_wtaskDone = true;
  vTaskDelete(nullptr);
}

}  // namespace

// Join trwającego taska GATT (jeśli jest). Wołany m.in. z bleStopAll() przy wejściu
// do innego modułu BLE, żeby nie uruchamiać drugiej operacji Bluedroid równolegle.
void bleAbortGatt() {
  if (!g_taskDone) {
    g_stop = true;
    for (int i = 0; i < 600 && !g_taskDone; ++i) delay(10);   // do ~6 s (connect ma timeout 4 s)
  }
  // Zwolnij stertę listy węzłów (przy wielu charakterystykach bywa spora) — redukcja
  // fragmentacji przed ewentualnym startem WiFi w kolejnym module. Task już nie żyje.
  if (g_lock) {
    xSemaphoreTake(g_lock, portMAX_DELAY);
    std::vector<Node>().swap(g_nodes);
    xSemaphoreGive(g_lock);
  }
}

void BleGatt::onEnter() {
  WiFi.mode(WIFI_OFF);
  if (!g_lock) g_lock = xSemaphoreCreateMutex();
  if (!g_taskDone) { g_stop = true; for (int i = 0; i < 600 && !g_taskDone; ++i) delay(10); }

  xSemaphoreTake(g_lock, portMAX_DELAY);
  g_nodes.clear();
  g_summary = "";
  g_dumpFile = "";
  g_state = State::Connecting;
  g_wstate = WState::Idle;
  xSemaphoreGive(g_lock);
  g_stop = false;
  g_taskDone = false;
  g_mac = mac_;
  g_addrType = addrType_;

  bleEnsureInit();
  xTaskCreate(gattTask, "blegatt", 8192, nullptr, 1, nullptr);
}

void BleGatt::onExit() {
  g_stop = true;    // task sam się dokończy w tle (pisze do chronionych statics)
}

void BleGatt::startWrite() {
  // Zbuduj bajty z bufora (HEX = pary cyfr, ASCII = znaki jak są).
  g_wData.clear();
  if (whex_) {
    int hi = -1;
    for (size_t i = 0; i < wbuf_.length(); ++i) {
      char c = wbuf_[i];
      int d = -1;
      if (c >= '0' && c <= '9') d = c - '0';
      else if (c >= 'a' && c <= 'f') d = c - 'a' + 10;
      else if (c >= 'A' && c <= 'F') d = c - 'A' + 10;
      if (d < 0) continue;                 // pomiń spacje/inne
      if (hi < 0) hi = d;
      else { g_wData.push_back((uint8_t)((hi << 4) | d)); hi = -1; }
    }
    if (hi >= 0) g_wData.push_back((uint8_t)hi);   // nieparzysta liczba cyfr
  } else {
    for (size_t i = 0; i < wbuf_.length(); ++i) g_wData.push_back((uint8_t)wbuf_[i]);
  }
  if (g_wData.empty()) return;

  g_wSvc = wSvc_; g_wChr = wChr_;
  g_wstate = WState::Running;
  g_wtaskDone = false;
  xTaskCreate(writeTask, "blewrite", 6144, nullptr, 1, nullptr);
}

void BleGatt::tick(uint32_t now) {
  if (now - lastDraw_ > 350) { lastDraw_ = now; if (mgr_) mgr_->invalidate(); }
}

void BleGatt::handleKey(const InputEvent& ev) {
  // --- ekran zapisu ---
  if (mode_ == Mode::Write) {
    // Po zakończeniu zapisu [`] wraca do listy.
    if (ev.key == Key::Back) { mode_ = Mode::List; g_wstate = WState::Idle; if (mgr_) mgr_->invalidate(); return; }
    if (g_wstate == WState::Running) return;         // w trakcie — ignoruj klawisze
    if (ev.key == Key::Left)  { whex_ = false; if (mgr_) mgr_->invalidate(); return; }
    if (ev.key == Key::Right) { whex_ = true;  if (mgr_) mgr_->invalidate(); return; }
    if (ev.key == Key::Select) { startWrite(); if (mgr_) mgr_->invalidate(); return; }
    if (ev.key == Key::Char) {
      if (ev.ch == 8 || ev.ch == 127) { if (wbuf_.length()) wbuf_.remove(wbuf_.length() - 1); }
      else if (ev.ch >= 32 && ev.ch < 127 && wbuf_.length() < 40) wbuf_ += ev.ch;
      if (mgr_) mgr_->invalidate();
    }
    return;
  }

  // --- lista węzłów ---
  int n = 0; bool wsel = false; String svc, chr;
  if (g_lock) {
    xSemaphoreTake(g_lock, portMAX_DELAY);
    n = (int)g_nodes.size();
    if (ev.key == Key::Select && sel_ >= 0 && sel_ < n && g_nodes[sel_].writable) {
      wsel = true; svc = g_nodes[sel_].svc; chr = g_nodes[sel_].chr;
    }
    xSemaphoreGive(g_lock);
  }
  switch (ev.key) {
    case Key::Up:   if (n > 0) sel_ = (sel_ + n - 1) % n; break;   // zawijanie
    case Key::Down: if (n > 0) sel_ = (sel_ + 1) % n; break;       // zawijanie
    case Key::Back: if (mgr_) mgr_->pop(); return;
    case Key::Select:
      if (wsel) { wSvc_ = svc; wChr_ = chr; wbuf_ = ""; whex_ = false; mode_ = Mode::Write; }
      break;
    case Key::Char:
      if (ev.ch == 's' || ev.ch == 'S') dumpGattToSd();   // zrzut profilu GATT -> /loot (na żądanie)
      break;
    default: break;
  }
  if (mgr_) mgr_->invalidate();
}

void BleGatt::draw(M5GFX& g) {
  auto& hal = Hal::instance();

  // Bez PSRAM NIE kopiujemy całego wektora węzłów co klatkę (jak w BleScan — kopia
  // N×Stringów fragmentowała stertę). Kopiujemy tylko skalary + licznik; listę
  // rysujemy wprost z g_nodes pod krótkim mutexem (patrz niżej).
  State st; String summary; WState wst; String wmsg; bool wok; int nodeCount = 0;
  if (g_lock) {
    xSemaphoreTake(g_lock, portMAX_DELAY);
    st = g_state; summary = g_summary;
    if (g_dumpFile.length()) summary += " >loot";     // zapisano zrzut GATT
    wst = g_wstate; wmsg = g_wmsg; wok = g_wok;
    nodeCount = (int)g_nodes.size();
    xSemaphoreGive(g_lock);
  } else { st = State::Connecting; wst = WState::Idle; wok = false; }

  // --- ekran zapisu ---
  if (mode_ == Mode::Write) {
    ui::drawStatusBar(g, "GATT / Write", hal.sdReady(), hal.batteryLevel(), hal.isCharging());
    const int top = theme::STATUS_H + 2;
    g.fillRect(0, top, BORUTA_SCREEN_W, BORUTA_SCREEN_H - top - theme::FOOTER_H, theme::BG);
    g.setTextSize(1); g.setTextDatum(top_left);
    int y = top;
    g.setTextColor(theme::DIM, theme::BG); g.drawString("Char", 4, y);
    g.setTextColor(theme::ACCENT, theme::BG);
    String ch = wChr_; if (ch.length() > 30) ch = ch.substring(0, 30);
    g.drawString(ch, 42, y); y += 14;

    g.setTextColor(theme::DIM, theme::BG); g.drawString("Tryb", 4, y);
    g.setTextColor(theme::FG, theme::BG); g.drawString(whex_ ? "HEX" : "ASCII", 42, y); y += 14;

    g.setTextColor(theme::DIM, theme::BG); g.drawString(tr("Wart."), 4, y);
    String shown = wbuf_ + "_";
    if (shown.length() > 30) shown = shown.substring(shown.length() - 30);
    g.setTextColor(theme::WARN, theme::BG); g.drawString(shown, 42, y); y += 16;

    if (wst == WState::Running) { g.setTextColor(theme::WARN, theme::BG); g.drawString(tr("Zapisywanie..."), 4, y); }
    else if (wst == WState::Done) {
      ui::drawAuto(g, wmsg.c_str(), 4, y, wok ? theme::OK : theme::DANGER);   // ogonki (komunikat PL)
    }

    if (wst == WState::Done) ui::drawKeyHints(g, "[`]Wstecz");
    else ui::drawKeyHints(g, "[,]ASCII [.]HEX|[OK]Zapisz|[`]Anuluj");   // jedna linia
    return;
  }

  // --- lista ---
  char t[24]; snprintf(t, sizeof(t), "GATT (%d)", nodeCount);
  ui::drawStatusBar(g, t, hal.sdReady(), hal.batteryLevel(), hal.isCharging());

  const int top = theme::STATUS_H + 2;
  const int bottom = BORUTA_SCREEN_H - theme::FOOTER_H;
  g.fillRect(0, top, BORUTA_SCREEN_W, bottom - top, theme::BG);
  g.setTextSize(1); g.setTextDatum(top_left);

  if (st == State::Connecting) {
    g.setTextColor(theme::WARN, theme::BG); ui::drawAuto(g, tr("Laczenie..."), 6, top + 6, theme::WARN);
    g.setTextColor(theme::DIM, theme::BG);  g.drawString(mac_, 6, top + 22);   // MAC = ASCII
    ui::drawFooter(g, "` wstecz");
    return;
  }
  if (st == State::Failed) {
    g.setTextColor(theme::DANGER, theme::BG); ui::drawAuto(g, tr("Nie polaczono"), 6, top + 6, theme::DANGER);
    g.setTextColor(theme::DIM, theme::BG);    ui::drawAuto(g, tr("(niedostepne/parowanie?)"), 6, top + 22, theme::DIM);
    ui::drawFooter(g, "` wstecz");
    return;
  }

  // podsumowanie na górze
  g.setTextColor(theme::WARN, theme::BG);
  g.drawString(summary, 4, top);
  const int listTop = top + 12;
  int rows = (bottom - listTop) / 11;

  // utrzymaj kursor w widoku
  if (sel_ < scroll_) scroll_ = sel_;
  if (sel_ >= scroll_ + rows) scroll_ = sel_ - rows + 1;
  if (scroll_ < 0) scroll_ = 0;

  // Rysowanie listy WPROST z g_nodes pod mutexem (tylko widoczne wiersze — tanie,
  // bez kopii całego wektora). Rozmiar listy jest stały po publikacji (notify zmienia
  // tylko .notif istniejących węzłów), więc idx<n jest bezpieczne.
  if (g_lock) xSemaphoreTake(g_lock, portMAX_DELAY);
  int n = (int)g_nodes.size();
  for (int i = 0; i < rows && (scroll_ + i) < n; ++i) {
    int idx = scroll_ + i;
    const Node& nd = g_nodes[idx];
    int yy = listTop + i * 11;
    bool sel = (idx == sel_);
    if (sel) g.fillRect(0, yy - 1, BORUTA_SCREEN_W, 11, theme::BARBG);
    String ln = nd.text;
    if (nd.notif.length()) ln += " ~" + nd.notif;      // żywa wartość z notify/indicate
    if (ln.length() > 40) ln = ln.substring(0, 40);
    uint16_t c = nd.isSvc ? theme::ACCENT
                          : (nd.notif.length() ? theme::OK : (nd.writable ? theme::WARN : theme::FG));
    g.setTextColor(c, sel ? theme::BARBG : theme::BG);
    g.drawString(ln, 4, yy);
  }
  if (g_lock) xSemaphoreGive(g_lock);

  ui::drawKeyHints(g, "[;/.]Nawig|[OK]Write|[S]Loot|[`]Wstecz");
}

}  // namespace boruta
