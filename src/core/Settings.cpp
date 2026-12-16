#include "core/Settings.h"

#include <Preferences.h>

#include "boruta_config.h"
#include "core/i18n.h"
#include "ui/Theme.h"

namespace boruta {

void Settings::setTheme(int v) {
  if (v < 0 || v >= theme::TH_COUNT) v = 0;
  theme_ = v;
  theme::applyTheme(theme_);
  save();
}

void Settings::setLanguage(int v) {
  lang_ = (v == LANG_PL) ? LANG_PL : LANG_EN;
  setLang(lang_);
  save();
}

void Settings::begin() {
  if (loaded_) return;
  loaded_ = true;

  Preferences p;
  p.begin(BORUTA_NVS_NAMESPACE, /*readOnly=*/true);
  beepEnabled_ = p.getBool("beep", true);
  apName_         = p.getString("apname", "boruta-net");
  portalFakeAp_   = p.getString("pfake", "@generic");
  portalEvilTwin_ = p.getString("ptwin", "@wifi_pass");
  portalKarma_    = p.getString("pkarma", "@generic");
  bleName_        = p.getString("blename", "boruta-kb");
  usbMsc_         = p.getBool("usbmsc", false);
  theme_          = p.getInt("theme", 0);
  lang_           = p.getInt("lang", 0);
  accepted_       = p.getBool("accepted", false);
  p.end();
  theme::applyTheme(theme_);     // zastosuj motyw na boot
  setLang(lang_);                // zastosuj język na boot
  if (apName_.isEmpty()) apName_ = "boruta-net";
  if (portalFakeAp_.isEmpty()) portalFakeAp_ = "@generic";
  if (portalEvilTwin_.isEmpty()) portalEvilTwin_ = "@wifi_pass";
  if (portalKarma_.isEmpty()) portalKarma_ = "@generic";
  if (bleName_.isEmpty()) bleName_ = "boruta-kb";
}

void Settings::save() {
  Preferences p;
  p.begin(BORUTA_NVS_NAMESPACE, /*readOnly=*/false);
  p.putBool("beep", beepEnabled_);
  p.putString("apname", apName_);
  p.putString("pfake", portalFakeAp_);
  p.putString("ptwin", portalEvilTwin_);
  p.putString("pkarma", portalKarma_);
  p.putString("blename", bleName_);
  p.putBool("usbmsc", usbMsc_);
  p.putInt("theme", theme_);
  p.putInt("lang", lang_);
  p.putBool("accepted", accepted_);
  p.end();
}

}  // namespace boruta
