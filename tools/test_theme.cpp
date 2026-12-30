// Contrast of the LIGHT theme (WCAG 2.1 relative luminance) on the RGB565 colours shown, for the pairs the screens use.
//   g++ -Wall -I include tools/test_theme.cpp -o /tmp/tth && /tmp/tth

#include <cmath>
#include <cstdio>
#include "ui_theme.h"

static double channel(int value) {
  double c = value / 255.0;
  return c <= 0.04045 ? c / 12.92 : pow((c + 0.055) / 1.055, 2.4);
}

static double luminance(uint16_t c) {  // expanded as uiColor() does
  int r = c >> 11, g = c >> 5 & 63, b = c & 31;
  return 0.2126 * channel(r << 3 | r >> 2) + 0.7152 * channel(g << 2 | g >> 4) + 0.0722 * channel(b << 3 | b >> 2);
}

static double contrast(uint16_t a, uint16_t b) {
  double x = luminance(a), y = luminance(b);
  return x > y ? (x + 0.05) / (y + 0.05) : (y + 0.05) / (x + 0.05);
}

struct Pair {
  const char *fgName;
  uint16_t UiPalette::*fg;
  const char *bgName;
  uint16_t UiPalette::*bg;
  double minimum;  // 4.5 text, 3 large text and marks
};
#define P(fg, bg, minimum) {#fg, &UiPalette::fg, #bg, &UiPalette::bg, minimum}

static const Pair PAIRS[] = {
  // text
  P(white, bg, 4.5), P(white, keyTop, 4.5), P(white, keyMid, 4.5), P(white, keyBot, 4.5), P(white, pressTop, 4.5),
  P(white, pressBot, 4.5), P(white, winBg, 4.5), P(white, popBg, 4.5), P(white, popTitle, 4.5), P(white, rowSel, 4.5),
  P(white, dxBox, 4.5),
  P(accent, bg, 4.5), P(accent, keyTop, 4.5), P(accent, keyMid, 4.5), P(accent, keyBot, 4.5), P(accent, pressTop, 4.5),
  P(accent, pressBot, 4.5), P(accent, winBg, 4.5), P(accent, popBg, 4.5), P(accent, popTitle, 4.5),
  P(accent, rowSel, 4.5),
  P(blue, bg, 4.5), P(blue, keyTop, 4.5), P(blue, keyBot, 4.5), P(blue, pressTop, 4.5), P(blue, pressBot, 4.5),
  P(grey, bg, 4.5), P(grey, winBg, 4.5), P(warn, bg, 4.5), P(red, bg, 4.5), P(red, popBg, 4.5),
  P(onFill, badge, 4.5), P(onFill, badgeGrey, 4.5), P(onFill, red, 4.5), P(onFill, popSel, 4.5),
  P(onFill, dxBadge, 4.5), P(popKeyText, popKeyTop, 4.5), P(popKeyText, popKeyBot, 4.5), P(tabSelText, tabSel, 4.5),
  P(scaleHi, bg, 4.5), P(dxRed, bg, 4.5), P(dxBlue, bg, 4.5), P(dxHi, bg, 4.5), P(dxCyan, bg, 4.5),
  P(dxCaption, dxBox, 4.5),
  // marks and frames
  P(meter, bg, 3), P(meterEnd, bg, 3), P(specLo, bg, 3), P(specMid, bg, 3), P(specHi, bg, 3), P(red, popTitle, 3),
  P(white, filterTop, 3), P(white, filterBot, 3), P(accent, filterTop, 3), P(accent, filterBot, 3),
  P(winEdge, bg, 3), P(winEdge, winBg, 3), P(popEdge, popBg, 3), P(popSel, popBg, 3), P(popSelEdge, popBg, 3),
  P(tabSel, winBg, 3), P(dim, bg, 3), P(dim, winBg, 3), P(cwLed, bg, 3),
  // a blocked key: inactive, so WCAG asks nothing; kept legible
  P(dim, keyTop, 2.5), P(dim, keyBot, 2.5),
};

int main() {
  const UiPalette &light = UI_PALETTES[THEME_LIGHT];
  int failures = 0;
  for (const Pair &pair : PAIRS) {
    double ratio = contrast(light.*pair.fg, light.*pair.bg);
    bool isGood = ratio >= pair.minimum;
    failures += !isGood;
    printf("%-10s on %-10s %5.2f  (>= %.1f) %s\n", pair.fgName, pair.bgName, ratio, pair.minimum, isGood ? "" : "FAIL");
  }
  // close light colours band in RGB565: every gradient is flat
  bool isFlat = light.keyTop == light.keyBot && light.pressTop == light.pressBot &&
                light.popKeyTop == light.popKeyBot && light.filterTop == light.filterBot;
  failures += !isFlat;
  if (!isFlat) printf("a gradient is not flat FAIL\n");
  printf("%d pairs, %d failures\n", int(sizeof(PAIRS) / sizeof(PAIRS[0])), failures);
  return failures != 0;
}
