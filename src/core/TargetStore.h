// TargetStore.h — globalny "koszyk celów" (wspólna magistrala).
// Każdy moduł ataku konsumuje zaznaczone tu cele: zaznacz raz, odpal
// deauth / handshake / evil twin / Responder na tym samym zbiorze.
#pragma once

#include <Arduino.h>

#include <cstring>
#include <vector>

namespace boruta {

// Stan trójwartościowy dla cech wykrywanych pasywnie (dopóki nie zobaczymy beacona).
enum class Tri : uint8_t { Unknown, No, Yes };

struct TargetAP {
  uint8_t bssid[6] = {0};
  String  ssid;
  int8_t  channel = 0;
  int8_t  rssi = 0;
  uint8_t enc = 0;        // wifi_auth_mode_t (ważne tylko gdy encKnown)
  bool    encKnown = false;     // czy enc pochodzi z realnego skanu (nie z pasywnego beacona)
  Tri     wps = Tri::Unknown;   // WPS IE w beaconie
  Tri     wpsLocked = Tri::Unknown;  // WPS "AP Setup Locked" (0x1057)
  Tri     pmf = Tri::Unknown;   // 802.11w (MFPC) w RSN
  bool    selected = false;

  bool sameBssid(const uint8_t* b) const { return memcmp(bssid, b, 6) == 0; }
};

struct TargetStation {
  uint8_t mac[6] = {0};
  uint8_t ap_bssid[6] = {0};   // do którego AP należy
  int8_t  rssi = 0;
  bool    selected = false;
};

// Preferred Network List: sieci, których klient szuka directed probe'ami.
struct ProbeClient {
  uint8_t mac[6] = {0};
  std::vector<String> ssids;
};

class TargetStore {
 public:
  // Twarde limity — urządzenie nie ma PSRAM, a survey po 13 kanałach w gęstym
  // eterze bez limitu rósłby bez końca (OOM/fragmentacja). Po zapełnieniu nowe
  // wpisy są pomijane; istniejące dalej się aktualizują.
  static constexpr size_t kMaxAps = 128;
  static constexpr size_t kMaxStations = 256;

  static TargetStore& instance() {
    static TargetStore s;
    return s;
  }

  // --- AP ---
  // Dodaje lub aktualizuje AP po BSSID; zwraca indeks.
  int upsertAP(const TargetAP& ap) {
    for (size_t i = 0; i < aps_.size(); ++i) {
      if (aps_[i].sameBssid(ap.bssid)) {
        bool sel = aps_[i].selected;      // zachowaj zaznaczenie
        Tri wps = aps_[i].wps, pmf = aps_[i].pmf, wl = aps_[i].wpsLocked;
        String keepSsid = aps_[i].ssid;   // zachowaj odkrytą (de-cloak) nazwę
        uint8_t keepEnc = aps_[i].enc;    // zachowaj znane szyfrowanie
        bool keepEncKnown = aps_[i].encKnown;
        int8_t keepCh = aps_[i].channel;
        int8_t keepRssi = aps_[i].rssi;
        aps_[i] = ap;
        aps_[i].selected = sel;
        // Nie kasuj wiedzy z sniffera, jeśli zwykły skan jej nie niesie.
        if (ap.wps == Tri::Unknown) aps_[i].wps = wps;
        if (ap.pmf == Tri::Unknown) aps_[i].pmf = pmf;
        if (ap.wpsLocked == Tri::Unknown) aps_[i].wpsLocked = wl;
        if (ap.ssid.isEmpty() && keepSsid.length()) aps_[i].ssid = keepSsid;  // nie kasuj odkrytej (de-cloak) nazwy
        // Nie DOWNGRADE'uj szyfrowania/kanału/rssi z upsertu, który ich nie zna (np.
        // beacon w pwnagotchi: enc nieznane, rssi=0). Inaczej WPA2 ze skanu
        // pokazywałby się jako OPEN, a realny RSSI zerowany.
        if (!ap.encKnown && keepEncKnown) { aps_[i].enc = keepEnc; aps_[i].encKnown = true; }
        if (ap.channel <= 0 && keepCh > 0) aps_[i].channel = keepCh;
        if (ap.rssi == 0 && keepRssi != 0) aps_[i].rssi = keepRssi;
        return (int)i;
      }
    }
    if (aps_.size() >= kMaxAps) return -1;   // limit — pomiń nowy AP
    aps_.push_back(ap);
    return (int)aps_.size() - 1;
  }

  std::vector<TargetAP>& aps() { return aps_; }
  size_t selectedApCount() const {
    size_t n = 0;
    for (auto& a : aps_) if (a.selected) ++n;
    return n;
  }
  void toggleAp(size_t i) { if (i < aps_.size()) aps_[i].selected = !aps_[i].selected; }
  void clearAps() { aps_.clear(); }

