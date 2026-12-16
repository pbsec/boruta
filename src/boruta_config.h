// boruta_config.h — globalna konfiguracja i stałe kompilacji
#pragma once

#define BORUTA_NAME        "boruta"
#define BORUTA_VERSION     "1.0.0"

// --- Ekran (Cardputer ADV: 240x135 landscape) ---
#define BORUTA_SCREEN_W    240
#define BORUTA_SCREEN_H    135

// --- Ścieżki na karcie SD ---
#define BORUTA_ROOT        "/boruta"
#define BORUTA_DIR_CONFIG  BORUTA_ROOT "/config"
#define BORUTA_DIR_LOOT    BORUTA_ROOT "/loot"       // sesje: handshakes, dumpy, poświadczenia
#define BORUTA_DIR_OUI     BORUTA_ROOT "/oui.csv"    // opcjonalna pełna baza OUI z SD

// --- Pierwsze uruchomienie / akceptacja odpowiedzialności ---
// Flaga w NVS; sekcja odpowiedzialności w module Info (nie twarde bramki per akcja).
#define BORUTA_NVS_NAMESPACE   "boruta"
#define BORUTA_NVS_ACCEPTED    "accepted"
