#include "core/i18n.h"

#include <cstring>

namespace boruta {

static int g_lang = LANG_EN;   // domyślnie EN

void setLang(int l) { g_lang = (l == LANG_PL) ? LANG_PL : LANG_EN; }
int  lang() { return g_lang; }
const char* langName(int l) { return l == LANG_PL ? "PL" : "EN"; }

// Mapa: klucz (dotychczasowy napis) -> {EN, PL}. Tylko stringi wymagające tłumaczenia;
// reszta zwraca się bez zmian. PL używa UTF-8 (polskie znaki rysuje ui::drawAuto:
// bazowa litera Font0 + diakrytyk, rozmiar 1:1 z resztą tekstu).
struct Tr { const char* key; const char* en; const char* pl; };
static const Tr kMap[] = {
  // --- menu główne ---
  {"Ataki",              "Attacks",            "Ataki"},
  {"Funkcje",            "Functions",          "Funkcje"},
  {"WiFi Dashboard",     "WiFi Dashboard",     "Panel WiFi"},
  {"BLE Dashboard",      "BLE Dashboard",      "Panel BLE"},
  {"File Manager (SD)",  "File Manager (SD)",  "Menedżer plików (SD)"},
  {"Modules",            "Modules",            "Moduły"},
  {"Ustawienia",         "Settings",           "Ustawienia"},
  // --- Modules: WiFi ---
  {"Skan AP + klienci",  "Scan AP + clients",  "Skan AP + klienci"},
  {"Klienci / PNL",      "Clients / PNL",      "Klienci / PNL"},
  {"Deauth (koszyk)",    "Deauth (basket)",    "Deauth (koszyk)"},
  {"Passive recon",      "Passive recon",      "Recon pasywny"},
  {"Active recon",       "Active recon",       "Recon aktywny"},
  {"Skan",               "Scan",               "Skan"},
  {"Spam pairing",       "Spam pairing",       "Spam parowania"},
  // --- Modules: RFID ---
  {"Skan / Odczyt",      "Scan / Read",        "Skan / Odczyt"},
  {"Klon -> magic",      "Clone -> magic",     "Klon -> magic"},
  {"Zapisz UID",         "Write UID",          "Zapisz UID"},
  {"Podglad dump",       "Dump viewer",        "Podgląd zrzutu"},
  {"Zapisane karty",     "Saved cards",        "Zapisane karty"},
  // --- Ustawienia ---
  {"Ogolne",             "General",            "Ogólne"},
  {"Motyw",              "Theme",              "Motyw"},
  {"Jezyk",              "Language",           "Język"},
  {"Beep na loot",       "Beep on loot",       "Beep na loot"},
  {"USB dysk (MSC)",     "USB disk (MSC)",     "Dysk USB (MSC)"},
  {"Nazwa Fake AP",      "Fake AP name",       "Nazwa Fake AP"},
  {"Portal FakeAP",      "FakeAP portal",      "Portal FakeAP"},
  {"Portal EvilTwin",    "EvilTwin portal",    "Portal EvilTwin"},
  {"Nazwa BadBLE",       "BadBLE name",        "Nazwa BadBLE"},
  // --- tytuły (pasek statusu) ---
  {"RFID / Skan",        "RFID / Scan",        "RFID / Skan"},
  {"RFID / Klon",        "RFID / Clone",       "RFID / Klon"},
  {"RFID / Zapis UID",   "RFID / Write UID",   "RFID / Zapis UID"},
  {"RFID / Podglad",     "RFID / Viewer",      "RFID / Podgląd"},
  {"Info / Odpowiedzialnosc", "Info / Responsibility", "Info / Odpowiedzialność"},
  // --- status (drawStatusWord) ---
  {"Przyloz karte...",         "Present a card...",     "Przyłóż kartę..."},
  {"Karta wykryta",            "Card detected",         "Karta wykryta"},
  {"Przyloz karte MIFARE...",  "Present MIFARE card...","Przyłóż kartę MIFARE..."},
  {"Przyloz NTAG/Ultralight...","Present NTAG/UL...",   "Przyłóż NTAG/Ultralight..."},
  {"Przyloz magic card...",    "Present magic card...", "Przyłóż magic card..."},
  {"Przyloz magic + [OK]",     "Present magic + [OK]",  "Przyłóż magic + [OK]"},
  {"Przyloz karte...",         "Present a card...",     "Przyłóż kartę..."},
  {"Nieobslugiwana karta",     "Unsupported card",      "Nieobsługiwana karta"},
  {"Nieobslugiwana",           "Unsupported",           "Nieobsługiwana"},
  {"ZRZUT...",                 "DUMP...",               "ZRZUT..."},
  {"GOTOWE",                   "DONE",                  "GOTOWE"},
  {"NADAJE",                   "SENDING",               "NADAJE"},
  {"zatrzymane",               "stopped",               "zatrzymane"},
  {"zatrzymany",               "stopped",               "zatrzymany"},
  {"AKTYWNY",                  "ACTIVE",                "AKTYWNY"},
  {"[OK] = WYZERUJ?",          "[OK] = WIPE?",          "[OK] = WYZERUJ?"},
  {"ZEROWANIE...",             "WIPING...",             "ZEROWANIE..."},
  {"KLONOWANIE...",            "CLONING...",            "KLONOWANIE..."},
  {"Blad",                     "Error",                 "Błąd"},
  // --- etykiety pól (drawField) ---
  {"Typ",        "Type",      "Typ"},
  {"Klucze",     "Keys",      "Klucze"},
  {"Sektor",     "Sector",    "Sektor"},
  {"Zlamane",    "Cracked",   "Złamane"},
  {"Cel",        "Target",    "Cel"},
  {"Cele",       "Targets",   "Cele"},
  {"Kanal",      "Channel",   "Kanał"},
  {"Klienci",    "Clients",   "Klienci"},
  {"Tryb",       "Mode",      "Tryb"},
  {"Strony",     "Pages",     "Strony"},
  {"Bajty",      "Bytes",     "Bajty"},
  {"Postep",     "Progress",  "Postęp"},
  {"Bloki",      "Blocks",    "Bloki"},
  {"Zrodlo",     "Source",    "Źródło"},
  {"Teraz",      "Now",       "Teraz"},
  {"Nowy UID",   "New UID",   "Nowy UID"},
  {"Zrobione",   "Done",      "Zrobione"},
  {"Ramki",      "Frames",    "Ramki"},
  {"Zlapane",    "Captured",  "Złapane"},
  {"Ost.",       "Last",      "Ost."},
  {"Czeka",      "Pending",   "Czeka"},
  {"Kodow",      "Codes",     "Kodów"},
  // --- wartości (drawField value) ---
  {"Nieznany",             "Unknown",             "Nieznany"},
  {"PASYWNY",              "PASSIVE",             "PASYWNY"},
  {"AGRESYWNY (deauth)",   "AGGRESSIVE (deauth)", "AGRESYWNY (deauth)"},
  // --- stopki / tagi menu (klucze-mnemoniki [H]andshake itp. zostają ENG w obu
  //     wersjach; PL bez ogonków bo stopka drukuje znak-po-znaku) ---
  {"[modul]",              "[module]",            "[modul]"},
  {"[wkrotce]",            "[soon]",              "[wkrotce]"},
  {"wkrotce",              "soon",                "wkrotce"},
  {"brak wymaganego modulu","required module missing","brak wymaganego modulu"},
  {"[;/.]Nawig|[OK]Wybor|[`]Wstecz", "[;/.]Nav|[OK]Select|[`]Back", "[;/.]Nawig|[OK]Wybor|[`]Wstecz"},
  {"[`]Wstecz",            "[`]Back",             "[`]Wstecz"},
  {"[`]Wstecz (stop)",     "[`]Back (stop)",      "[`]Wstecz (stop)"},
  {"[`]Wstecz (stop)  -> /loot", "[`]Back (stop)  -> /loot", "[`]Wstecz (stop)  -> /loot"},
  {"[`]Wstecz  -> /loot",  "[`]Back  -> /loot",   "[`]Wstecz  -> /loot"},
  {"[`]Wstecz [;/.]Przew -> /loot", "[`]Back [;/.]Scroll -> /loot", "[`]Wstecz [;/.]Przew -> /loot"},
  {"[`]Wstecz (rozlacz)",  "[`]Back (disconnect)","[`]Wstecz (rozlacz)"},
  {"[`]Przerwij",          "[`]Abort",            "[`]Przerwij"},
  {"[`]Przerwij  -> /loot","[`]Abort  -> /loot",  "[`]Przerwij  -> /loot"},
  {"[`]Anuluj",            "[`]Cancel",           "[`]Anuluj"},
  {"[`]Anuluj|[OK]WYZERUJ","[`]Cancel|[OK]WIPE",  "[`]Anuluj|[OK]WYZERUJ"},
  {"[`]Anuluj|[Enter]Zapisz|wpisz tekst", "[`]Cancel|[Enter]Save|type text", "[`]Anuluj|[Enter]Zapisz|wpisz tekst"},
  {"[`]Wstecz|[OK]Skanuj ponownie", "[`]Back|[OK]Rescan", "[`]Wstecz|[OK]Skanuj ponownie"},
  {"[`]Wstecz|[OK]Start/Stop", "[`]Back|[OK]Start/Stop", "[`]Wstecz|[OK]Start/Stop"},
  {"[`]Wstecz|[OK]Start/Stop|[S]Loot", "[`]Back|[OK]Start/Stop|[S]Loot", "[`]Wstecz|[OK]Start/Stop|[S]Loot"},
  {"[`]Wstecz|[OK]Stop",   "[`]Back|[OK]Stop",    "[`]Wstecz|[OK]Stop"},
  {"[`]Wstecz|[OK]Uruchom","[`]Back|[OK]Run",     "[`]Wstecz|[OK]Uruchom"},
  {"[`]Wstecz|[OK]Uruchom|[L]ayout", "[`]Back|[OK]Run|[L]ayout", "[`]Wstecz|[OK]Uruchom|[L]ayout"},
  {"[`]Wstecz|[OK]Nowy",   "[`]Back|[OK]New",     "[`]Wstecz|[OK]Nowy"},
  {"[`]Wstecz|[OK]Klonuj", "[`]Back|[OK]Clone",   "[`]Wstecz|[OK]Klonuj"},
  {"[`]Wstecz|[OK]Klienci|[spc]Cel", "[`]Back|[OK]Clients|[spc]Target", "[`]Wstecz|[OK]Klienci|[spc]Cel"},
  {"[`]Wstecz|[OK]GATT|[S]poof", "[`]Back|[OK]GATT|[S]poof", "[`]Wstecz|[OK]GATT|[S]poof"},
  {"[`]Wstecz|[OK]GATT|[S]poof|[X]DoS", "[`]Back|[OK]GATT|[S]poof|[X]DoS", "[`]Wstecz|[OK]GATT|[S]poof|[X]DoS"},
  {"[`]Wstecz|[OK]Polacz  (*=zabezp. +=zapis)", "[`]Back|[OK]Connect  (*=secured +=saved)", "[`]Wstecz|[OK]Polacz  (*=zabezp. +=zapis)"},
  {"[`]Wstecz|[R]Reset",   "[`]Back|[R]Reset",    "[`]Wstecz|[R]Reset"},
  {"[`]Wstecz|[D]deauth [P]PMKID", "[`]Back|[D]deauth [P]PMKID", "[`]Wstecz|[D]deauth [P]PMKID"},
  {"[`]Wstecz|[,/./spc]Tryb", "[`]Back|[,/./spc]Mode", "[`]Wstecz|[,/./spc]Tryb"},
  {"[`]Wstecz|[Enter]Dalej|wpisz SSID", "[`]Back|[Enter]Next|type SSID", "[`]Wstecz|[Enter]Dalej|wpisz SSID"},
  {"[`]Wstecz|[Enter]Polacz|wpisz haslo", "[`]Back|[Enter]Connect|type password", "[`]Wstecz|[Enter]Polacz|wpisz haslo"},
  {"[`]Wstecz|[Enter]Zapisz|hex", "[`]Back|[Enter]Save|hex", "[`]Wstecz|[Enter]Zapisz|hex"},
  {"[,/.]Tryb|[OK]Start/Stop", "[,/.]Mode|[OK]Start/Stop", "[,/.]Tryb|[OK]Start/Stop"},
  {"[,]ASCII [.]HEX|[OK]Zapisz", "[,]ASCII [.]HEX|[OK]Save", "[,]ASCII [.]HEX|[OK]Zapisz"},
  {"[,]ASCII [.]HEX|[OK]Zapisz|[`]Anuluj", "[,]ASCII [.]HEX|[OK]Save|[`]Cancel", "[,]ASCII [.]HEX|[OK]Zapisz|[`]Anuluj"},
  {"OK otworz/wejdz  d usun  ` wyzej", "OK open/enter  d delete  ` up", "OK otworz/wejdz  d usun  ` wyzej"},
  {"OK/spacja start-stop  ` wstecz", "OK/space start-stop  ` back", "OK/spacja start-stop  ` wstecz"},
  {"Usunac? y = tak / inny = nie", "Delete? y = yes / other = no", "Usunac? y = tak / inny = nie"},
  {"` wstecz",             "` back",              "` wstecz"},
  // --- komunikaty/nagłówki w modułach (body, przez tr) ---
  {"(brak probe'ow)",      "(no probes)",         "(brak probe'ów)"},
  {"(niedostepne/parowanie?)", "(unavailable/pairing?)", "(niedostępne/parowanie?)"},
  {"(zle haslo / poza zasiegiem)", "(wrong password / out of range)", "(złe hasło / poza zasięgiem)"},
  {"Brak karty SD",        "No SD card",          "Brak karty SD"},
  {"Brak zaznaczonych celow.   ", "No targets selected.      ", "Brak zaznaczonych celów.   "},
  {"Czytnik niewykryty.       ", "Reader not detected.      ", "Czytnik niewykryty.       "},
  {"Sprawdz polaczenie Port A. ", "Check Port A connection.  ", "Sprawdź połączenie Port A. "},
  {"Wroc i zaznacz AP spacja.  ", "Go back, mark AP w/ space.", "Wróć i zaznacz AP spacją.  "},
  {"Zaznacz AP (spacja) w skanerze", "Mark AP (space) in scanner", "Zaznacz AP (spacja) w skanerze"},
  {"Skanowanie sieci...",  "Scanning networks...","Skanowanie sieci..."},
  {"Laczenie...",          "Connecting...",       "Łączenie..."},
  {"Zapisywanie...",       "Writing...",          "Zapisywanie..."},
  {"Nie polaczono",        "Not connected",       "Nie połączono"},
  {"ZAPIS! kasuje dane karty.", "WRITE! erases card data.", "ZAPIS! kasuje dane karty."},
  {"ZAPIS! tylko magic gen1a.", "WRITE! magic gen1a only.", "ZAPIS! tylko magic gen1a."},
  {"ZAPIS! magic gen1-4.",  "WRITE! magic gen1-4.", "ZAPIS! magic gen1-4."},
  {"WS1850S na I2C 0x28 (Grove)", "WS1850S on I2C 0x28 (Grove)", "WS1850S na I2C 0x28 (Grove)"},
  {"Siec",                 "Net",                 "Sieć"},
  {"Hosty",                "Hosts",               "Hosty"},
  {"Pakiety",              "Packets",             "Pakiety"},
  {"Uslugi",               "Services",            "Usługi"},
  {"Wart.",                "Val.",                "Wart."},
  {"z listy AP",           "from AP list",        "z listy AP"},
  {";/. nawig  OK szczeg  ` wstecz", ";/. nav  OK details  ` back", ";/. nawig  OK szczeg  ` wstecz"},
  {";/. nawig  OK=zapis(W)  ` wstecz", ";/. nav  OK=save(W)  ` back", ";/. nawig  OK=zapis(W)  ` wstecz"},
  {"[;/.]Nawig|[OK]Write|[S]Loot|[`]Wstecz", "[;/.]Nav|[OK]Write|[S]Loot|[`]Back", "[;/.]Nawig|[OK]Write|[S]Loot|[`]Wstecz"},
  {"Narzedzia / SD",       "Tools / SD",          "Narzędzia / SD"},
  // --- tytuły modułów z polskim słowem (status bar; PL z ogonkami, drawAuto 1:1) ---
  {"WiFi / Skan",          "WiFi / Scan",         "WiFi / Skan"},
  {"WiFi / Szczegoly",     "WiFi / Details",      "WiFi / Szczegóły"},
  {"WiFi / Klienci",       "WiFi / Clients",      "WiFi / Klienci"},
  {"WiFi / Klient",        "WiFi / Client",       "WiFi / Klient"},
  {"BLE / Skan",           "BLE / Scan",          "BLE / Skan"},
  {"BLE / Urzadzenie",     "BLE / Device",        "BLE / Urządzenie"},
  {"BadUSB / Uruchamianie","BadUSB / Running",    "BadUSB / Uruchamianie"},
  {"Odpowiedzialne uzycie","Responsible use",     "Odpowiedzialne użycie"},
  // --- BadUSB ekran run ---
  {"WYSYLAM...",           "SENDING...",          "Wysyłam..."},
  {"Linia",                "Line",                "Linia"},
  {"Marka",                "Brand",               "Marka"},
  {"gotowe",               "done",                "gotowe"},
  {"(nie-ASCII zalezy od hosta)", "(non-ASCII depends on host)", "(nie-ASCII zalezy od hosta)"},
  {"(losowy)",             "(random)",            "(losowy)"},
  {"(nieznany)",           "(unknown)",           "(nieznany)"},
  // --- BLE: szczegóły urządzenia + ataki ---
  {"Nazwa",                "Name",                "Nazwa"},
  {"Producent",            "Vendor",              "Producent"},
  {"Tracker",              "Tracker",             "Tracker"},
  {"(brak)",               "(none)",              "(brak)"},
  {"Proby",                "Tries",               "Próby"},
  {"Polaczenia",           "Connections",         "Połączenia"},
  {"Dane (zapisy)",        "Data (writes)",       "Dane (zapisy)"},
  {"KLIENT POLACZONY",     "CLIENT CONNECTED",    "KLIENT POŁĄCZONY"},
  {"Spoof (nazwa+dane)",   "Spoof (name+data)",   "Spoof (nazwa+dane)"},
  {"Spoof (nazwa)",        "Spoof (name)",        "Spoof (nazwa)"},
  {"DoS (connect flood)",  "DoS (connect flood)", "DoS (connect flood)"},
  // --- USB / Przeglądarka SD / BadUSB recon ---
  {"Przegladarka SD",      "SD Viewer",           "Przeglądarka SD"},
  {"(brak SD)",            "(no SD)",             "(brak SD)"},
  {"Brak SD - recon wymaga karty", "No SD - recon needs a card", "Brak SD - recon wymaga karty"},
  {"[M]dysk: ON (SD na hoscie)", "[M]disk: ON (SD on host)", "[M]dysk: ON (SD na hoscie)"},
  {"[M]dysk: off",         "[M]disk: off",        "[M]dysk: off"},
  {"(restart)",            "(reboot)",            "(restart)"},
  {"SD Viewer ON - wylacz i zrestartuj", "SD Viewer ON - disable & reboot", "SD Viewer ON - wylacz i zrestartuj"},
  {"Czekam na host...",    "Waiting for host...", "Czekam na host..."},
  {"Output: SD (BORUTA)",  "Output: SD (BORUTA)", "Output: SD (BORUTA)"},
  {"Output: brak - SD Viewer OFF", "Output: none - SD Viewer OFF", "Output: brak - SD Viewer OFF"},
};
static const int kMapN = (int)(sizeof(kMap) / sizeof(kMap[0]));

const char* tr(const char* key) {
  if (!key) return "";
  for (int i = 0; i < kMapN; ++i) {
    if (strcmp(kMap[i].key, key) == 0)
      return g_lang == LANG_PL ? kMap[i].pl : kMap[i].en;
  }
  return key;   // brak w mapie -> bez zmian
}

}  // namespace boruta
