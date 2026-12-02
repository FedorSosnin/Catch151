// forRuns (blit.h): painting by runs leaves exactly the same pixels as
// painting pixel by pixel.
#include "framework.h"
#include "../src/blit.h"
#include <vector>

// toy canvas: draws one s x s fillRect per pixel, or one per run
static std::vector<int> paint(const std::vector<uint8_t> &img, int w, int h, int s, bool runs) {
  int W = w * s, H = h * s;
  std::vector<int> out(W * H, -1);
  auto rect = [&](int x, int y, int rw, int rh, int col) {
    for (int j = 0; j < rh; j++)
      for (int i = 0; i < rw; i++) out[(y + j) * W + x + i] = col;
  };
  for (int r = 0; r < h; r++) {
    const uint8_t *row = &img[r * w];
    if (runs) {
      forRuns(w, [&](int c) { return indexedKey(row[c], false); },
              [&](int c0, int len, int k) { rect(c0 * s, r * s, len * s, s, k); });
    } else {
      for (int c = 0; c < w; c++)
        if (row[c] != 0xFF) rect(c * s, r * s, s, s, row[c]);
    }
  }
  return out;
}

TEST(blit, runs_paint_the_same_pixels) {
  uint32_t seed = 12345;
  for (int iter = 0; iter < 200; iter++) {
    int w = 1 + iter % 40, h = 1 + (iter / 3) % 30, s = 1 + iter % 5;
    std::vector<uint8_t> img(w * h);
    for (auto &p : img) {
      seed = seed * 1664525u + 1013904223u;
      uint32_t v = (seed >> 16) % 6;
      p = v == 0 ? 0xFF : v == 1 ? 7 : (uint8_t)(v % 3);  // few colors: produces long runs
    }
    CHECK(paint(img, w, h, s, true) == paint(img, w, h, s, false));
  }
}

TEST(blit, empty_full_and_single_pixel_rows) {
  std::vector<uint8_t> empty(8, 0xFF), full(8, 3), one = {5};
  CHECK(paint(empty, 8, 1, 2, true) == paint(empty, 8, 1, 2, false));
  CHECK(paint(full, 8, 1, 2, true) == paint(full, 8, 1, 2, false));
  CHECK(paint(one, 1, 1, 3, true) == paint(one, 1, 1, 3, false));
}

TEST(blit, indexed_key_transparent_and_silhouette) {
  CHECK_EQ(indexedKey(0xFF, false), -1);
  CHECK_EQ(indexedKey(0xFF, true), -1);
  CHECK_EQ(indexedKey(9, false), 9);
  CHECK_EQ(indexedKey(9, true), 0);  // the silhouette merges different colors into one run
  CHECK_EQ(indexedKey(0, true), 0);
}

// the silhouette merges different colors into one run and paints everything in ink
TEST(blit, silhouette_merges_different_colors) {
  std::vector<uint8_t> img = { 1, 2, 3, 0xFF, 4, 4, 0xFF, 7 };
  auto naive = [&](bool sil) {
    std::vector<int> out(img.size(), -1);
    for (size_t c = 0; c < img.size(); c++) if (img[c] != 0xFF) out[c] = sil ? 99 : img[c];
    return out;
  };
  auto runs = [&](bool sil, int *count) {
    std::vector<int> out(img.size(), -1);
    *count = 0;
    forRuns((int)img.size(), [&](int c) { return indexedKey(img[c], sil); },
            [&](int c0, int len, int k) {
              (*count)++;
              for (int i = 0; i < len; i++) out[c0 + i] = sil ? 99 : k;
            });
    return out;
  };
  int nSil, nCol;
  CHECK(runs(true, &nSil) == naive(true));
  CHECK(runs(false, &nCol) == naive(false));
  CHECK_EQ(nSil, 3);   // [1,2,3] [4,4] [7]: the silhouette merges 1,2,3 into a single run
  CHECK_EQ(nCol, 5);   // in color: [1] [2] [3] [4,4] [7]
}

// character maps: '.' is transparent, any other character (including >= 0x80) travels as an unsigned key
TEST(blit, character_map_keys) {
  CHECK_EQ(charKey('.', false), -1);
  CHECK_EQ(charKey('.', true), -1);
  CHECK_EQ(charKey('k', false), (int)'k');
  CHECK_EQ(charKey('k', true), 0);
  CHECK_EQ(charKey((char)0xE9, false), 0xE9);            // unsigned: does not come out negative
  CHECK_EQ((char)charKey((char)0xE9, false), (char)0xE9);  // and comes back the same with (char)k
}

TEST(blit, empty_single_color_and_all_different_rows) {
  int calls = 0;
  forRuns(0, [&](int) { return 1; }, [&](int, int, int) { calls++; });
  CHECK_EQ(calls, 0);                                      // width 0
  std::vector<uint8_t> alt = { 1, 2, 1, 2, 1, 2 };         // worst case: every run is 1 pixel
  forRuns(6, [&](int c) { return (int)alt[c]; }, [&](int c0, int len, int k) { CHECK_EQ(len, 1); CHECK_EQ(k, (int)alt[c0]); calls++; });
  CHECK_EQ(calls, 6);
}

