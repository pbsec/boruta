// StaActiveRecon.h — aktywny recon po połączeniu, dwufazowy:
//  Faza 1 (ARP-sweep): rozsyłamy ARP-request na cały /24 i zbieramy odpowiedzi z
//    tablicy ARP lwip -> żywe hosty L2 (IP + MAC + vendor z OUI). Firewall-proof i
//    szybkie (każdy żywy host MUSI odpowiedzieć ARP na swój IP, niezależnie od zapory).
//  Faza 2 (TCP-connect): skan portów/usług + banner-grab TYLKO na żywych hostach z
//    fazy 1 (szybko — garść hostów zamiast 254 martwych IP).
// Martwe pole: hosty osiągalne tylko przez routing (L3, inna domena L2) — w typowym
// płaskim LAN-ie nie występują. Wynik do /loot/recon_active_<ms>.txt. Tylko autoryzowane testy.
#pragma once

#include <stdint.h>

#include <WiFiUdp.h>
#include <vector>

#include "modules/wifi/StaModule.h"

namespace boruta {

class StaActiveRecon : public StaModule {
 public:
  const char* title() const override { return "WiFi / Active recon"; }

 protected:
  const char* barText() const override { return "Active recon"; }
  void onConnected() override;
  void runningTick(uint32_t now) override;
  void runningKey(const InputEvent& ev) override;   // przewijanie listy po skanie
  void drawRunning(M5GFX& g) override;

 private:
  // Arp -> Tcp: normalna ścieżka (ARP znalazł żywe hosty). Arp -> TcpSweep: fallback,
  // gdy ARP zwrócił 0 (np. zawodna ścieżka lwip) — wtedy pełny skan /24 jak w 0.9.48,
  // żeby NIGDY nie zejść poniżej dotychczasowej niezawodności.
  // ...-> Mdns: po skanie TCP aktywna enumeracja usług mDNS/DNS-SD (wysyłamy zapytania
  // PTR, zbieramy SRV/PTR -> usługi + porty). Izolowana faza na końcu — nie dotyka ARP/TCP.
  enum class Phase { Arp, Tcp, TcpSweep, Mdns, Done };
  struct Host {
    uint8_t octet = 0;         // ostatni oktet IP
    uint8_t mac[6] = {0};
    String ip;
    String vendor;
    String ports;              // wypełniane w fazie TCP ("-" dopóki nieskanowany)
    bool scanned = false;
  };
  struct Svc { String name; int port; };   // usługa mDNS (port -1 = nieznany, z PTR)

  void sendArpWindow();        // rozeslij okno ARP-requestów (faza 1)
  void harvestArp();           // zbierz nowe wpisy z tablicy ARP lwip
  void addHost(uint8_t octet, const uint8_t* mac);
  bool scanPorts(uint8_t octet, String& openPorts, String& svc, String& banner);  // true = otwarty port
  void tcpScanHost(Host& h);   // skan portów 1 żywego hosta z ARP (faza 2)
  void tcpSweepStep(uint8_t octet);   // fallback: skan 1 IP; zapis tylko gdy otwarty port
  void logHost(const String& ip, const uint8_t* mac, const String& openPorts,
               const String& svc, const String& banner);
  void mdnsStart();            // otwórz socket 5353 + wyślij zapytania PTR (faza Mdns)
  void mdnsPump();             // odbierz i sparsuj odpowiedzi mDNS (SRV/PTR)
  void addSvc(const String& name, int port);   // dedup usług na ekran/log

  Phase phase_ = Phase::Arp;
  uint8_t net_[3] = {0, 0, 0}; // trzy oktety sieci (nasz IP) — /24
  int self_ = 0;               // ostatni oktet naszego IP
  int arpCur_ = 1;             // bieżący oktet w fazie ARP
  uint32_t arpSettle_ = 0;     // znacznik dojścia odpowiedzi po zakończeniu rozsyłania
  int tcpIdx_ = 0;             // indeks w hosts_ w fazie TCP
  int sweepCur_ = 1;           // bieżący oktet w fazie TcpSweep (fallback)
  bool done_ = false;
  int found_ = 0;              // hosty z otwartym portem
  String logPath_;
  String lastIp_;
  std::vector<Host> hosts_;    // żywe hosty (z fazy ARP) / trafienia (fallback)

  WiFiUDP mdns_;               // socket DNS-SD (faza Mdns)
  bool mdnsOpen_ = false;
  uint32_t mdnsStart_ = 0;
  std::vector<Svc> svcs_;      // znalezione usługi mDNS
  int lastPhase_ = -1;         // anty-resztki: czyść obszar przy zmianie fazy (hosty<->usługi)
  int scroll_ = 0;             // przewijanie listy wyników (po skanie, gdy nie mieszczą się)
};

}  // namespace boruta
