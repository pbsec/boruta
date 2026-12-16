// Oui.h — producent po prefiksie MAC. Źródło: wbudowana tablica w flash
// (util/oui_table.h) — działa zawsze, bez SD. Lokalnie administrowany MAC -> "(losowy)".
#pragma once

#include <Arduino.h>

namespace boruta {
namespace oui {

const char* lookup(const uint8_t* mac);   // wskaźnik stały (literał z flash)

}  // namespace oui
}  // namespace boruta
