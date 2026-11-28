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
