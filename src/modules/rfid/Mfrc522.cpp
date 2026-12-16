#include "modules/rfid/Mfrc522.h"

#include <Wire.h>

namespace boruta {

// --- Rejestry MFRC522 (datasheet NXP) ---
enum {
  CommandReg = 0x01, ComIEnReg = 0x02, ComIrqReg = 0x04, DivIrqReg = 0x05,
  ErrorReg = 0x06, Status2Reg = 0x08, FIFODataReg = 0x09, FIFOLevelReg = 0x0A,
  ControlReg = 0x0C, BitFramingReg = 0x0D, CollReg = 0x0E, ModeReg = 0x11,
  TxModeReg = 0x12, RxModeReg = 0x13, TxControlReg = 0x14, TxASKReg = 0x15,
  CRCResultRegH = 0x21, CRCResultRegL = 0x22, ModWidthReg = 0x24,
  TModeReg = 0x2A, TPrescalerReg = 0x2B, TReloadRegH = 0x2C, TReloadRegL = 0x2D,
  VersionReg = 0x37,
};
// --- Komendy PCD ---
enum { PCD_Idle = 0x00, PCD_CalcCRC = 0x03, PCD_Transceive = 0x0C,
       PCD_MFAuthent = 0x0E, PCD_SoftReset = 0x0F };
// --- Komendy PICC ---
enum { PICC_REQA = 0x26, PICC_WUPA = 0x52, PICC_CT = 0x88,
       PICC_SEL_CL1 = 0x93, PICC_SEL_CL2 = 0x95, PICC_SEL_CL3 = 0x97,
       PICC_HLTA = 0x50 };

const char* piccTypeName(PiccType t) {
  switch (t) {
    case PiccType::MifareClassic1K: return "MIFARE Classic 1K";
    case PiccType::MifareClassic4K: return "MIFARE Classic 4K";
    case PiccType::MifareMini:      return "MIFARE Mini";
    case PiccType::MifareUltralight:return "MIFARE Ultralight";
    case PiccType::Ntag:            return "NTAG21x";
    case PiccType::MifareDesfire:   return "MIFARE DESFire";
    case PiccType::Iso14443_4:      return "ISO 14443-4";
    default:                        return "Nieznany";
  }
}

// --- I2C transport ---
void Mfrc522::writeReg(uint8_t reg, uint8_t val) {
  Wire.beginTransmission(addr_);
  Wire.write(reg); Wire.write(val);
  Wire.endTransmission();
}
void Mfrc522::writeReg(uint8_t reg, const uint8_t* vals, uint8_t n) {
  Wire.beginTransmission(addr_);
  Wire.write(reg);
  for (uint8_t i = 0; i < n; ++i) Wire.write(vals[i]);
  Wire.endTransmission();
}
uint8_t Mfrc522::readReg(uint8_t reg) {
  Wire.beginTransmission(addr_);
  Wire.write(reg);
  Wire.endTransmission();
  Wire.requestFrom((int)addr_, 1);
  return Wire.available() ? Wire.read() : 0;
}
void Mfrc522::readReg(uint8_t reg, uint8_t count, uint8_t* out, uint8_t rxAlign) {
  if (count == 0) return;
  Wire.beginTransmission(addr_);
  Wire.write(reg);
  Wire.endTransmission();
  Wire.requestFrom((int)addr_, (int)count);
  for (uint8_t i = 0; i < count && Wire.available(); ++i) {
    uint8_t b = Wire.read();
    if (i == 0 && rxAlign) {                 // maska pierwszych bitów
      uint8_t mask = (0xFF << rxAlign) & 0xFF;
      out[0] = (out[0] & ~mask) | (b & mask);
    } else {
      out[i] = b;
    }
  }
}
void Mfrc522::setBitMask(uint8_t reg, uint8_t mask) { writeReg(reg, readReg(reg) | mask); }
void Mfrc522::clearBitMask(uint8_t reg, uint8_t mask) { writeReg(reg, readReg(reg) & (~mask)); }

// --- Init / antena ---
bool Mfrc522::begin(uint8_t i2cAddr, int sda, int scl) {
  addr_ = i2cAddr;
  (void)sda; (void)scl;
  // NIE re-inicjalizujemy Wire tutaj. M5Cardputer.begin() już skonfigurował magistralę
  // (klawiatura TCA8418 na tej samej szynie). Re-begin z pinami „Grove" z researchu
  // (GPIO2/1) kolidował na ADV z liniami wyświetlacza i obracał/psuł ekran. Czytamy
  // czytnik po ISTNIEJĄCEJ szynie Wire — jeśli unit jest na innej, obsłużymy to osobno
  // (bez ruszania głównej magistrali/ekranu).

  writeReg(CommandReg, PCD_SoftReset);
  delay(50);
  // Timer: TAuto, 25ms timeout (TPrescaler 0xA9, reload 0x03E8)
  writeReg(TModeReg, 0x80);
  writeReg(TPrescalerReg, 0xA9);
  writeReg(TReloadRegH, 0x03);
  writeReg(TReloadRegL, 0xE8);
  writeReg(TxASKReg, 0x40);                  // wymuś 100% ASK
  writeReg(ModeReg, 0x3D);                    // CRC preset 0x6363
  antennaOn();

  ok_ = present();
  return ok_;
}

uint8_t Mfrc522::version() { return readReg(VersionReg); }
bool Mfrc522::present() { uint8_t v = version(); return v != 0x00 && v != 0xFF; }

bool Mfrc522::probe() {
  // Nieniszczący: tylko ACK adresu + odczyt (bez SoftReset/konfiguracji).
  Wire.beginTransmission(addr_);
  if (Wire.endTransmission() != 0) return false;   // brak ACK na tym adresie
  uint8_t v = readReg(VersionReg);
  return v != 0x00 && v != 0xFF;
}

void Mfrc522::antennaOn() {
  uint8_t v = readReg(TxControlReg);
  if ((v & 0x03) != 0x03) writeReg(TxControlReg, v | 0x03);
}
void Mfrc522::antennaOff() { clearBitMask(TxControlReg, 0x03); }

// --- CRC (silnik w chipie) ---
Mfrc522::St Mfrc522::calcCrc(const uint8_t* data, uint8_t len, uint8_t* out) {
  writeReg(CommandReg, PCD_Idle);
  writeReg(DivIrqReg, 0x04);                  // clear CRCIRq
  setBitMask(FIFOLevelReg, 0x80);             // flush FIFO
  writeReg(FIFODataReg, data, len);
  writeReg(CommandReg, PCD_CalcCRC);
  for (uint16_t i = 5000; i > 0; --i) {
    uint8_t irq = readReg(DivIrqReg);
    if (irq & 0x04) {                         // CRCIRq
      writeReg(CommandReg, PCD_Idle);
      out[0] = readReg(CRCResultRegL);
      out[1] = readReg(CRCResultRegH);
      return OK;
    }
  }
  return TIMEOUT;
}

// --- Rdzeń komunikacji z kartą ---
Mfrc522::St Mfrc522::communicate(uint8_t cmd, uint8_t waitIrq, const uint8_t* send,
                                 uint8_t sendLen, uint8_t* back, uint8_t* backLen,
                                 uint8_t* validBits, uint8_t rxAlign, bool checkCrc) {
  uint8_t txLastBits = validBits ? (*validBits & 0x07) : 0;
  uint8_t bitFraming = (rxAlign << 4) | txLastBits;

  writeReg(CommandReg, PCD_Idle);
  writeReg(ComIrqReg, 0x7F);                   // clear all irq
  setBitMask(FIFOLevelReg, 0x80);             // flush
  writeReg(FIFODataReg, send, sendLen);
  writeReg(BitFramingReg, bitFraming);
  writeReg(CommandReg, cmd);
  if (cmd == PCD_Transceive) setBitMask(BitFramingReg, 0x80);  // StartSend

  uint16_t i;
  for (i = 2000; i > 0; --i) {
    uint8_t n = readReg(ComIrqReg);
    if (n & waitIrq) break;
    if (n & 0x01) return TIMEOUT;             // TimerIRq
  }
  if (i == 0) return TIMEOUT;

  uint8_t err = readReg(ErrorReg);
  if (err & 0x13) return ERR;                  // BufferOvfl Parity Protocol

  uint8_t _validBits = 0;
  if (back && backLen) {
    uint8_t n = readReg(FIFOLevelReg);
    if (n > *backLen) return NO_ROOM;
    *backLen = n;
    readReg(FIFODataReg, n, back, rxAlign);
    _validBits = readReg(ControlReg) & 0x07;
    if (validBits) *validBits = _validBits;
  }
  if (err & 0x08) return COLLISION;           // CollErr

  if (back && backLen && checkCrc) {
    if (*backLen < 2 || _validBits != 0) return CRC_ERR;
    uint8_t ctrl[2];
    St s = calcCrc(back, *backLen - 2, ctrl);
    if (s != OK) return s;
    if (back[*backLen - 2] != ctrl[0] || back[*backLen - 1] != ctrl[1]) return CRC_ERR;
  }
  return OK;
}

Mfrc522::St Mfrc522::transceive(const uint8_t* send, uint8_t sendLen, uint8_t* back,
                                uint8_t* backLen, uint8_t* validBits, uint8_t rxAlign,
                                bool checkCrc) {
  return communicate(PCD_Transceive, 0x30, send, sendLen, back, backLen, validBits,
                     rxAlign, checkCrc);
}

Mfrc522::St Mfrc522::reqaOrWupa(uint8_t command, uint8_t* bufferATQA, uint8_t* bufferSize) {
  if (!bufferATQA || *bufferSize < 2) return NO_ROOM;
  clearBitMask(CollReg, 0x80);                // ValuesAfterColl
  uint8_t validBits = 7;                       // short frame: 7 bitów
  uint8_t cmd = command;
  St s = transceive(&cmd, 1, bufferATQA, bufferSize, &validBits);
  if (s != OK) return s;
  if (*bufferSize != 2 || validBits != 0) return ERR;
  return OK;
}
Mfrc522::St Mfrc522::requestA(uint8_t* bufferATQA, uint8_t* bufferSize) {
  return reqaOrWupa(PICC_REQA, bufferATQA, bufferSize);
}

// --- Anticollision + SELECT (VERIFY na sprzęcie) ---
// Standardowy kaskadowy algorytm ISO14443A-3: dla każdego poziomu kaskady wysyłamy
// SEL + NVB i zbieramy bajty UID aż do kompletu; CT (0x88) oznacza dalszą kaskadę.
Mfrc522::St Mfrc522::select(RfidUid& uid) {
  uid.size = 0; uid.sak = 0;
  bool uidComplete = false;
  uint8_t cascadeLevel = 1;
  uint8_t uidIndex = 0;                        // offset w uid.uid[] dla tego poziomu
  uint8_t buffer[9];                           // SEL NVB + 5 (UID/CT+BCC) + 2 CRC
  uint8_t bufferUsed;
  uint8_t txLastBits;
  uint8_t rxAlign;
  uint8_t responseLength;
  uint8_t* responseBuffer;

  clearBitMask(CollReg, 0x80);

  while (!uidComplete) {
    uint8_t selCmd;
    bool useCascadeTag;
    switch (cascadeLevel) {
      case 1: selCmd = PICC_SEL_CL1; useCascadeTag = false; break;  // ustalimy niżej
      case 2: selCmd = PICC_SEL_CL2; useCascadeTag = false; break;
      case 3: selCmd = PICC_SEL_CL3; useCascadeTag = false; break;
      default: return ERR;
    }
    buffer[0] = selCmd;

    // ile bajtów UID znamy dla tego poziomu (0 na start — robimy pełną anticollision)
    int8_t currentLevelKnownBits = 0;
    (void)useCascadeTag;

    bool selectDone = false;
    while (!selectDone) {
      // NVB i dane
      uint8_t count;
      uint8_t index;
      if (currentLevelKnownBits >= 32) {       // mamy komplet 4 bajtów -> SELECT
        buffer[1] = 0x70;                       // NVB = 7 bajtów
        buffer[6] = buffer[2] ^ buffer[3] ^ buffer[4] ^ buffer[5];  // BCC
        St s = calcCrc(buffer, 7, &buffer[7]);
        if (s != OK) return s;
        txLastBits = 0; rxAlign = 0;
        bufferUsed = 9;
        responseBuffer = &buffer[6];            // SAK(1)+CRC(2)
        responseLength = 3;
      } else {                                  // ANTICOLLISION
        txLastBits = currentLevelKnownBits % 8;
        count = currentLevelKnownBits / 8;
        index = 2 + count;
        buffer[1] = (index << 4) | txLastBits;  // NVB
        bufferUsed = index + (txLastBits ? 1 : 0);
        responseBuffer = &buffer[index];
        responseLength = sizeof(buffer) - index;
      }
      rxAlign = txLastBits;
      writeReg(BitFramingReg, (rxAlign << 4) | txLastBits);

      uint8_t vb = txLastBits;
      St s = transceive(buffer, bufferUsed, responseBuffer, &responseLength, &vb, rxAlign);
      if (s == COLLISION) {
        uint8_t coll = readReg(CollReg);
        if (coll & 0x20) return COLLISION;      // CollPosNotValid
        uint8_t collPos = coll & 0x1F;
        if (collPos == 0) collPos = 32;
        if (collPos <= currentLevelKnownBits) return ERR;
        currentLevelKnownBits = collPos;
        uint8_t cnt = (currentLevelKnownBits - 1) % 8;
        uint8_t idx = 1 + (currentLevelKnownBits / 8) + (cnt ? 1 : 0) - 1;
        buffer[idx] |= (1 << cnt);
      } else if (s != OK) {
        return s;
      } else {                                  // OK
        if (currentLevelKnownBits >= 32) {
          selectDone = true;                    // to był SELECT -> mamy SAK
        } else {
          currentLevelKnownBits = 32;           // anticollision dała pełne 4 bajty
        }
      }
    }

    // SAK w responseBuffer[0]
    uint8_t sak = buffer[6];
    // skopiuj bajty UID tego poziomu
    uint8_t bytesToCopy;
    uint8_t srcIdx = 2;
    if (buffer[2] == PICC_CT) { bytesToCopy = 3; srcIdx = 3; }  // CT -> 3 bajty UID
    else                      { bytesToCopy = 4; srcIdx = 2; }
    for (uint8_t i = 0; i < bytesToCopy && uidIndex < 10; ++i)
      uid.uid[uidIndex++] = buffer[srcIdx + i];

    if (sak & 0x04) {                           // bit 3 -> kaskada trwa
      cascadeLevel++;
    } else {
      uidComplete = true;
      uid.sak = sak;
    }
  }

  uid.size = uidIndex;
  return OK;
}

bool Mfrc522::isNewCardPresent() {
  uint8_t atqa[2]; uint8_t len = 2;
  writeReg(TxModeReg, 0x00);                    // reset baud (po HLTA)
  writeReg(RxModeReg, 0x00);
  writeReg(ModWidthReg, 0x26);
  St s = requestA(atqa, &len);
  return s == OK || s == COLLISION;
}

bool Mfrc522::readCard(RfidUid& out) {
  uint8_t atqa[2]; uint8_t len = 2;
  if (requestA(atqa, &len) != OK) return false;
  out.atqa = atqa[0] | (atqa[1] << 8);
  if (select(out) != OK) return false;
  return out.size > 0;
}

PiccType Mfrc522::piccType(uint8_t sak) const {
  if (sak & 0x04) return PiccType::Unknown;     // niekompletny UID (kaskada)
  switch (sak & 0x7F) {
    case 0x09: return PiccType::MifareMini;
    case 0x08: return PiccType::MifareClassic1K;
    case 0x18: return PiccType::MifareClassic4K;
    case 0x00: return PiccType::MifareUltralight;  // Ultralight/NTAG (rozróżnienie: GET_VERSION)
    case 0x20: return PiccType::Iso14443_4;
    case 0x10: case 0x11: return PiccType::MifareClassic4K;  // MIFARE Plus
    case 0x01: return PiccType::MifareClassic1K;
    default:   return PiccType::Unknown;
  }
}

void Mfrc522::haltA() {
  uint8_t buf[4];
  buf[0] = PICC_HLTA; buf[1] = 0;
  calcCrc(buf, 2, &buf[2]);
  uint8_t back[1]; uint8_t bl = 0;
  transceive(buf, 4, back, &bl);                // HLTA: brak odpowiedzi = OK
  clearBitMask(Status2Reg, 0x08);               // wyłącz MFCrypto1On
}

void Mfrc522::stopCrypto() { clearBitMask(Status2Reg, 0x08); }

bool Mfrc522::wakeCard(RfidUid& out) {
  uint8_t atqa[2]; uint8_t len = 2;
  if (reqaOrWupa(PICC_WUPA, atqa, &len) != OK) return false;   // WUPA budzi też uśpioną
  out.atqa = atqa[0] | (atqa[1] << 8);
  if (select(out) != OK) return false;
  return out.size > 0;
}

// Uwierzytelnienie sektora. Crypto1 realizuje CHIP — my tylko ładujemy klucz+UID
// i wydajemy MFAuthent. (VERIFY na sprzęcie — jak anticollision.)
bool Mfrc522::authenticate(uint8_t keyType, uint8_t block, const uint8_t key[6],
                           const RfidUid& uid) {
  uint8_t buf[12];
  buf[0] = keyType;                             // 0x60=A, 0x61=B
  buf[1] = block;
  for (int i = 0; i < 6; ++i) buf[2 + i] = key[i];
  // MIFARE używa 4 bajtów UID: dla 4-bajt. pierwsze 4; dla 7-bajt. ostatnie 4.
  uint8_t off = (uid.size >= 7) ? (uid.size - 4) : 0;
  for (int i = 0; i < 4; ++i) buf[8 + i] = uid.uid[off + i];
  St s = communicate(PCD_MFAuthent, 0x10, buf, 12, nullptr, nullptr, nullptr, 0, false);
  if (s != OK) return false;
  return (readReg(Status2Reg) & 0x08) != 0;     // MFCrypto1On = sukces
}

bool Mfrc522::readBlock(uint8_t block, uint8_t out[16]) {
  uint8_t cmd[4] = {0x30, block, 0, 0};         // MIFARE/NTAG READ (zwraca 16 B = 4 strony)
  if (calcCrc(cmd, 2, &cmd[2]) != OK) return false;
  uint8_t back[18]; uint8_t len = 18;
  St s = transceive(cmd, 4, back, &len, nullptr, 0, /*checkCrc=*/true);
  if (s != OK || len != 18) return false;
  memcpy(out, back, 16);
  return true;
}

// Wyślij komendę MIFARE (+CRC) i oczekuj 4-bitowego ACK (0x0A). NAK/brak = ERR.
Mfrc522::St Mfrc522::mifareTransceive(const uint8_t* data, uint8_t len) {
  if (len > 16) return ERR;
  uint8_t buf[18];
  memcpy(buf, data, len);
  if (calcCrc(buf, len, &buf[len]) != OK) return ERR;
  len += 2;
  uint8_t back = 0, backLen = 1, vb = 0;
  St s = transceive(buf, len, &back, &backLen, &vb);
  if (s != OK) return s;
  if (backLen != 1 || vb != 4) return ERR;
  return ((back & 0x0F) == 0x0A) ? OK : ERR;     // 0x0A = ACK
}

bool Mfrc522::writeBlock(uint8_t block, const uint8_t data[16]) {
  uint8_t cmd[2] = {0xA0, block};                // MIFARE WRITE, cz.1: adres
  if (mifareTransceive(cmd, 2) != OK) return false;
  if (mifareTransceive(data, 16) != OK) return false;   // cz.2: 16 bajtów danych
  return true;
}

// Backdoor magic gen1a: HALT, 0x40(7 bitów)->ACK, 0x43->ACK. Po tym zapis bez auth.
bool Mfrc522::magicUnlockGen1a() {
  stopCrypto();
  haltA();
  uint8_t cmd = 0x40, back = 0, backLen = 1, vb = 7;
  St s = transceive(&cmd, 1, &back, &backLen, &vb);
  if (s != OK || backLen != 1 || (back & 0x0F) != 0x0A) return false;
  cmd = 0x43; backLen = 1; vb = 0;
  s = transceive(&cmd, 1, &back, &backLen, &vb);
  if (s != OK || (back & 0x0F) != 0x0A) return false;
  return true;
}

// Surowa komenda ISO14443A z dołączonym CRC_A; odbiera odpowiedź (magic gen3/gen4).
// Zakłada kartę wybraną. true = transceive bez błędu (odpowiedź w rx/rxLen).
bool Mfrc522::transceiveApdu(const uint8_t* tx, uint8_t txLen, uint8_t* rx, uint8_t* rxLen) {
  if (txLen > 32) return false;
  uint8_t buf[34];
  memcpy(buf, tx, txLen);
  if (calcCrc(buf, txLen, &buf[txLen]) != OK) return false;
  uint8_t vb = 0;
  St s = transceive(buf, (uint8_t)(txLen + 2), rx, rxLen, &vb);
  return s == OK;
}

// gen3 (APDU): zapis całego bloku 0 — 90 F0 CC CC 10 <16B> (UID+BCC+SAK+ATQA).
bool Mfrc522::magicGen3WriteBlock0(const uint8_t b0[16]) {
  uint8_t cmd[21] = {0x90, 0xF0, 0xCC, 0xCC, 0x10};
  memcpy(cmd + 5, b0, 16);
  uint8_t rx[18]; uint8_t rxLen = sizeof(rx);
  return transceiveApdu(cmd, 21, rx, &rxLen);
}

// gen4 (UMC "Ultimate"): probe konfiguracji CF <pwd> C6. Odpowiedź >=2B = karta gen4.
bool Mfrc522::magicGen4Probe(const uint8_t pwd[4]) {
  uint8_t cmd[6] = {0xCF, pwd[0], pwd[1], pwd[2], pwd[3], 0xC6};
  uint8_t rx[40]; uint8_t rxLen = sizeof(rx);
  if (!transceiveApdu(cmd, 6, rx, &rxLen)) return false;
  return rxLen >= 2;
}

// gen4: zapis dowolnego bloku (również 0) bez auth — CF <pwd> CD <blk> <16B>.
bool Mfrc522::magicGen4WriteBlock(const uint8_t pwd[4], uint8_t blk, const uint8_t data[16]) {
  uint8_t cmd[23] = {0xCF, pwd[0], pwd[1], pwd[2], pwd[3], 0xCD, blk};
  memcpy(cmd + 7, data, 16);
  uint8_t rx[18]; uint8_t rxLen = sizeof(rx);
  return transceiveApdu(cmd, 23, rx, &rxLen);
}

// Zapis bloku 0 próbując kolejno gen1a -> gen2 -> gen4 -> gen3 (od najbezpieczniejszej/
// najczęstszej). gen3 jako ostatni (zapis bez potwierdzenia ACK — moduł weryfikuje
// re-odczytem UID). Zwraca true przy potwierdzonym ACK; *genOut = wykryta generacja.
bool Mfrc522::magicWriteBlock0(const uint8_t b0[16], const uint8_t key[6], const char** genOut) {
  if (genOut) *genOut = "";
  if (magicUnlockGen1a()) {                       // gen1a: backdoor (próba nieszkodliwa)
    bool ok = writeBlock(0, b0);
    haltA();
    if (ok) { if (genOut) *genOut = "gen1a"; return true; }
  }
  { RfidUid u;                                    // gen2/CUID: auth KeyA sektora 0 + WRITE
    if (wakeCard(u) && authenticate(0x60, 0, key, u) && writeBlock(0, b0)) {
      stopCrypto(); haltA();
      if (genOut) *genOut = "gen2"; return true;
    }
    stopCrypto();
  }
  { RfidUid u; static const uint8_t pwd[4] = {0, 0, 0, 0};   // gen4 UMC (hasło domyślne)
    if (wakeCard(u) && magicGen4Probe(pwd) && magicGen4WriteBlock(pwd, 0, b0)) {
      haltA(); if (genOut) *genOut = "gen4"; return true;
    }
  }
  { RfidUid u;                                    // gen3: APDU (bez pewnego ACK)
    if (wakeCard(u) && magicGen3WriteBlock0(b0)) {
      haltA(); if (genOut) *genOut = "gen3"; return true;
    }
  }
  haltA();
  return false;
}

bool Mfrc522::getVersion(uint8_t out[8]) {
  uint8_t cmd[3] = {0x60, 0, 0};                // GET_VERSION
  if (calcCrc(cmd, 1, &cmd[1]) != OK) return false;
  uint8_t back[12]; uint8_t len = sizeof(back);
  St s = transceive(cmd, 3, back, &len, nullptr, 0, /*checkCrc=*/true);
  if (s != OK || len < 8) return false;
  memcpy(out, back, 8);
  return true;
}

}  // namespace boruta
