#include "ui_widgets.h"

#include "UiFreq.h"
#include "UiKey.h"
#include "UiLarge.h"
#include "UiSmall.h"
#include "smeter.h"

namespace {

const int FREQ_DIGIT_CELL = 29;
const int FREQ_DOT_CELL = 12;
const int SCOPE_GRID_PX = 30;

// Draws through a transient sprite so the update does not flicker; straight to the panel if RAM is short.
// With a palette the sprite is 4 bit and draw() must use palette indexes as colours.
template <typename Draw>
void buffered(TFT_eSPI &tft, int x, int y, int w, int h, uint16_t *palette, int colors, Draw draw) {
  TFT_eSprite sprite(&tft);
  if (palette) sprite.setColorDepth(4);
  if (sprite.createSprite(w, h)) {
    if (palette) sprite.createPalette(palette, colors);
    draw(sprite, 0, 0, palette != nullptr);
    sprite.pushSprite(x, y);
  } else {
    draw(tft, x, y, false);
  }
}

int advanceOf(const GFXfont &font, const char *text) {
  int width = 0;
  for (; *text; text++)
    if (*text >= font.first && *text <= font.last) width += font.glyph[*text - font.first].xAdvance;
  return width;
}

void glyphs(TFT_eSPI &gfx, const GFXfont &font, int x, int baseline, const char *text, uint16_t color,
            UiAlign align = UI_LEFT) {
  if (align == UI_CENTER) x -= advanceOf(font, text) / 2;
  if (align == UI_RIGHT) x -= advanceOf(font, text);
  gfx.setFreeFont(&font);
  for (; *text; text++) {
    if (*text < font.first || *text > font.last) continue;
    gfx.drawChar(x, baseline, *text, color, color, 1);
    x += font.glyph[*text - font.first].xAdvance;
  }
  gfx.setTextFont(1);  // the rest of the firmware expects the built-in font
}

void glcd(TFT_eSPI &gfx, int x, int y, const char *text, uint16_t color, uint16_t background, uint8_t datum = TL_DATUM) {
  gfx.setTextFont(1);
  gfx.setTextSize(1);
  gfx.setTextColor(color, background);
  gfx.setTextDatum(datum);
  gfx.drawString(text, x, y);
  gfx.setTextDatum(TL_DATUM);
}

// t: 0 = from, 255 = to
uint16_t blend(TFT_eSPI &tft, int t, uint16_t from, uint16_t to) {
  return tft.alphaBlend(constrain(t, 0, 255), to, from);
}

// Vertical gradient through up to three colours
void gradient(TFT_eSPI &gfx, int x, int y, int w, int h, uint16_t top, uint16_t middle, uint16_t bottom) {
  for (int row = 0; row < h; row++) {
    int t = row * 510 / (h > 1 ? h - 1 : 1);
    gfx.drawFastHLine(x, y + row, w, t <= 255 ? blend(gfx, t, top, middle) : blend(gfx, t - 255, middle, bottom));
  }
}

// Segments lit for a bar length, as in the original drawSMeter(): 9 up to S9, 6 above, then the end cap
constexpr int sMeterSegments(int barPixels) {
  int segments = 0, remaining = barPixels + 2;
  while (remaining > 11 && segments < 9) { remaining -= 12; segments++; }
  while (remaining > 15 && segments < 15) { remaining -= 16; segments++; }
  return segments == 15 && remaining > 4 ? 16 : segments;
}
static_assert(sMeterSegments(0) == 0 && sMeterSegments(108) == 9 && sMeterSegments(124) == 10 &&
              sMeterSegments(208) == 16, "S-meter segments");

}  // namespace

int uiTextWidth(const char *text, UiFont font) { return advanceOf(font == UI_FONT_KEY ? UiKey : UiSmall, text); }

void uiDrawText(TFT_eSPI &tft, int x, int baseline, const char *text, UiFont font, uint16_t color, UiAlign align) {
  glyphs(tft, font == UI_FONT_KEY ? UiKey : UiSmall, x, baseline, text, color, align);
}

