#include "modules/ble/BleScan.h"

#include <BLEAdvertisedDevice.h>
#include <BLEDevice.h>
#include <BLEScan.h>
#include <WiFi.h>

#include <algorithm>
#include <vector>

#include "boruta_config.h"
#include "core/ModuleManager.h"
#include "modules/ble/BleCore.h"
#include "modules/ble/BleDetail.h"
#include "ui/Theme.h"
#include "ui/Ui.h"
#include "core/i18n.h"

// Klasyczne API BLE (framework 3.3.12). Skan w osobnym tasku.
// Współdzielony stan chroniony MUTEKSEM FreeRTOS (nie portMUX — alokacje!).
namespace boruta {

namespace {

SemaphoreHandle_t g_lock = nullptr;
std::vector<BleDeviceInfo> g_devs;
BLEScan* g_scan = nullptr;
TaskHandle_t g_task = nullptr;
volatile bool g_run = false;
volatile bool g_done = false;

// Bez PSRAM, ze stosem BLE rezydentnym w RAM, każde urządzenie to kilka Stringów
// na stercie. 64 to bezpieczny limit — przy 96 + kopii całego wektora co klatkę
// sterta fragmentowała się aż do OOM i crasha przy gęstym otoczeniu BLE.
constexpr size_t kMaxDevs = 64;

// Heurystyka wykrywania popularnych trackerów z reklamy (bez łączenia).
void detectTracker(BLEAdvertisedDevice& d, BleDeviceInfo& info) {
  // manufacturer data
  if (d.haveManufacturerData()) {
    // Dane producenta są BINARNE i mogą zawierać 0x00 — nie owijać w String(c_str()),
    // bo to ucinało je na pierwszym bajcie zerowym (błędny odczyt company/trackera).
    auto md = d.getManufacturerData();
    int n = (int)md.length();
    const uint8_t* b = (const uint8_t*)md.c_str();
    info.mfg = md;                 // zachowaj surowe dane (binarne) do profile-spoof
    if (n >= 2) {
      info.company = (uint16_t)(b[0] | (b[1] << 8));
      // Apple Find My / AirTag: typ 0x12 (offline finding). Obejmuje też akcesoria
      // Find My innych marek (Chipolo ONE Spot, Pebblebee itp.).
      if (info.company == 0x004C && n >= 3 && b[2] == 0x12) info.tracker = "AirTag/FindMy";
    }
  }
  // service UUIDs — pewniejsze sygnatury trackerów niż samo company ID:
  //  Tile 0xFEED/0xFEEC, Samsung SmartTag 0xFD5A, Apple Find My 0xFD44.
  int sc = d.getServiceUUIDCount();
  for (int i = 0; i < sc && i < 4; ++i) {
    String u = String(d.getServiceUUID(i).toString().c_str());
    u.toLowerCase();
    if (info.svc.length() < 40) { if (info.svc.length()) info.svc += ","; info.svc += u; }
    if (u.indexOf("feed") >= 0 || u.indexOf("feec") >= 0) info.tracker = "Tile";
    else if (u.indexOf("fd5a") >= 0) info.tracker = "SmartTag";       // Samsung Galaxy SmartTag
    else if (u.indexOf("fd44") >= 0 && info.tracker.isEmpty()) info.tracker = "FindMy";
  }
}

class AdvCb : public BLEAdvertisedDeviceCallbacks {
  void onResult(BLEAdvertisedDevice d) override {
    if (!g_run) return;             // nie dotykaj g_devs podczas sprzątania/deinit
    BleDeviceInfo info;
    info.mac = String(d.getAddress().toString().c_str());
    info.name = d.haveName() ? String(d.getName().c_str()) : String("");
    if (info.name.length() > 24) info.name = info.name.substring(0, 24);   // cap: oszczędność sterty
    info.rssi = d.getRSSI();
    info.addrType = (uint8_t)d.getAddressType();
    detectTracker(d, info);
    if (!g_lock) return;
    xSemaphoreTake(g_lock, portMAX_DELAY);
    bool found = false;
    for (auto& e : g_devs) {
      if (e.mac == info.mac) {
        e.rssi = info.rssi;
        if (info.name.length()) e.name = info.name;
        if (info.tracker.length()) e.tracker = info.tracker;
        if (info.company) e.company = info.company;
        if (info.svc.length()) e.svc = info.svc;
        if (info.mfg.length()) e.mfg = info.mfg;
        found = true; break;
      }
    }
    if (!found && g_devs.size() < kMaxDevs) g_devs.push_back(info);
    xSemaphoreGive(g_lock);
  }
};

AdvCb g_cb;

void scanTask(void*) {
  while (g_run && g_scan) {
    g_scan->start(1, false);   // krótkie okno -> szybka reakcja na stop/wyjście
    g_scan->clearResults();
    vTaskDelay(1);
  }
  g_done = true;
  vTaskDelete(nullptr);
}

}  // namespace

void BleScan::onEnter() {
  WiFi.mode(WIFI_OFF);
  if (!g_lock) g_lock = xSemaphoreCreateMutex();
  xSemaphoreTake(g_lock, portMAX_DELAY);
  g_devs.clear();
  xSemaphoreGive(g_lock);
  selected_ = 0; selMac_ = ""; order_.clear();

  bleEnsureInit();               // init raz, bez deinit (koniec crashy z cyklu init/deinit)
  bleStopAll();                  // zatrzymaj reklamę/skan z poprzedniego modułu
  g_scan = BLEDevice::getScan();
  g_scan->setAdvertisedDeviceCallbacks(&g_cb, /*wantDuplicates=*/false);
  g_scan->setActiveScan(true);
  g_scan->setInterval(100);
  g_scan->setWindow(99);

  g_run = true;
  g_done = false;
  xTaskCreate(scanTask, "blescan", 4096, nullptr, 1, &g_task);
}

void BleScan::onExit() {
  g_run = false;
  if (g_scan) g_scan->stop();
  // czekaj aż task skanujący NA PEWNO się zakończy (g_done to jego ostatnia akcja).
  for (int i = 0; i < 300 && !g_done; ++i) delay(10);  // do ~3 s
  // NIE deinitujemy BLE — stos zostaje rezydentny (patrz BleCore). ALE zwalniamy
  // stertę listy urządzeń (do 64 × Stringi) — inaczej pofragmentowana sterta potrafi
  // utrudnić alokację buforów przy ponownym starcie WiFi (promiscuous) w innym module.
  if (g_lock) {
    xSemaphoreTake(g_lock, portMAX_DELAY);
    std::vector<BleDeviceInfo>().swap(g_devs);   // realne zwolnienie pojemności
    xSemaphoreGive(g_lock);
  }
  g_task = nullptr;
}

void BleScan::tick(uint32_t now) {
  if (now - lastDraw_ > 400) { lastDraw_ = now; if (mgr_) mgr_->invalidate(); }
}

// Posortuj indeksy g_devs wg RSSI malejąco (najbliższe pierwsze). Caller trzyma g_lock.
void BleScan::buildOrder() {
  int n = (int)g_devs.size();
  order_.resize(n);
  for (int i = 0; i < n; ++i) order_[i] = i;
  std::sort(order_.begin(), order_.end(),
            [](int a, int b) { return g_devs[a].rssi > g_devs[b].rssi; });
}

void BleScan::handleKey(const InputEvent& ev) {
  if (ev.key == Key::Back) { if (mgr_) mgr_->pop(); return; }
  lastInput_ = millis();                 // nawigujesz -> ZAMROŻENIE sortu (patrz draw)
  BleDeviceInfo picked; bool havePick = false;
  if (g_lock) {
    xSemaphoreTake(g_lock, portMAX_DELAY);
    if (order_.empty()) buildOrder();    // na wypadek klawisza przed pierwszym draw
    int m = (int)order_.size();          // nawigujemy po ZAMROŻONEJ liście (order_), nie sortujemy
    if (m > 0) {
      int pos = -1;
      if (selMac_.length())
        for (int i = 0; i < m; ++i)
          if (order_[i] < (int)g_devs.size() && g_devs[order_[i]].mac == selMac_) { pos = i; break; }
      if (pos < 0) { pos = selected_; if (pos >= m) pos = m - 1; if (pos < 0) pos = 0; }
      if (ev.key == Key::Up)   pos = (pos + m - 1) % m;   // zawijanie
      else if (ev.key == Key::Down) pos = (pos + 1) % m;
      selected_ = pos;
      if (order_[pos] < (int)g_devs.size()) {
        selMac_ = g_devs[order_[pos]].mac;
        if (ev.key == Key::Select) { picked = g_devs[order_[pos]]; havePick = true; }
      }
    }
    xSemaphoreGive(g_lock);
  }
  if (havePick && mgr_) { mgr_->push(new BleDetail(picked)); return; }
  if (mgr_) mgr_->invalidate();
}

void BleScan::draw(M5GFX& g) {
  auto& hal = Hal::instance();

  // Bez PSRAM NIE kopiujemy całego wektora co klatkę (to fragmentowało stertę i
  // crashowało przy wielu urządzeniach). Zamiast tego dwie KRÓTKIE sekcje pod
  // mutexem: (1) licznik+trackery+clamp kursora, (2) rysowanie listy z dostępem
  // do g_devs wprost (drawList czyta tylko ~8 widocznych wierszy). Wektor podczas
  // skanu tylko rośnie, więc g_devs[idx] dla idx<n jest zawsze poprawne.
  int n = 0, trk = 0;
  if (g_lock) {
    xSemaphoreTake(g_lock, portMAX_DELAY);
    n = (int)g_devs.size();
    for (auto& d : g_devs) if (d.tracker.length()) ++trk;
    // Sort wg RSSI TYLKO gdy nie nawigujesz (idle > 3 s). Podczas nawigacji kolejność
    // ZAMROŻONA — nowe urządzenia dokładane na KONIEC (bez przestawiania), więc lista
    // jest stabilna i da się cokolwiek wybrać. Re-sort (do najbliższych u góry) następuje
    // po 3 s bezczynności. (Bez tego dynamiczne RSSI czyniło dashboard nieużywalnym.)
    bool idle = (millis() - lastInput_ > 3000);
    if (order_.empty() || idle || (int)order_.size() > n) buildOrder();
    else for (int i = (int)order_.size(); i < n; ++i) order_.push_back(i);   // nowe na koniec
    // Utrzymaj kursor na zapamiętanym urządzeniu (po MAC) mimo zmian kolejności.
    if (n == 0) { selected_ = 0; }
    else {
      int pos = -1;
      if (selMac_.length())
        for (int i = 0; i < n; ++i) if (g_devs[order_[i]].mac == selMac_) { pos = i; break; }
      if (pos >= 0) selected_ = pos;
      else { if (selected_ >= n) selected_ = n - 1; if (selected_ < 0) selected_ = 0;
             selMac_ = g_devs[order_[selected_]].mac; }
    }
    xSemaphoreGive(g_lock);
  }

  // tytuł: licznik urządzeń + (gdy są) licznik wykrytych trackerów "!N"
  String ttl = String(tr("BLE / Skan")) + " (" + n + ")";
  if (trk) ttl += "  !" + String(trk);
  ui::drawStatusBar(g, ttl.c_str(), hal.sdReady(), hal.batteryLevel(), hal.isCharging());

  if (g_lock) xSemaphoreTake(g_lock, portMAX_DELAY);
  ui::drawList(g, n, selected_,
    [&](M5GFX& gg, int idx, int x, int y, int w, int h, bool sel) {
      if (idx < 0 || idx >= (int)order_.size() || order_[idx] >= (int)g_devs.size()) return;
      const BleDeviceInfo& d = g_devs[order_[idx]];   // kolejność wg RSSI
      gg.setTextSize(1);
      gg.setTextDatum(middle_left);
      // marker trackera: mały trójkąt ostrzegawczy (stosowny znak), kolor WARN
      if (d.tracker.length()) {
        int cy = y + h / 2;
        gg.fillTriangle(x + 6, cy - 4, x + 2, cy + 3, x + 10, cy + 3, theme::WARN);
      }
      gg.setTextColor(sel ? theme::ACCENT : theme::FG, sel ? theme::BARBG : theme::BG);
      String label = d.name.length() ? d.name : d.mac;
      if (label.length() > 18) label = label.substring(0, 18);
      gg.drawString(label, x + 14, y + h / 2);
      gg.setTextDatum(middle_right);
      gg.setTextColor(theme::DIM, sel ? theme::BARBG : theme::BG);
      gg.drawString(String(d.rssi) + "dB", x + w - 4, y + h / 2);
    });
  if (g_lock) xSemaphoreGive(g_lock);

  ui::drawFooter(g, ";/. nawig  OK szczeg  ` wstecz");
}

}  // namespace boruta
