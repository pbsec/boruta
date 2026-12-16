#include "core/StaCreds.h"

#include <Preferences.h>

#include "boruta_config.h"

namespace boruta {

static const char* kNs = "stacreds";

void StaCreds::begin() {
  if (loaded_) return;
  loaded_ = true;
  Preferences p;
  p.begin(kNs, /*readOnly=*/true);
  String blob = p.getString("db", "");
  p.end();

  // Parsuj linie "ssid\tpsk".
  int start = 0;
  for (int i = 0; i <= (int)blob.length(); ++i) {
    if (i == (int)blob.length() || blob[i] == '\n') {
      String ln = blob.substring(start, i);
      int tab = ln.indexOf('\t');
      if (tab > 0) items_.push_back({ln.substring(0, tab), ln.substring(tab + 1)});
      start = i + 1;
    }
  }
}

String StaCreds::get(const String& ssid) {
  begin();
  for (auto& c : items_) if (c.ssid == ssid) return c.psk;
  return "";
}

void StaCreds::put(const String& ssid, const String& psk) {
  begin();
  if (ssid.isEmpty()) return;
  for (auto& c : items_) {
    if (c.ssid == ssid) { c.psk = psk; save(); return; }
  }
  if (items_.size() >= 16) items_.erase(items_.begin());   // limit — usuń najstarszy
  items_.push_back({ssid, psk});
  save();
}

void StaCreds::forget(const String& ssid) {
  begin();
  for (size_t i = 0; i < items_.size(); ++i) {
    if (items_[i].ssid == ssid) { items_.erase(items_.begin() + i); save(); return; }
  }
}

void StaCreds::save() {
  String blob;
  for (auto& c : items_) {
    // pomijamy wpisy ze znakami rozdzielającymi w SSID (bezpieczeństwo formatu)
    if (c.ssid.indexOf('\t') >= 0 || c.ssid.indexOf('\n') >= 0) continue;
    blob += c.ssid; blob += '\t'; blob += c.psk; blob += '\n';
    if (blob.length() > 3500) break;                 // margines dla NVS
  }
  Preferences p;
  p.begin(kNs, /*readOnly=*/false);
  p.putString("db", blob);
  p.end();
}

}  // namespace boruta
