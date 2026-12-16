// SdBrowser.h — przeglądarka plików karty SD (nawigacja, rozmiar, usuwanie)
// + podgląd zawartości pliku (read-only) z przewijaniem, wyjście ESC.
#pragma once

#include <vector>

#include "core/Module.h"

namespace boruta {

class SdBrowser : public Module {
 public:
  // Opcjonalna ścieżka startowa — pozwala użyć przeglądarki jako „Zapisane karty"
  // (RFID) itp. bez duplikowania logiki: new SdBrowser("/boruta/rfid").
  explicit SdBrowser(const String& start = "/") : path_(start), root_(start) {}

  const char* title() const override { return "Narzedzia / SD"; }

  void onEnter() override;
  void handleKey(const InputEvent& ev) override;
  void draw(M5GFX& g) override;

 private:
  enum class Mode { List, View };
  struct Entry { String name; bool dir; uint32_t size; };

  void listDir();
  void cdInto(const String& name);
  void cdUp();
  String fullPath(const String& name) const;
  void openView(const String& name);     // wczytaj plik do podglądu (read-only)
  int  viewRows() const;                  // ile linii mieści się na ekranie
  void drawList(M5GFX& g);
  void drawView(M5GFX& g);

  String path_ = "/";
  String root_ = "/";                     // „podłoga" — wyjście z niej robi pop modułu
  std::vector<Entry> entries_;
  int selected_ = 0;
  bool confirmDelete_ = false;

  Mode mode_ = Mode::List;
  String viewName_;
  std::vector<String> viewLines_;         // zawinięte linie podglądu
  int  viewScroll_ = 0;
  bool viewTrunc_ = false;                // plik ucięty (za duży)
};

}  // namespace boruta
