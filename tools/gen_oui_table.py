# Wyłuskuje z bazy IEEE OUI popularnych producentow sieciowych/IoT -> tablica C++.
SRC="/mnt/user-data/attachments/7a4b6cb2-a8ec-5f81-851a-6ad66153083e/1170335a-oui.csv"
# marki (fragment nazwy, lowercase) -> etykieta wyswietlana
BRANDS = [
 ("tp-link","TP-Link"),("tplink","TP-Link"),
 ("asustek","ASUS"),("asus","ASUS"),
 ("netgear","Netgear"),
 ("cisco","Cisco"),("linksys","Linksys"),
 ("ubiquiti","Ubiquiti"),
 ("mikrotik","MikroTik"),("routerboard","MikroTik"),
 ("d-link","D-Link"),("dlink","D-Link"),
 ("zyxel","Zyxel"),
 ("tenda","Tenda"),
 ("huawei","Huawei"),
 ("xiaomi","Xiaomi"),
 ("apple","Apple"),
 ("samsung","Samsung"),
 ("google","Google"),
 ("amazon","Amazon"),
 ("espressif","Espressif"),
 ("raspberry","Raspberry Pi"),
 ("aruba","Aruba"),("ruckus","Ruckus"),
 ("fortinet","Fortinet"),("juniper","Juniper"),
 ("sagemcom","Sagemcom"),("technicolor","Technicolor"),
 ("avm ","AVM/FRITZ"),("avm gmbh","AVM/FRITZ"),
 ("arcadyan","Arcadyan"),("actiontec","Actiontec"),
 ("belkin","Belkin"),("buffalo","Buffalo"),("edimax","Edimax"),
 ("realtek","Realtek"),("broadcom","Broadcom"),("mediatek","MediaTek"),
 ("nokia","Nokia"),("ericsson","Ericsson"),("zte","ZTE"),
 ("sony","Sony"),("lg electronics","LG"),("htc","HTC"),("motorola","Motorola"),
 ("dell","Dell"),("hewlett","HP"),("hp inc","HP"),("lenovo","Lenovo"),
 ("microsoft","Microsoft"),("sonos","Sonos"),("amazon tech","Amazon"),
 ("intel","Intel"),("qualcomm","Qualcomm"),("texas instr","TI"),
 ("avaya","Avaya"),("aerohive","Aerohive"),("meraki","Meraki"),
 ("ligowave","LigoWave"),("mercusys","Mercusys"),("totolink","Totolink"),
 ("keenetic","Keenetic"),("fritz","AVM/FRITZ"),
]
rows={}
for line in open(SRC,encoding='utf-8',errors='replace'):
    line=line.rstrip('\n')
    if ',' not in line: continue
    pfx=line[:6]; name=line[7:]
    nl=name.lower()
    for frag,label in BRANDS:
        if frag in nl:
            rows.setdefault(pfx,label); break
items=sorted(rows.items())
print(f"// Auto-generowane z bazy IEEE OUI: {len(items)} prefiksow popularnych vendorow.")
print(f"// Dziala w flash (bez SD) — niezaleznie od stanu karty po WiFi.")
print("#pragma once")
print("#include <Arduino.h>")
print("namespace boruta { namespace oui {")
print("struct FlashEntry { uint32_t prefix; const char* vendor; };")
print("static const FlashEntry kFlashTable[] = {")
for pfx,label in items:
    print(f'  {{0x{pfx},"{label}"}},')
print("};")
print(f"static const int kFlashCount = {len(items)};")
print("}}  // namespace")
