// The RDS readouts of the FM screen: the RSSI screen shows them in place of the S-meter. Everything is what the radio
// has received; "--" where nothing has been yet. The PTY names are the RDS table (EN 50067); the US RBDS table differs.

#include <Arduino.h>
#include "display_pages.h"

namespace {

const char *const PTY_NAMES[32] = {
  "None", "News", "Current affairs", "Information", "Sport", "Education", "Drama", "Culture",
  "Science", "Varied", "Pop music", "Rock music", "Easy listening", "Light classical", "Serious classical", "Other music",
  "Weather", "Finance", "Children's", "Social affairs", "Religion", "Phone-in", "Travel", "Leisure",
  "Jazz music", "Country music", "National music", "Oldies", "Folk music", "Documentary", "Alarm test", "Alarm",
};

}  // namespace

void fmPanelBuild(lv_obj_t *p, RdsPanel &r, bool v) {
  int width = v ? 240 : 320;
  int stereoW = v ? 50 : 58, syncW = v ? 40 : 50;
  int stereoX = width - 2 - stereoW, syncX = stereoX - 4 - syncW;
  r.name = uiLabel(p, uiFontKey, UI_WHITE, 2, 17, syncX - 6);
  r.sync = uiBadge(p, syncX, 0, syncW, 16, UI_BADGE_GREY);
  r.stereo = uiBadge(p, stereoX, 0, stereoW, 16, UI_RED);
  // three lines of the 6x8 font with 2 px between them: the radio text wraps, as on the main pages
  r.text = uiLabel(p, uiFontGlcd, UI_WHITE, 2, 22, width - 4);
  lv_label_set_long_mode(r.text, LV_LABEL_LONG_MODE_WRAP);
  lv_obj_set_style_text_line_space(r.text, 2, 0);
  lv_obj_set_height(r.text, 3 * 10);
  r.programType = uiLabel(p, uiFontSmall, UI_WHITE, 2, 62, width - 4);
  r.pi = uiLabel(p, uiFontSmall, UI_GREY, 2, 78, 70);
  r.clock = uiLabel(p, uiFontSmall, UI_WHITE, 76, 78, 64);
  r.date = uiLabel(p, uiFontSmall, UI_GREY, width - 98, 78, 96, UI_RIGHT);
}

void fmPanelUpdate(RdsPanel &r, const UiState &s) {
  // RDS switched off in SETUP: the screen says so, and shows no data from it
  bool isOn = s.isRdsEnabled;
  char text[24];
  uiSetText(r.name, isOn && s.rdsName[0] ? s.rdsName : "--");
  uiSetText(r.sync, "SYNC");
  uiSetBg(r.sync, isOn && s.isRdsSynced ? UI_BADGE : UI_BADGE_GREY);
  uiSetText(r.stereo, s.isStereo ? "STEREO" : "MONO");
  uiSetText(r.text, !isOn ? "RDS OFF" : s.rdsText[0] ? s.rdsText : "--");
  // the PTY code is 5 bits; 0 is "no programme type given"
  snprintf(text, sizeof(text), "PTY %s", isOn && s.rdsProgramType ? PTY_NAMES[s.rdsProgramType & 31] : "--");
  uiSetText(r.programType, text);
  if (isOn && s.rdsPi) snprintf(text, sizeof(text), "PI %04X", s.rdsPi);
  else strcpy(text, "PI --");
  uiSetText(r.pi, text);
  uiSetText(r.clock, isOn && s.rdsClock[0] ? s.rdsClock : "--");
  uiSetText(r.date, isOn && s.rdsDate[0] ? s.rdsDate : "--");
}