void uiDrawInfo(TFT_eSPI &tft, int x, int baseline, int w, const char *text, uint16_t color) {
  uint16_t palette[] = {UI_BG, color};
  buffered(tft, x, baseline - 11, w, 15, palette, 2, [&](TFT_eSPI &gfx, int ox, int oy, bool indexed) {
    gfx.fillRect(ox, oy, w, 15, indexed ? 0 : UI_BG);
    glyphs(gfx, UiSmall, ox, oy + 11, text, indexed ? 1 : color);
  });
}

void uiDrawRadioText(TFT_eSPI &tft, int x, int y, int charsPerLine, int lines, const char *text) {
  char line[48];
  charsPerLine = min(charsPerLine, (int)sizeof(line) - 1);
  for (int i = 0; i < lines; i++, y += 10) {
    int length = uiWrapLength(text, charsPerLine);
    snprintf(line, sizeof(line), "%-*.*s", charsPerLine, length, text);  // padding erases the old line
    glcd(tft, x, y, line, UI_WHITE, UI_BG);
    text += length;
    while (*text == ' ') text++;
  }
}

void uiDrawFrequency(TFT_eSPI &tft, int x, int w, int rightX, int baseline, const char *text, uint16_t color,
                     int markFromRight) {
  uint16_t palette[] = {UI_BG, color, UI_ORANGE};
  int y = baseline - UI_FREQ_ASCENT;
  buffered(tft, x, y, w, UI_FREQ_HEIGHT, palette, 3, [&](TFT_eSPI &gfx, int ox, int oy, bool indexed) {
    gfx.fillRect(ox, oy, w, UI_FREQ_HEIGHT, indexed ? 0 : UI_BG);
    gfx.setFreeFont(&UiFreq);
    int cellX = ox + rightX - x;
    int length = strlen(text);
    for (int i = 0; i < length; i++) {
      char c = text[length - 1 - i];
      cellX -= c == '.' ? FREQ_DOT_CELL : FREQ_DIGIT_CELL;
      uint16_t ink = indexed ? 1 : color;
      if (c >= UiFreq.first && c <= UiFreq.last)
        gfx.drawChar(cellX - (c == '.'), oy + UI_FREQ_ASCENT, c, ink, ink, 1);
      if (i == markFromRight)
        gfx.fillRect(cellX + 2, oy + UI_FREQ_ASCENT + 1, FREQ_DIGIT_CELL - 4, 2, indexed ? 2 : UI_ORANGE);
    }
    gfx.setTextFont(1);
  });
}

void uiDrawBadge(TFT_eSPI &tft, int x, int y, int w, int h, const char *text, uint16_t background) {
  tft.fillRect(x, y, w, h, background);
  glyphs(tft, UiSmall, x + w / 2, y + h / 2 + 5, text, UI_WHITE, UI_CENTER);
}

void uiDrawKnobBox(TFT_eSPI &tft, int x, int y, const char *label) {
  tft.fillRect(x, y, 46, 15, UI_BG);
  tft.drawRect(x, y, 46, 15, UI_DIVIDER);
  glyphs(tft, UiSmall, x + 23, y + 12, label, UI_ORANGE, UI_CENTER);
}

void uiDrawBattery(TFT_eSPI &tft, int x, int y, const char *text, uint16_t color) {
  tft.fillRect(x, y, 49, 16, UI_BG);
  tft.drawRect(x, y, 46, 16, color);
  tft.fillRect(x + 46, y + 4, 3, 8, color);
  glyphs(tft, UiSmall, x + 23, y + 13, text, color, UI_CENTER);
}

void uiDrawSMeterScale(TFT_eSPI &tft, int x, int y) {
  char label[4];
  tft.fillRect(x + 2, y + 6, 236, 46, UI_BG);
  for (int i = 0; i < 10; i++) {
    tft.fillRect(x + 15 + i * 12, y + 24, 2, 8, UI_WHITE);
    snprintf(label, sizeof(label), "%d", i);
    glcd(tft, x + 14 + i * 12, y + 13, label, UI_WHITE, UI_BG);
  }
  for (int i = 1; i < 7; i++) {
    tft.fillRect(x + 123 + i * 16, y + 24, 3, 8, UI_SCALE_HI);
    if (i % 2) continue;
    snprintf(label, sizeof(label), "+%d", i * 10);
    glcd(tft, x + 117 + i * 16, y + 13, label, UI_SCALE_HI, UI_BG);
  }
  tft.fillRect(x + 15, y + 32, 112, 3, UI_WHITE);
  tft.fillRect(x + 127, y + 32, 100, 3, UI_SCALE_HI);
}

