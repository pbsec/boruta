#!/usr/bin/env python3
# Generator util/oui_table.h z pełnej bazy IEEE MA-L (oui.csv).
# Nazwy: ASCII, skrócone (usunięte sufiksy prawne), max 24 znaki. Posortowane po prefiksie.
import csv, sys, unicodedata, re

SRC = sys.argv[1]
OUT = sys.argv[2]
MAXLEN = 24

# Sufiksy/słowa do usunięcia z końca (skracanie nazw producentów).
DROP = [
    "incorporated","corporation","technologies","technology","electronics",
    "communications","communication","international","solutions","systems",
    "limited","company","industrial","industries","networks","network",
    "digital","devices","wireless","holdings","group","global","mobile",
    "inc","ltd","llc","co","corp","gmbh","sa","sas","ag","bv","plc","pte",
    "pty","srl","spa","oy","ab","as","kg","kft","sl","sro","jsc","llp",
]

def clean(name):
    # usuń cudzysłowy, normalizuj unicode -> ASCII
    name = name.strip().strip('"').strip()
    name = unicodedata.normalize("NFKD", name).encode("ascii", "ignore").decode("ascii")
    # tnij na przecinku (adres/forma prawna zwykle po przecinku)
    name = name.split(",")[0]
    # usuń znaki specjalne poza podstawowymi
    name = re.sub(r'[^A-Za-z0-9 .&/+\-]', ' ', name)
    name = re.sub(r'\s+', ' ', name).strip()
    # usuwaj sufiksy prawne z końca (iteracyjnie)
    changed = True
    while changed:
        changed = False
        low = name.lower().rstrip(". ")
        for d in DROP:
            if low.endswith(" " + d):
                name = name[: len(name) - (len(d) + 1)].rstrip(". ")
                changed = True
                break
    name = name.strip(". ").strip()
    if not name:
        return None
    if len(name) > MAXLEN:
        name = name[:MAXLEN].rstrip(". ")
    # escape dla literału C
    name = name.replace("\\", "\\\\").replace('"', '\\"')
    return name

entries = {}   # prefix(int) -> vendor (ostatni wygrywa; CSV ma unikalne i tak)
with open(SRC, newline="", encoding="utf-8", errors="replace") as f:
    r = csv.reader(f)
    header = next(r, None)
    for row in r:
        if len(row) < 3:
            continue
        reg, asg, org = row[0].strip(), row[1].strip(), row[2]
        if reg != "MA-L":
            continue
        if len(asg) < 6:
            continue
        try:
            p = int(asg[:6], 16)
        except ValueError:
            continue
        v = clean(org)
        if v:
            entries[p] = v

keys = sorted(entries.keys())
with open(OUT, "w", encoding="ascii") as o:
    o.write("// Auto-generowane z pelnej bazy IEEE OUI MA-L (oui.csv).\n")
    o.write("// %d prefiksow. Dziala w flash (bez SD). Nazwy ASCII, skrocone, posortowane.\n" % len(keys))
    o.write("// Lokalnie administrowany MAC (bit 0x02) -> \"(losowy)\" w Oui.cpp.\n")
    o.write("#pragma once\n#include <Arduino.h>\n")
    o.write("namespace boruta { namespace oui {\n")
    o.write("struct FlashEntry { uint32_t prefix; const char* vendor; };\n")
    o.write("static const FlashEntry kFlashTable[] = {\n")
    for p in keys:
        o.write('  {0x%06X,"%s"},\n' % (p, entries[p]))
    o.write("};\n")
    o.write("static const int kFlashCount = %d;\n" % len(keys))
    o.write("}}  // namespace\n")

print("entries:", len(keys))
