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

const int TEXT_HEIGHT = 3 * 13 + 2;  // three lines of uiFontSmall, 1 px apart

}  // namespace

void fmPanelBuild(lv_obj_t *p, RdsPanel &r, bool v) {
  int width = v ? 240 : 320;
  int stereoW = v ? 50 : 58, syncW = v ? 40 : 50;
  int stereoX = width - 2 - stereoW, syncX = stereoX - 4 - syncW;
  r.name = uiLabel(p, uiFontKey, UI_WHITE, 2, 13, syncX - 6);
  r.sync = uiBadge(p, syncX, 0, syncW, 16, UI_BADGE_GREY);
  r.stereo = uiBadge(p, stereoX, 0, stereoW, 16, UI_RED);
  // The panel is 93 px high (the badges start at 94): name, three lines of radio text, two rows of fields. The y of
  // uiLabel is the baseline of the first line.
  r.text = uiLabel(p, uiFontSmall, UI_WHITE, 2, 28, width - 4);
  lv_obj_set_style_text_line_space(r.text, 1, 0);
  lv_obj_set_height(r.text, TEXT_HEIGHT);
  // two columns of captions and values; the longest PTY name ends before "PI" in portrait too
  int x = v ? 172 : 200;
  uiLabel(p, uiFontSmall, UI_GREY, 2, 75, 32, UI_LEFT, "PTY");
  uiLabel(p, uiFontSmall, UI_GREY, 2, 88, 32, UI_LEFT, "TIME");
  uiLabel(p, uiFontSmall, UI_GREY, x - 17, 75, 13, UI_RIGHT, "PI");
  uiLabel(p, uiFontSmall, UI_GREY, x - 38, 88, 34, UI_RIGHT, "DATE");
  r.programType = uiLabel(p, uiFontSmall, UI_WHITE, 38, 75, 106);
  r.clock = uiLabel(p, uiFontSmall, UI_WHITE, 38, 88, 40);
  r.pi = uiLabel(p, uiFontSmall, UI_WHITE, x, 75, 66);
  r.date = uiLabel(p, uiFontSmall, UI_WHITE, x, 88, 66);
}

void fmPanelUpdate(RdsPanel &r, const UiState &s) {
  // RDS switched off in SETUP: the screen says so, and shows no data from it
  bool isOn = s.isRdsEnabled;
  uiSetText(r.name, isOn && s.rdsName[0] ? s.rdsName : "--");
  uiSetText(r.sync, "SYNC");
  uiSetBg(r.sync, isOn && s.isRdsSynced ? UI_BADGE : UI_BADGE_GREY);
  uiSetText(r.stereo, s.isStereo ? "STEREO" : "MONO");
  const char *radioText = !isOn ? "RDS OFF" : s.rdsText[0] ? s.rdsText : "--";
  if (strcmp(lv_label_get_text(r.text), radioText)) {
    // a text that needs more lines than the box holds scrolls on one line instead of losing its end
    lv_point_t size;
    lv_text_get_size(&size, radioText, &uiFontSmall, 0, 1, lv_obj_get_style_width(r.text, LV_PART_MAIN), LV_TEXT_FLAG_NONE);
    lv_label_set_long_mode(r.text, size.y > TEXT_HEIGHT ? LV_LABEL_LONG_MODE_SCROLL_CIRCULAR : LV_LABEL_LONG_MODE_WRAP);
    lv_label_set_text(r.text, radioText);
  }
  // the PTY code is 5 bits; 0 is "no programme type given"
  uiSetText(r.programType, isOn && s.rdsProgramType ? PTY_NAMES[s.rdsProgramType & 31] : "--");
  char pi[8] = "--";
  if (isOn && s.rdsPi) snprintf(pi, sizeof(pi), "%04X", s.rdsPi);
  uiSetText(r.pi, pi);
  uiSetText(r.clock, isOn && s.rdsClock[0] ? s.rdsClock : "--");
  uiSetText(r.date, isOn && s.rdsDate[0] ? s.rdsDate : "--");
}