int uiDrawSMeter(TFT_eSPI &tft, int x, int y, int rssiDbuv, bool isVhf, int previousSegments) {
  int lit = sMeterSegments(sMeterBarPixels(rssiDbuv, isVhf));
  int first = previousSegments < 0 ? 0 : min(lit, previousSegments);
  int end = previousSegments < 0 ? 16 : max(lit, previousSegments);
  for (int i = first; i < end; i++) {
    int left = i == 0 ? 15 : i < 9 ? 20 + i * 12 : i < 15 ? 128 + (i - 9) * 16 : 224;
    int width = i == 0 ? 15 : i < 9 ? 10 : i < 15 ? 14 : 3;
    uint16_t color = i == 0 || i == 15 ? UI_RED : i < 9 ? UI_WHITE : UI_SCALE_HI;
    tft.fillRect(x + left, y + 38, width, 6, i < lit ? color : UI_BG);
  }
  return lit;
}

void uiDrawFilterShape(TFT_eSPI &tft, int x, int y, int w, int h, float edgeKHz, float axisKHz, UiSide side, int bfoHz,
                       const char *label) {
  buffered(tft, x, y, w, h, nullptr, 0, [&](TFT_eSPI &gfx, int ox, int oy, bool) {
    int base = oy + h - 10, top = oy + 6, centre = ox + w / 2;
    float pxPerKHz = (w / 2 - 6) / axisKHz;
    int edge = lroundf(min(edgeKHz, axisKHz) * pxPerKHz);
    gfx.fillRect(ox, oy, w, h, UI_BG);
    if (edgeKHz > 0) {
      int low = side == UI_SIDE_UPPER ? centre + 2 : centre - edge - (side == UI_SIDE_LOWER);
      int high = side == UI_SIDE_LOWER ? centre - 2 : centre + edge + (side == UI_SIDE_UPPER);
      for (int row = top; row < base; row++) {
        int inset = (10 * (base - row) + (base - top)) / (2 * (base - top));  // rounded 0..5
        gfx.drawFastHLine(low - 5 + inset, row, high - low + 10 - 2 * inset,
                          blend(gfx, (row - top) * 255 / (base - top), UI_FILTER_TOP, UI_FILTER_BOT));
      }
      gfx.drawLine(ox + 2, base, low - 5, base, UI_WHITE);
      gfx.drawLine(low - 5, base, low, top, UI_WHITE);
      gfx.drawLine(low, top, high, top, UI_WHITE);
      gfx.drawLine(high, top, high + 5, base, UI_WHITE);
      gfx.drawLine(high + 5, base, ox + w - 3, base, UI_WHITE);
    } else {
      gfx.drawFastHLine(ox + 2, base, w - 4, UI_WHITE);
    }
    if (bfoHz != UI_NO_BFO) {
      int mark = centre + lroundf(constrain(bfoHz / 1000.0f, -axisKHz, axisKHz) * pxPerKHz);
      gfx.drawLine(mark - 2, top, mark, base, UI_ORANGE);
      gfx.drawLine(mark + 2, top, mark, base, UI_ORANGE);
    }
    glcd(gfx, ox + w / 2, base + 2, label, UI_BLUE, UI_BG, TC_DATUM);
  });
}

