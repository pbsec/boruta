#include "modules/ModulesMenu.h"

#include "core/Settings.h"
#include "modules/ble/BadBle.h"
#include "modules/ble/BleScan.h"
#include "modules/ble/BleSpam.h"
#include "modules/hid/BadUsb.h"
#include "modules/ir/TvBGone.h"
#include "modules/rfid/RfidClone.h"
#include "modules/rfid/RfidCore.h"
#include "modules/rfid/RfidDump.h"
#include "modules/rfid/RfidFormat.h"
#include "modules/rfid/RfidNtag.h"
#include "modules/rfid/RfidScan.h"
#include "modules/rfid/RfidView.h"
#include "modules/rfid/RfidWriteUid.h"
#include "modules/tools/SdBrowser.h"
#include "modules/wifi/Deauth.h"
#include "modules/wifi/EvilTwin.h"
#include "modules/wifi/Handshake.h"
#include "modules/wifi/Karma.h"
#include "modules/wifi/ProbeList.h"
#include "modules/wifi/Pwnagotchi.h"
#include "modules/wifi/SnifferPcap.h"
#include "modules/wifi/StaActiveRecon.h"
#include "modules/wifi/StaPassiveRecon.h"
#include "modules/wifi/StaResponder.h"
#include "modules/wifi/WifiScan.h"

namespace boruta {

ModulesMenu::ModulesMenu() {
  rows_ = {
    H("WiFi"),
    M("Skan AP + klienci", []() -> Module* { return new WifiScan(); }),
    M("Klienci / PNL",     []() -> Module* { return new ProbeList(); }),
    M("Deauth (koszyk)",   []() -> Module* { return new Deauth(); }),
    M("Handshake / PMKID", []() -> Module* { return new Handshake(); }),
    M("Pwnagotchi",        []() -> Module* { return new Pwnagotchi(); }),
    M("Fake AP",           []() -> Module* { return new EvilTwin(Settings::instance().apName(), true); }),
    M("Evil Twin",         nullptr, "z listy AP"),     // odpala sie z detalu AP ([E]/[D])
    M("Atak KARMA",        []() -> Module* { return new Karma(); }),   // PNL -> podszycie pod wolany SSID
    M("Sniffer PCAP",      []() -> Module* { return new SnifferPcap(); }),  // 802.11 -> .pcap (hop/lock)

    H("WiFi (STA)"),                                   // po polaczeniu do sieci
    M("Responder",         []() -> Module* { return new StaResponder(); }),
    M("Passive recon",     []() -> Module* { return new StaPassiveRecon(); }),
    M("Active recon",      []() -> Module* { return new StaActiveRecon(); }),

    H("BLE"),
    M("Skan",              []() -> Module* { return new BleScan(); }),
    M("Spam pairing",      []() -> Module* { return new BleSpam(); }),
    M("BadBLE",            []() -> Module* { return new BadBle(); }),

    H("HID"),
    M("BadUSB",            []() -> Module* { return new BadUsb(); }),

    H("IR"),
    M("TV-B-Gone",         []() -> Module* { return new TvBGone(); }),

    H("RFID"),
    MHw("Skan / Odczyt",   HW_RFID_HF, []() -> Module* { return new RfidScan(); }),
    MHw("Dump (MIFARE)",   HW_RFID_HF, []() -> Module* { return new RfidDump(); }),
    MHw("NTAG/Ultralight", HW_RFID_HF, []() -> Module* { return new RfidNtag(); }),
    MHw("Klon -> magic",   HW_RFID_HF, []() -> Module* { return new RfidClone(); }),
    MHw("Zapisz UID",      HW_RFID_HF, []() -> Module* { return new RfidWriteUid(); }),
    MHw("Format",          HW_RFID_HF, []() -> Module* { return new RfidFormat(); }),
    M("Podglad dump",      []() -> Module* { return new RfidView(); }),
    MHw("Zapisane karty",  HW_RFID_HF, []() -> Module* { return new SdBrowser(BORUTA_ROOT "/rfid"); }),
  };
  initCursor();
}

void ModulesMenu::onEnter() {
  // Detekcja czytnika RFID — NIENISZCZĄCA (read-only probe, zero zapisów/Wire.begin).
  availableHw_ = HW_NONE;
  if (rfidPresent()) availableHw_ |= HW_RFID_HF;
}

}  // namespace boruta
