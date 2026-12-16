// i18n.h — prosta lokalizacja EN/PL. tr(key) zwraca napis w bieżącym języku; klucz to
// dotychczasowy string w kodzie, a mapa daje wersje EN i PL (z polskimi znakami, UTF-8).
// Domyślnie EN. Nieznalezione klucze zwracają się bez zmian.
#pragma once

namespace boruta {

enum Lang : int { LANG_EN = 0, LANG_PL = 1 };

void setLang(int l);
int  lang();
const char* langName(int l);

const char* tr(const char* key);   // -> EN lub PL wg bieżącego języka (fallback: key)

}  // namespace boruta
