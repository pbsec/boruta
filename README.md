<p align="center"><img src="assets/logo.png" width="270" height="300" alt="boruta"><br/>
boruta v1.0.0 - offensive firmware for cardputer-adv<br/>
  _______________________________________</p>

# boruta


>**Boruta** is a devil from Polish folklore — lord of Łęczyca castle. He is depicted as a
Polish nobleman with a sabre, or as a black bird (raven/owl), guarding treasure
hidden in the castle cellars. He punishes pride but keeps his word. The name derives from
„bór" (forest) — likely a forest demon originally.

Like its namesake, the firmware works **in the shadows and scouts the ground**: recon first,
action when needed.


## Hardware

- **M5Stack Cardputer ADV** — StampS3A (ESP32-S3FN8, 8 MB flash, no PSRAM), 2.4 GHz
  radio, 240×135 display (ST7789V2), keyboard (TCA8418), SD card, IR emitter (GPIO44), USB-C
  (native OTG).
- **RFID (optional):** Grove module with an MFRC522 / WS1850S reader (I2C 0x28, Port A).
- **WiFi/BLE:** built-in ESP32-S3 radio (2.4 GHz).

## Features

**WiFi (offensive, 2.4 GHz)**
- **AP scan** (SSID, channel, encryption, RSSI, OUI vendor, WPS, PMF; WPA2-E tag for Enterprise).
- **Survey** (promiscuous, channel hopping), AP details, client sniffer (channel lock).
- **Deauth**, targeted — unicast to known/observed stations + broadcast (target basket).
- **Handshake / PMKID** — M1↔M2 pairing by STA, targeted deauth, clientless PMKID
  (association attack); saved in hashcat 22000 format + `.pcap`.
- **Pwnagotchi** — passive/active handshake/PMKID harvester (channel hopping).
- **Evil Twin / Fake AP** — captive portal, deauth-assisted mode (herds the original's
  clients), PSK verification against captured material.
- **KARMA** — listen to PNL → impersonate a requested open SSID + portal.
- **PCAP Sniffer** — hop/lock, plaintext-frame stats (mgmt/data/deauth/EAPOL/PMKID), `.pcap` save.
- **WPA2-Enterprise cert** — grab the RADIUS server's X.509 certificate (full details + PEM to SD).

**WiFi-STA (after joining a network)**
- **Passive recon** — listen to mDNS/SSDP/LLMNR/NBT-NS, host inventory + service port from SSDP.
- **Active recon** — ARP-sweep (firewall-proof, IP+MAC+vendor) → TCP port scan with
  banner-grab → mDNS/DNS-SD service enum (service + port). Falls back to full TCP sweep.
- **Responder** — LLMNR/NBT-NS/mDNS poisoning + NetNTLMv2 capture (SMB).

**BLE**
- **Scan** (RSSI sort, vendor, tracker detection AirTag/FindMy/Tile/SmartTag).
- **Device details**, GATT (read / verified write / notify subscribe) + profile dump to SD.
- **Spoof** — clone advertising profile (name + manufacturer data), detect central connections,
  catch-all on data the central writes.
- Pairing spam, **BadBLE** (HID over BLE).

**HID / USB**
- **BadUSB** — DuckyScript interpreter (REM/DELAY/STRING/REPEAT/modifiers), layouts
  WIN US / WIN PL / MAC / LINUX, built-in and SD payloads.
- SD card browser (MSC mode — SD appears as a disk on the host).

**IR**
- **TV-B-Gone** (TV power-off code database).

**RFID (MIFARE Classic / NTAG / Ultralight)**
- Scan/read, **key dictionary attack** (built-in ~50 + `keys.dic` from SD).
- Dump, **clone → magic**, **write UID**, **format**.
- Magic card: **gen1a** (backdoor), **gen2/CUID**, **gen3** (APDU), **gen4/UMC** — all confirmed.

**Misc**
- Global target basket (TargetStore), themes, SD manager, **PL/EN** i18n, 1:1 Polish glyphs, Info module.

## Interface

<table align="center">
<tr>
<td><img src="assets/ui-main-menu.svg" width="360" alt="main menu"></td>
<td><img src="assets/ui-wifi-scan.svg" width="360" alt="WiFi / Scan"></td>
</tr>
<tr>
<td><img src="assets/ui-handshake.svg" width="360" alt="WiFi / Handshake"></td>
<td><img src="assets/ui-ble-scan.svg" width="360" alt="BLE / Scan"></td>
</tr>
<tr>
<td><img src="assets/ui-active-recon.svg" width="360" alt="WiFi / Active recon"></td>
<td><img src="assets/ui-rfid.svg" width="360" alt="RFID / Scan"></td>
</tr>
</table>

## Build & flash

Requires [PlatformIO](https://platformio.org/).

```bash
pio run -e cardputer-adv                 # build
pio run -e cardputer-adv -t upload       # flash over USB
pio device monitor -b 115200             # serial monitor
```

Board config (flash DIO @ 80 MHz, 8 MB, OTA partitions) is in `platformio.ini` and
`partitions_8mb.csv`. Radio/USB details — in the `platformio.ini` comments.

### Web flasher (no PlatformIO)

The `flasher/` directory holds a static page (esp-web-tools, Web Serial) to flash from the
browser — see `flasher/README.md`.

To prepare the web flasher:
```
pio run -e cardputer-adv
cp .pio/build/cardputer-adv/bootloader.bin  flasher/
cp .pio/build/cardputer-adv/partitions.bin  flasher/
cp .pio/build/cardputer-adv/firmware.bin    flasher/
cp "$(find ~/.platformio/packages/framework-arduinoespressif32 -name boot_app0.bin | head -1)" flasher/
cd flasher
python3 -m http.server
```

... then visit http://localhost:8080/ and flash your Cardputer via Chrome.

## SD card layout

The firmware creates the directories on the fly. FAT32 card:

```
/boruta/
  config/     # settings saved to SD (optional)
  loot/       # handshakes (.22000/.pcap), dumps, recon, hashes, GATT/Spoof dumps
  pcap/       # PCAP Sniffer captures (.pcap)
  portals/    # captive portal templates (Evil Twin / KARMA)
  rfid/       # saved cards/dumps, keys.dic (MIFARE key dictionary)
  badusb/     # DuckyScript payloads
/boruta/oui.csv  # optional full OUI database (otherwise the built-in one is used)
```

## Controls

Navigation: `;` / `.` up/down, `,` / `/` left/right, **Enter/OK** select, `` ` `` (ESC) back.
The `[K]` key hints in each module's footer are identical in PL and EN.

## License

**MIT** — see [`LICENSE`](LICENSE). Dependencies (M5Cardputer / M5Unified / M5GFX,
Arduino-ESP32) are under permissive licenses.