// The rim's darkening undone (src/rim_px.h, the XL's canvas made again from a frame it showed): darkening it again gives
// the frame back exactly, every colour at every darkening, and it never comes out brighter than the colour it came from
#include "../src/rim_px.h"
#include <cmath>
#include <cstdlib>
TEST(blit, rim_darkening_undone_darkens_to_the_same) {
  for (int k = 0; k < 256; k++) {
    int wrong = 0, brighter = 0;
    for (uint32_t c = 0; c < 65536; c++) {
      const uint16_t shown = knomiRimPixel((uint16_t)c, k), back = knomiRimUnpixel(shown, k);
      if (knomiRimPixel(back, k) != shown) wrong++;
      if ((back >> 11) > (c >> 11) || ((back >> 5) & 63) > ((c >> 5) & 63) || (back & 31) > (c & 31)) brighter++;
    }
    CHECK_EQ(wrong, 0);
    CHECK_EQ(brighter, 0);
  }
  CHECK_EQ(knomiRimUnpixel(0xFFFF, 255), 0xFFFF);  // (the middle: hardly darkened, and back to white)
  CHECK_EQ(knomiRimUnpixel(0x1234, 0), 0);         // (past the edge: black)
}

// A need bar's label put back over the rim's shade (src/rim_px.h, the XL's labelsOver()): a pixel of the picture with
// the label over it (as v2BarLabelKept leaves it), darkened, then put back, against the exact colour of the label over
// the darkened picture: as near as the label drawn straight over the darkened picture comes, or nearer, for every
// covering of the dark edge and the white, at every darkening the XL shades
namespace {
uint16_t blendTo(uint16_t d, uint16_t s, int a) {  // as scene_v2.h v2Blend
  int dr = d >> 11, dg = (d >> 5) & 63, db = d & 31, sr = s >> 11, sg = (s >> 5) & 63, sb = s & 31;
  return (uint16_t)(((dr + (((sr - dr) * a) >> 8)) << 11) | ((dg + (((sg - dg) * a) >> 8)) << 5) | (db + (((sb - db) * a) >> 8)));
}
uint16_t labelOver(uint16_t under, int wa, int ea, uint16_t ink) {  // as v2BarLabelKept: the edge, then the white over it
  if (ea) under = ea >= 16 ? ink : blendTo(under, ink, ea * 16);
  if (wa) under = wa >= 16 ? 0xFFFF : blendTo(under, 0xFFFF, wa * 16);
  return under;
}
int chan(uint16_t v, int c) { return c == 0 ? v >> 11 : c == 1 ? (v >> 5) & 63 : v & 31; }
double exactLabelOverShade(uint16_t pic, int k, int wa, int ea, uint16_t ink, int c) {
  const double e = ea / 16.0, w = wa / 16.0, top = c == 1 ? 63 : 31;
  return (chan(pic, c) * k / 256.0 * (1 - e) + chan(ink, c) * e) * (1 - w) + top * w;
}
}  // namespace
TEST(blit, rim_label_over_the_shade_is_the_label_over_the_shaded_picture) {
  const uint16_t ink = 0x2946;  // (UI_INK)
  double worstPut = 0, worstDrawn = 0, sumPut = 0, sumDrawn = 0;
  long n = 0;
  for (int k = 1; k < 248; k += 2)
    for (uint32_t pic = 0; pic < 65536; pic += 251)
      for (int ea = 0; ea <= 16; ea++)
        for (int wa = 0; wa <= 16; wa++) {
          const uint16_t put = knomiRimLabelPixel(knomiRimPixel(labelOver((uint16_t)pic, wa, ea, ink), k), k, wa, ea, ink);
          const uint16_t drawn = labelOver(knomiRimPixel((uint16_t)pic, k), wa, ea, ink);
          for (int c = 0; c < 3; c++) {  // (in 5-bit steps: green's 6 bits halved)
            const double x = exactLabelOverShade((uint16_t)pic, k, wa, ea, ink, c), sc = c == 1 ? 2 : 1;
            const double a = fabs(chan(put, c) - x) / sc, b = fabs(chan(drawn, c) - x) / sc;
            worstPut = a > worstPut ? a : worstPut, worstDrawn = b > worstDrawn ? b : worstDrawn;
            sumPut += a, sumDrawn += b, n++;
          }
        }
  CHECK(worstPut <= worstDrawn);
  CHECK(worstPut < 2.5);
  CHECK(sumPut <= sumDrawn);  // (and nearer on the whole)
  CHECK(sumPut / n < 0.4);
  CHECK_EQ(knomiRimLabelPixel(knomiRimPixel(0xFFFF, 40), 40, 16, 0, ink), 0xFFFF);  // (all letter: white, however dark)
  // all edge, no letter: the ink, within a step, however dark the shade
  const uint16_t edge = knomiRimLabelPixel(knomiRimPixel(ink, 40), 40, 0, 16, ink);
  CHECK(abs(chan(edge, 0) - chan(ink, 0)) <= 1 && abs(chan(edge, 1) - chan(ink, 1)) <= 2 && abs(chan(edge, 2) - chan(ink, 2)) <= 1);
  // nothing of the label: the shade as it was
  CHECK_EQ(knomiRimLabelPixel(0x1234, 100, 0, 0, ink), 0x1234);
}
