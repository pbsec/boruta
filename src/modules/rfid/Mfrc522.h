// Mfrc522.h — własny sterownik MFRC522 / WS1850S po I2C (HF 13.56 MHz, ISO14443A).
// WS1850S = bezpośredni zamiennik MFRC522 (M5Stack RFID2 Unit, I2C @ 0x28). Register
// map wg datasheet NXP MFRC522 (fakty sprzętowe). Crypto1 robi chip sprzętowo
// (komenda MFAuthent) — dlatego własny kod wystarcza też do auth/dump (iteracja B).
//
// Iteracja A: init/detekcja + REQA/WUPA + anticollision/select -> UID + SAK + ATQA.
// (VERIFY na sprzęcie: anticollision i czas timera to pierwsze punkty do strojenia.)
#pragma once

#include <Arduino.h>

namespace boruta {

struct RfidUid {
  uint8_t  uid[10] = {0};
  uint8_t  size = 0;       // 4, 7 lub 10 bajtów
  uint8_t  sak = 0;
  uint16_t atqa = 0;
};

// Typ karty wyprowadzony z SAK (uproszczony, pod HF/MIFARE).
enum class PiccType : uint8_t {
  Unknown, MifareClassic1K, MifareClassic4K, MifareMini,
  MifareUltralight, Ntag, MifareDesfire, Iso14443_4
};

const char* piccTypeName(PiccType t);

class Mfrc522 {
 public:
  // Inicjalizacja na współdzielonej szynie Wire (ADV Port A: SDA=G2/GPIO2, SCL=G1/GPIO1;
  // ta sama Wire co klawiatura TCA8418). addr domyślnie 0x28 (WS1850S).
  bool begin(uint8_t i2cAddr = 0x28, int sda = 2, int scl = 1);

  // Czy chip odpowiada (odczyt VersionReg != 0x00/0xFF). Do detekcji sprzętu.
  bool present();
  uint8_t version();

  // Nieniszczący test obecności: ACK adresu na istniejącej szynie + odczyt VersionReg.
  // ZERO zapisów rejestrów — bezpieczne do autodetekcji w menu (nie rusza magistrali).
  bool probe();
  void setAddr(uint8_t a) { addr_ = a; }

  void antennaOn();
  void antennaOff();

  // Wykryj i wybierz kartę (REQA + anticollision + select). true = karta wybrana.
  bool readCard(RfidUid& out);

  // Czy w polu jest NOWA karta (REQA) — szybki polling bez pełnego select.
  bool isNewCardPresent();

  PiccType piccType(uint8_t sak) const;

  void haltA();            // HLTA + wyłącz szyfr (po operacji na karcie)

  // --- MIFARE Classic (iteracja B). Crypto1 realizuje CHIP (komenda MFAuthent) ---
  bool wakeCard(RfidUid& out);                 // WUPA + select (budzi uśpioną kartę)
  // keyType: 0x60 = Key A, 0x61 = Key B. block = adres bloku (auth dot. całego sektora).
  bool authenticate(uint8_t keyType, uint8_t block, const uint8_t key[6], const RfidUid& uid);
  bool readBlock(uint8_t block, uint8_t out[16]);
  void stopCrypto();                            // wyłącz MFCrypto1On

  // NTAG / Ultralight EV1: GET_VERSION (0x60) -> 8 bajtów (identyfikacja pojemności).
  bool getVersion(uint8_t out[8]);

  // --- Zapis / magic card (DESTRUKCYJNE). gen1a: backdoor bez auth ---
  bool magicUnlockGen1a();                      // true = karta magic gen1a (backdoor OK)
  bool writeBlock(uint8_t block, const uint8_t data[16]);  // MIFARE WRITE (0xA0) — po auth lub backdoor

  // --- magic gen3 / gen4 (APDU). Karta musi być wybrana (readCard/wakeCard) ---
  bool transceiveApdu(const uint8_t* tx, uint8_t txLen, uint8_t* rx, uint8_t* rxLen);  // +CRC_A
  bool magicGen3WriteBlock0(const uint8_t b0[16]);          // gen3: 90 F0 CC CC 10 <16B>
  bool magicGen4Probe(const uint8_t pwd[4]);                // gen4 UMC: CF <pwd> C6 (detekcja)
  bool magicGen4WriteBlock(const uint8_t pwd[4], uint8_t blk, const uint8_t data[16]); // CF <pwd> CD
  // Zapis bloku 0 próbując kolejno gen1a -> gen2 -> gen4 -> gen3. *genOut = wykryta gen.
  bool magicWriteBlock0(const uint8_t b0[16], const uint8_t key[6], const char** genOut);

  // --- niskopoziomowe (publiczne, przydadzą się w iteracji B: auth/read/write) ---
  void writeReg(uint8_t reg, uint8_t val);
  void writeReg(uint8_t reg, const uint8_t* vals, uint8_t n);
  uint8_t readReg(uint8_t reg);
  void readReg(uint8_t reg, uint8_t count, uint8_t* out, uint8_t rxAlign = 0);
  void setBitMask(uint8_t reg, uint8_t mask);
  void clearBitMask(uint8_t reg, uint8_t mask);

 private:
  uint8_t addr_ = 0x28;
  bool ok_ = false;

  // status zwracany przez transceive
  enum St : uint8_t { OK = 0, ERR, COLLISION, TIMEOUT, NO_ROOM, CRC_ERR };

  St calcCrc(const uint8_t* data, uint8_t len, uint8_t* out);
  St transceive(const uint8_t* send, uint8_t sendLen, uint8_t* back, uint8_t* backLen,
                uint8_t* validBits = nullptr, uint8_t rxAlign = 0, bool checkCrc = false);
  St communicate(uint8_t cmd, uint8_t waitIrq, const uint8_t* send, uint8_t sendLen,
                 uint8_t* back, uint8_t* backLen, uint8_t* validBits,
                 uint8_t rxAlign, bool checkCrc);
  St requestA(uint8_t* bufferATQA, uint8_t* bufferSize);
  St reqaOrWupa(uint8_t command, uint8_t* bufferATQA, uint8_t* bufferSize);
  St select(RfidUid& uid);
  St mifareTransceive(const uint8_t* data, uint8_t len);   // +CRC, oczekuje 4-bit ACK (0x0A)
};

}  // namespace boruta