void uiDrawKey(TFT_eSPI &tft, int x, int y, int w, int h, const char *label, const char *value, UiKeyState state) {
  buffered(tft, x, y, w, h, nullptr, 0, [&](TFT_eSPI &gfx, int ox, int oy, bool) {
    gfx.drawRect(ox, oy, w, h, UI_BG);
    if (state == UI_KEY_PRESSED)
      gradient(gfx, ox + 1, oy + 1, w - 2, h - 2, UI_PRESS_TOP, blend(gfx, 128, UI_PRESS_TOP, UI_PRESS_BOT), UI_PRESS_BOT);
    else
      gradient(gfx, ox + 1, oy + 1, w - 2, h - 2, UI_KEY_TOP, UI_KEY_MID, UI_KEY_BOT);
    gfx.drawFastVLine(ox + w - 1, oy + 3, h - 6, UI_DIVIDER);
    if (state == UI_KEY_ENCODER) gfx.drawRect(ox + 2, oy + 2, w - 4, h - 4, UI_ORANGE);

    uint16_t text = state == UI_KEY_BLOCKED ? UI_DIM
                    : state == UI_KEY_ENCODER ? UI_ORANGE
                    : state == UI_KEY_ON ? UI_BLUE
                                         : UI_WHITE;
    int centre = ox + w / 2;
    if (value) {
      glyphs(gfx, UiKey, centre, oy + 18, label, state == UI_KEY_BLOCKED ? UI_DIM : UI_ORANGE, UI_CENTER);
      glyphs(gfx, UiKey, centre, oy + 37, value, text, UI_CENTER);
      return;
    }
    int baseline = oy + h / 2 + 7;
    const char *space = strchr(label, ' ');
    if (space && advanceOf(UiKey, label) > w - 10) {  // "<< DOWN": shrink the word space to 1 px
      char head[8];
      snprintf(head, sizeof(head), "%.*s", (int)(space - label), label);
      int left = centre - (advanceOf(UiKey, head) + 1 + advanceOf(UiKey, space + 1)) / 2;
      glyphs(gfx, UiKey, left, baseline, head, text);
      glyphs(gfx, UiKey, left + advanceOf(UiKey, head) + 1, baseline, space + 1, text);
    } else {
      glyphs(gfx, UiKey, centre, baseline, label, text, UI_CENTER);
    }
  });
}

void uiDrawPopKey(TFT_eSPI &tft, int x, int y, int w, int h, const char *label, bool selected) {
  auto draw = [&](TFT_eSPI &gfx, int ox, int oy, bool) {
    if (selected) {
      gfx.fillRect(ox, oy, w, h, UI_POP_SEL_EDGE);
      gfx.fillRect(ox + 2, oy + 2, w - 4, h - 4, UI_POP_SEL);
    } else {
      gradient(gfx, ox + 1, oy + 1, w - 2, h - 2, UI_POP_KEY_TOP,
               blend(gfx, 128, UI_POP_KEY_TOP, UI_POP_KEY_BOT), UI_POP_KEY_BOT);
      gfx.drawRect(ox, oy, w, h, UI_POP_EDGE);
    }
    const GFXfont &font = advanceOf(UiLarge, label) > w - 8 ? UiKey : UiLarge;  // "100kHz"
    glyphs(gfx, font, ox + w / 2, oy + h / 2 + 8, label, selected ? UI_WHITE : UI_BG, UI_CENTER);
  };
  if (h > 44) draw(tft, x, y, false);  // ENT: not worth a 12.8 kB sprite
  else buffered(tft, x, y, w, h, nullptr, 0, draw);
}

void uiDrawTitleBar(TFT_eSPI &tft, int x, int y, int w, int h, const char *title) {
  tft.fillRect(x, y, w, h, UI_POP_TITLE);
  glyphs(tft, UiKey, x + w / 2, y + 16, title, UI_WHITE, UI_CENTER);
}

void uiDrawPopup(TFT_eSPI &tft, int x, int y, int w, int h, const char *title) {
  tft.fillRect(x, y, w, h, UI_POP_BG);
  if (title) uiDrawTitleBar(tft, x + 4, y + 4, w - 8, 22, title);
}

void uiDrawEntryField(TFT_eSPI &tft, int x, int y, int w, int h, const char *text, const char *unit, bool outOfRange) {
  const int unitWidth = 50;
  tft.drawRect(x, y, w, h, UI_DIVIDER);
  uiDrawFrequency(tft, x + 2, w - unitWidth - 4, x + w - unitWidth - 6, y + h - 5, text, outOfRange ? UI_RED : UI_WHITE);
  tft.fillRect(x + w - unitWidth - 2, y + 1, unitWidth + 1, h - 2, UI_BG);
  glyphs(tft, UiKey, x + w - unitWidth + 4, y + h - 12, unit, UI_ORANGE);
}

