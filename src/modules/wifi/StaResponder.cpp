#include "modules/wifi/StaResponder.h"

#include <WiFi.h>

#include "boruta_config.h"
#include "ui/Theme.h"
#include "ui/Ui.h"

namespace boruta {

void StaResponder::onConnected()  { ntlm_.begin(WiFi.localIP()); }   // poisoning naszym IP STA
void StaResponder::onDisconnected() { ntlm_.stop(); }
void StaResponder::runningTick(uint32_t) { ntlm_.pump(); }

void StaResponder::drawRunning(M5GFX& g) {
  const int top = theme::STATUS_H + 2;
  g.setTextDatum(top_left);
  int y = top;
  auto line = [&](const char* l, const String& v, uint16_t c = theme::FG) {
    ui::drawField(g, y, l, v, c, 86); y += 12; };

  line("Siec", ssid_, theme::ACCENT);
  line("IP", WiFi.localIP().toString());
  line("Brama", WiFi.gatewayIP().toString());
  line("Zatrute", String((int)ntlm_.poisoned()), ntlm_.poisoned() ? theme::OK : theme::DIM);
  line("NetNTLMv2", String((int)ntlm_.hashes()), ntlm_.hashes() ? theme::OK : theme::DIM);
  if (ntlm_.lastUser().length()) line("User", ntlm_.lastUser(), theme::OK);

  g.setTextColor(theme::WARN, theme::BG);
  ui::drawKeyHints(g, "[`]Wstecz (rozlacz)");
}

}  // namespace boruta
