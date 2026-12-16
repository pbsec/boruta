#!/usr/bin/env python3
"""make_oui_csv.py — pobiera bazę IEEE OUI i konwertuje do formatu boruty.

Wyjście: posortowany (po prefiksie) plik `AABBCC,Vendor` — wielkie hex, bez
dwukropków — gotowy jako /boruta/oui.csv na karcie SD. Sortowanie jest WYMAGANE:
boruta szuka vendora wyszukiwaniem binarnym po pliku.

Użycie:
    python3 make_oui_csv.py                 # pobiera z IEEE i zapisuje oui.csv
    python3 make_oui_csv.py -o oui.csv      # własna nazwa wyjścia
    python3 make_oui_csv.py --input oui_source.csv   # konwersja z lokalnego pliku IEEE
    python3 make_oui_csv.py --maxlen 32     # przycięcie długich nazw vendorów

Źródło: https://standards-oui.ieee.org/oui/oui.csv
Kolumny IEEE: Registry, Assignment (6 hex), Organization Name, Organization Address.
"""
import argparse
import csv
import io
import sys
import urllib.request

IEEE_URL = "https://standards-oui.ieee.org/oui/oui.csv"


def fetch(url: str) -> str:
    req = urllib.request.Request(url, headers={"User-Agent": "boruta-oui/1.0"})
    with urllib.request.urlopen(req, timeout=60) as r:
        return r.read().decode("utf-8", errors="replace")


def convert(text: str, maxlen: int) -> list:
    rows = []
    reader = csv.reader(io.StringIO(text))
    header = next(reader, None)  # pomiń nagłówek
    for row in reader:
        if len(row) < 3:
            continue
        assignment = row[1].strip().upper()
        name = row[2].strip()
        if len(assignment) != 6 or not all(c in "0123456789ABCDEF" for c in assignment):
            continue
        # oczyść nazwę: bez przecinków/średników/znaków sterujących (prostszy parser na urządzeniu)
        name = name.replace(",", " ").replace(";", " ")
        name = " ".join(name.split())
        if maxlen and len(name) > maxlen:
            name = name[:maxlen].rstrip()
        if not name:
            name = "(unknown)"
        rows.append((assignment, name))
    # dedup po prefiksie (pierwsze wystąpienie) + sort
    seen = {}
    for pfx, name in rows:
        if pfx not in seen:
            seen[pfx] = name
    return sorted(seen.items())


def main():
    ap = argparse.ArgumentParser(description="IEEE OUI -> boruta oui.csv")
    ap.add_argument("-o", "--output", default="oui.csv")
    ap.add_argument("--binout", help="ścieżka pliku .bin (domyślnie: jak --output z .bin)")
    ap.add_argument("--input", help="lokalny plik IEEE oui.csv zamiast pobierania")
    ap.add_argument("--maxlen", type=int, default=28, help="maks. długość nazwy vendora (bin: maks 28)")
    args = ap.parse_args()

    if args.input:
        with open(args.input, "r", encoding="utf-8", errors="replace") as f:
            text = f.read()
    else:
        sys.stderr.write(f"Pobieram {IEEE_URL} ...\n")
        text = fetch(IEEE_URL)

    rows = convert(text, args.maxlen)
    if not rows:
        sys.exit("Brak rekordów — sprawdź źródło.")

    # CSV (fallback / czytelny)
    with open(args.output, "w", encoding="utf-8", newline="\n") as f:
        for pfx, name in rows:
            f.write(f"{pfx},{name}\n")
    sys.stderr.write(f"Zapisano {len(rows)} rekordow do {args.output}\n")

    # BIN (PREFEROWANY przez borute): rekord 32 B = 3 B prefix + 29 B vendor (\0).
    # Zero budowania indeksu na boot, lookup = binary search O(log n).
    REC, VLEN = 32, 29
    binpath = args.binout or (args.output.rsplit(".", 1)[0] + ".bin")
    with open(binpath, "wb") as f:
        for pfx, name in rows:
            rec = bytearray(REC)
            rec[0:3] = bytes.fromhex(pfx)
            v = name.encode("ascii", "replace")[:VLEN - 1]
            rec[3:3 + len(v)] = v
            f.write(rec)
    sys.stderr.write(f"Zapisano {len(rows)} rekordow do {binpath} ({len(rows)*REC} B)\n")
    sys.stderr.write("Skopiuj na karte SD: /boruta/oui.bin (preferowany) LUB /boruta/oui.csv\n")


if __name__ == "__main__":
    main()