  // Usuń wpisy AP widziane TYLKO pasywnie (enc nieznane) i nie będące celem usera.
  // Woła WifiScan po aktywnym skanie: realny skan potwierdza (encKnown=true) każdy
  // słyszalny AP, więc pozostałe !encKnown to nieaktualne beacony (np. z pwnagotchi)
  // — ich usunięcie zwalnia limit kMaxAps dla realnych sieci i czyści dashboard.
  void pruneUnconfirmedAps() {
    for (size_t i = aps_.size(); i-- > 0;)
      if (!aps_[i].encKnown && !aps_[i].selected)
        aps_.erase(aps_.begin() + i);
  }

  // SSID znany dla danego BSSID (broadcast z aps_ lub odkryty de-cloakiem); "" gdy brak.
  String ssidForBssid(const uint8_t* bssid) {
    for (auto& a : aps_) if (a.sameBssid(bssid) && a.ssid.length()) return a.ssid;
    for (auto& d : decloak_) if (memcmp(d.bssid, bssid, 6) == 0) return d.ssid;
    return "";
  }

  // De-cloak: zapisz odkryty SSID ukrytej sieci. Uzupełnia wpis w aps_ (gdy jest
  // i pusty) ORAZ osobną mapę de-cloak (działa też w STA, gdzie aps_ bywa puste).
  void setApSsid(const uint8_t* bssid, const String& ssid) {
    if (ssid.isEmpty()) return;
    for (auto& a : aps_) if (a.sameBssid(bssid)) { if (a.ssid.isEmpty()) a.ssid = ssid; break; }
    for (auto& d : decloak_) if (memcmp(d.bssid, bssid, 6) == 0) { d.ssid = ssid; return; }
    Decloak d; memcpy(d.bssid, bssid, 6); d.ssid = ssid; decloak_.push_back(d);
  }

  // Ustaw flagi WPS/PMF dla AP o danym BSSID (z sniffera beaconów).
  void setApFlags(const uint8_t* bssid, Tri wps, Tri pmf, Tri wpsLocked = Tri::Unknown) {
    for (auto& a : aps_) {
      if (a.sameBssid(bssid)) {
        if (wps != Tri::Unknown) a.wps = wps;
        if (pmf != Tri::Unknown) a.pmf = pmf;
        if (wpsLocked != Tri::Unknown) a.wpsLocked = wpsLocked;
        return;
      }
    }
  }

  // --- Stacje ---
  std::vector<TargetStation>& stations() { return stations_; }
  void clearStations() { stations_.clear(); }

  // Dodaj/odśwież stację (po MAC). Zwraca true jeśli nowa.
  bool upsertStation(const uint8_t* mac, const uint8_t* apBssid, int8_t rssi) {
    for (auto& s : stations_) {
      if (memcmp(s.mac, mac, 6) == 0) {
        s.rssi = rssi;
        memcpy(s.ap_bssid, apBssid, 6);
        return false;
      }
    }
    if (stations_.size() >= kMaxStations) return false;   // limit — pomiń nową stację
    TargetStation s;
    memcpy(s.mac, mac, 6);
    memcpy(s.ap_bssid, apBssid, 6);
    s.rssi = rssi;
    stations_.push_back(s);
    return true;
  }

  // Liczba stacji należących do danego AP.
  size_t stationCountFor(const uint8_t* bssid) const {
    size_t n = 0;
    for (auto& s : stations_) if (memcmp(s.ap_bssid, bssid, 6) == 0) ++n;
    return n;
  }

  // --- Probe / PNL ---
  std::vector<ProbeClient>& probes() { return probes_; }
  void clearProbes() { probes_.clear(); }

  void addProbe(const uint8_t* mac, const String& ssid) {
    if (ssid.isEmpty()) return;
    for (auto& p : probes_) {
      if (memcmp(p.mac, mac, 6) == 0) {
        for (auto& s : p.ssids) if (s == ssid) return;   // dedup
        if (p.ssids.size() < 16) p.ssids.push_back(ssid);
        return;
      }
    }
    if (probes_.size() < 128) {
      ProbeClient pc;
      memcpy(pc.mac, mac, 6);
      pc.ssids.push_back(ssid);
      probes_.push_back(pc);
    }
  }

  const std::vector<String>* probesFor(const uint8_t* mac) const {
    for (auto& p : probes_) if (memcmp(p.mac, mac, 6) == 0) return &p.ssids;
    return nullptr;
  }

 private:
  TargetStore() = default;
  struct Decloak { uint8_t bssid[6]; String ssid; };   // odkryte nazwy sieci ukrytych
  std::vector<TargetAP> aps_;
  std::vector<TargetStation> stations_;
  std::vector<ProbeClient> probes_;
  std::vector<Decloak> decloak_;
};

}  // namespace boruta
