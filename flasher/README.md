# boruta — web flasher

Static page to flash the Cardputer ADV from the browser (Web Serial, esp-web-tools).

## Contents
- `index.html` — page with the install button
- `manifest.json` — points to **4 separate files** at their offsets (no merge — less room for error)

## 1. Copy the 4 files next to index.html

After `pio run -e cardputer-adv`, copy into `flasher/`:

```bash
cp .pio/build/cardputer-adv/bootloader.bin  flasher/
cp .pio/build/cardputer-adv/partitions.bin  flasher/
cp .pio/build/cardputer-adv/firmware.bin    flasher/
# boot_app0.bin comes from the framework:
cp "$(find ~/.platformio/packages/framework-arduinoespressif32 -name boot_app0.bin | head -1)" flasher/
```

Offsets in `manifest.json` (decimal): `0`, `32768` (0x8000), `57344` (0xe000), `65536` (0x10000).

## 2. Serve it (a secure context is required)

Web Serial works only over `https://` or `http://localhost` — **not over `file://`**.

```bash
cd flasher
python -m http.server 8000
# open http://localhost:8000 in Chrome/Edge/Opera
```

Publicly: put the contents of `flasher/` (together with the 4 .bin files) on GitHub Pages (https).

## 3. Flash
Connect the Cardputer ADV → **Connect & install** → pick the port → **Erase device** → **Install**.

---

## Alternative: a single factory.bin (M5Burner / "User Custom")

If you prefer flashing via M5Burner, build one combined image.
esptool **5.x** syntax (hyphens!):

```bash
BOOT_APP0=$(find ~/.platformio/packages/framework-arduinoespressif32 -name boot_app0.bin | head -1)

python -m esptool --chip esp32s3 merge-bin \
  -o boruta-cardputer-adv-factory.bin \
  --flash-mode dio --flash-freq 80m --flash-size 8MB \
  0x0     .pio/build/cardputer-adv/bootloader.bin \
  0x8000  .pio/build/cardputer-adv/partitions.bin \
  0xe000  "$BOOT_APP0" \
  0x10000 .pio/build/cardputer-adv/firmware.bin
```

Note: `--flash-mode dio --flash-freq 80m` must match the build (see `platformio.ini`). On
esptool 4.x the equivalents are `merge_bin` and `--flash_mode/--flash_freq` (underscores).