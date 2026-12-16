// Ui.h — wspólne prymitywy rysowania (pasek stanu, lista z przewijaniem, stopka).
#pragma once

#include <Arduino.h>
#include <M5GFX.h>

#include <functional>

#include "ui/Theme.h"

namespace boruta {
namespace ui {

// Pasek stanu u góry: tytuł + bateria + wskaźnik SD.
void drawStatusBar(M5GFX& g, const char* title, bool sdOk, int batt, bool charging);

// Stopka z podpowiedziami klawiszy, np. ";/. nawig  OK wybór  ` wstecz".
void drawFooter(M5GFX& g, const char* hint);

// Stopka w formacie skrótów: "[`]Wstecz|[OK]Wybor|[D]eauth" — klawisze w [ ] są
// wyróżnione kolorem akcentu, '|' rozdziela pozycje. Jedna linia.
void drawKeyHints(M5GFX& g, const char* spec);

// Dwuliniowy wariant (dla widoków z wieloma akcjami, np. skaner WiFi).
void drawKeyHints2(M5GFX& g, const char* line1, const char* line2);

// --- Anty-migotanie: rysowanie „w miejscu" dla widoków statusowych ---
// Zamiast czyścić cały obszar fillRect co klatkę (czarny błysk), rysujemy tekst
// nieprzezroczyście (z tłem) i dopychamy spacjami, by skasować dłuższy poprzedni.
// Ekran jest i tak czyszczony raz przy wejściu do modułu (ModuleManager).

// Wiersz „label   value" (label szary, value w kolorze). padTo = do ilu znaków
// dopchać value spacjami (kasuje stary tekst).
void drawField(M5GFX& g, int y, const char* label, const String& value,
               uint16_t valColor = theme::FG, int valX = 74, int padTo = 24);

// Pojedyncze słowo statusu (np. „NADAJE") — opaque, dopchane spacjami.
void drawStatusWord(M5GFX& g, int y, const char* text, uint16_t color, int padTo = 14);

// Rysuje napis Font0 (6x8) ze stałym slotem 6px; polskie znaki = bazowa litera
// Font0 + diakrytyk dorysowany w kolorze `fg` (1:1 rozmiar z czystym ASCII).
// fg MUSI być tym samym kolorem co ustawiony setTextColor (do diakrytyków).
void drawAuto(M5GFX& g, const char* s, int x, int y, uint16_t fg);

// Anty-residue dla widoków o ZMIENNYM układzie (różny zestaw linii w różnych stanach):
// czyści obszar treści RAZ, gdy `sig` różni się od `lastSig` (i aktualizuje lastSig).
// Bez per-frame fillRect -> brak migotania, a przy zmianie stanu brak „duchów".
void clearOnChange(M5GFX& g, int sig, int& lastSig);

// Lista z przewijaniem. Obszar między paskiem a stopką.
// count         — liczba pozycji
// selected      — podświetlony indeks
// rowRenderer   — rysuje pojedynczy wiersz: (g, index, x, y, w, h, isSelected)
// bottomReserve — ile pikseli zarezerwować na dole (domyślnie 1 linia stopki)
void drawList(M5GFX& g, int count, int selected,
              std::function<void(M5GFX&, int, int, int, int, int, bool)> rowRenderer,
              int bottomReserve = theme::FOOTER_H);

// Pomocniczo: utrzymuje "selected" w zakresie i przelicza okno przewijania.
int clampSelection(int selected, int count);

}  // namespace ui
}  // namespace boruta
