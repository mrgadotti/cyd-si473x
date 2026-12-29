// LVGL fonts on top of the bitmap fonts the firmware already has: the 4 bit GFX fonts in include/Ui*.h and the
// 6x8 font of TFT_eSPI. Glyphs are expanded to A8 when drawn, so nothing is converted or kept in RAM.

#include <TFT_eSPI.h>  // GFXfont
#include "ui_fonts.h"
#include "UiFreq.h"
#include "UiKey.h"
#include "UiLarge.h"
#include "UiSmall.h"
#include <Fonts/glcdfont.c>

namespace {

struct Source {
  const GFXfont *gfx;  // nullptr: the 6x8 font
  uint8_t num, den;    // scale
  bool isSlanted;
  uint8_t digitCell, dotCell;  // fixed advances of the frequency fonts, 0: the font's own
};

const Source SMALL = {&UiSmall, 1, 1, false, 0, 0};
const Source KEY = {&UiKey, 1, 1, false, 0, 0};
const Source LARGE_ = {&UiLarge, 1, 1, false, 0, 0};
const Source FREQ = {&UiFreq, 1, 1, false, UI_FREQ_DIGIT_CELL, UI_FREQ_DOT_CELL};
const Source FREQ_NEW = {&UiFreq, 2, 3, true, 20, 8};
const Source GLCD = {nullptr, 1, 1, false, 0, 0};

const int SLANT = 5;  // one pixel to the right every 5 rows

int scaled(const Source &s, int v) { return v >= 0 ? (v * s.num + s.den / 2) / s.den : -((-v * s.num + s.den / 2) / s.den); }

// Source coverage 0..255 at a pixel of the glyph box, 0 outside
int coverage(const Source &s, const GFXglyph &g, int x, int y) {
  if (x < 0 || y < 0 || x >= g.width || y >= g.height) return 0;
  int i = y * g.width + x;
  uint8_t pair = s.gfx->bitmap[g.bitmapOffset + i / 2];
  return (i & 1 ? pair & 15 : pair >> 4) * 255 / 14;  // the fonts hold 0..14
}

bool glyphDsc(const lv_font_t *font, lv_font_glyph_dsc_t *out, uint32_t letter, uint32_t) {
  const Source &s = *static_cast<const Source *>(font->dsc);
  out->format = LV_FONT_GLYPH_FORMAT_A8;
  out->stride = 0;
  out->gid.index = letter;
  if (!s.gfx) {
    if (letter < 0x20 || letter > 0x7E) return false;
    out->adv_w = 6;
    out->box_w = 5;
    out->box_h = 8;
    out->ofs_x = 0;
    out->ofs_y = -1;
    return true;
  }
  if (letter < s.gfx->first || letter > s.gfx->last) return false;
  const GFXglyph &g = s.gfx->glyph[letter - s.gfx->first];
  int bottom = g.yOffset + g.height;  // below the baseline: positive
  out->box_w = g.width ? scaled(s, g.width) + (s.isSlanted ? scaled(s, g.height) / SLANT : 0) : 0;
  out->box_h = scaled(s, g.height);
  out->ofs_x = scaled(s, g.xOffset);
  out->ofs_y = -scaled(s, bottom);
  out->adv_w = scaled(s, g.xAdvance);
  if (s.digitCell) {
    out->adv_w = letter == '.' ? s.dotCell : s.digitCell;
    if (letter == '.') out->ofs_x -= 1;
    else if (s.num != s.den) out->ofs_x = (s.digitCell - scaled(s, g.width)) / 2;
  }
  return true;
}

const void *glyphBitmap(lv_font_glyph_dsc_t *dsc, lv_draw_buf_t *buffer) {
  const Source &s = *static_cast<const Source *>(dsc->resolved_font->dsc);
  uint32_t letter = dsc->gid.index;
  uint32_t stride = lv_draw_buf_width_to_stride(dsc->box_w, LV_COLOR_FORMAT_A8);
  uint8_t *out = buffer->data;
  if (!s.gfx) {
    for (int y = 0; y < 8; y++, out += stride)
      for (int x = 0; x < 5; x++) out[x] = font[letter * 5 + x] >> y & 1 ? 255 : 0;  // columns, top bit first
    return buffer;
  }
  const GFXglyph &g = s.gfx->glyph[letter - s.gfx->first];
  // a resized or slanted glyph averages N x N samples per pixel, placed in 1/(2N) pixel units. 3 is exact for 2/3
  const int N = s.num == s.den && !s.isSlanted ? 1 : 3, UNIT = 2 * N;
  for (int y = 0; y < dsc->box_h; y++, out += stride) {
    for (int x = 0; x < dsc->box_w; x++) {
      int sum = 0;
      for (int j = 0; j < N; j++) {
        int sampleY = y * UNIT + 2 * j + 1;
        // per sample, not per row: whole pixel steps would show as jagged edges
        int shift = s.isSlanted ? (dsc->box_h * UNIT - sampleY) / SLANT : 0;
        for (int i = 0; i < N; i++) {
          int sampleX = x * UNIT + 2 * i + 1 - shift;
          if (sampleX >= 0) sum += coverage(s, g, sampleX * s.den / (UNIT * s.num), sampleY * s.den / (UNIT * s.num));
        }
      }
      out[x] = sum / (N * N);
    }
  }
  return buffer;
}

}  // namespace

// ascent and descent of each font, from its glyph table
#define UI_FONT(name, source, ascent, descent) \
  const lv_font_t name = {glyphDsc, glyphBitmap, nullptr, (ascent) + (descent), descent, 0, 0, 0, 0, 0, &source, nullptr, nullptr}

extern "C" {
UI_FONT(uiFontSmall, SMALL, 9, 4);
UI_FONT(uiFontKey, KEY, 13, 5);
UI_FONT(uiFontLarge, LARGE_, 17, 7);
UI_FONT(uiFontFreq, FREQ, 39, 1);
UI_FONT(uiFontFreqNew, FREQ_NEW, 26, 1);
UI_FONT(uiFontGlcd, GLCD, 7, 1);
}