void uiDrawMemoryRow(TFT_eSPI &tft, int y, int w, const char *number, const char *frequency, const char *name,
                     const char *band, const char *mode, UiRowState state) {
  tft.fillRect(0, y, w, 39, state == UI_ROW_CURRENT ? UI_ROW_SEL : state == UI_ROW_DELETE ? UI_RED : UI_BG);
  tft.drawFastHLine(0, y + 39, w, UI_DIVIDER);
  glyphs(tft, UiKey, 6, y + 27, number, state == UI_ROW_DELETE ? UI_WHITE : UI_ORANGE);
  glyphs(tft, UiSmall, 40, y + 16, frequency, state == UI_ROW_NORMAL ? UI_BLUE : UI_WHITE);
  glyphs(tft, UiSmall, 40, y + 33, name, UI_WHITE);
  if (!*band) return;
  uiDrawBadge(tft, w - 94, y + 3, 42, 16, band, UI_BADGE_GREY);
  uiDrawBadge(tft, w - 48, y + 3, 42, 16, mode, UI_BADGE);
}

void uiDrawReadout(TFT_eSPI &tft, int x, int y, int w, const char *label, const char *value) {
  buffered(tft, x + 1, y, w - 2, 36, nullptr, 0, [&](TFT_eSPI &gfx, int ox, int oy, bool) {
    gradient(gfx, ox, oy, w - 2, 36, UI_KEY_TOP, blend(gfx, 128, UI_KEY_TOP, UI_KEY_BOT), UI_KEY_BOT);
    glyphs(gfx, UiSmall, ox + w / 2 - 1, oy + 14, label, UI_ORANGE, UI_CENTER);
    glyphs(gfx, UiKey, ox + w / 2 - 1, oy + 32, value, UI_WHITE, UI_CENTER);
  });
}

void uiDrawScopeFrame(TFT_eSPI &tft, int w, int top, int base, int markerX, const char *gridText, const char *spanText,
                      const UiScopeTick *ticks, int tickCount) {
  tft.fillRect(0, top - 12, w, 12, UI_BG);
  glyphs(tft, UiSmall, 3, top - 2, gridText, UI_GREY);
  glyphs(tft, UiSmall, w - 4, top - 2, spanText, UI_BLUE, UI_RIGHT);
  tft.fillTriangle(markerX - 5, top - 7, markerX + 5, top - 7, markerX, top - 2, UI_RED);
  tft.fillRect(0, base + 1, w, 10, UI_BG);
  for (int i = 0; i < tickCount; i++) {
    tft.drawFastVLine(ticks[i].x, base + 1, 2, UI_WHITE);
    glcd(tft, ticks[i].x, base + 3, ticks[i].label, UI_WHITE, UI_BG, TC_DATUM);
  }
}

void uiDrawScopeColumn(TFT_eSPI &tft, int x, int top, int base, const UiScopeColumn &column) {
  int h = base - top + 1;
  buffered(tft, x, top, 1, h, nullptr, 0, [&](TFT_eSPI &gfx, int ox, int oy, bool) {
    int bottom = oy + h - 1;
    gfx.drawFastVLine(ox, oy, h, column.freqLine ? UI_SCOPE_LINE : UI_BG);
    if (!column.freqLine && x % 3 == 0)
      for (int row = bottom - SCOPE_GRID_PX; row >= oy; row -= SCOPE_GRID_PX) gfx.drawPixel(ox, row, UI_DIVIDER);

    int snr = column.snr;
    uint16_t peak = snr < 12 ? blend(gfx, snr * 255 / 12, UI_SPEC_LO, UI_SPEC_MID)
                             : blend(gfx, (snr - 12) * 255 / 10, UI_SPEC_MID, UI_SPEC_HI);
    int signalTop = bottom - constrain((int)column.height, 0, h - 1);
    for (int row = signalTop; row <= bottom; row++)  // fades to 70 % of the base colour
      gfx.drawPixel(ox, row, blend(gfx, (row - signalTop) * 178 / max(1, bottom - signalTop), peak, UI_SPEC_BASE));
    gfx.drawPixel(ox, signalTop, snr < 1 ? (uint16_t)UI_WHITE : blend(gfx, 102, peak, UI_WHITE));

    if (snr >= 3) {
      gfx.drawPixel(ox, oy + 2, UI_ORANGE);
      gfx.drawPixel(ox, oy + 4, UI_ORANGE);
    }
    if (column.cursor) gfx.drawFastVLine(ox, oy, h, UI_RED);
  });
}
