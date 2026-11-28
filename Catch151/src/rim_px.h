#pragma once
// The rim's darkening of one pixel (knomi_rim.h), and its undoing: pure, so the tests can try every colour at every
// darkening (test/test_blit.cpp).
#include <stdint.h>

// a panel pixel (RGB565) darkened by k (0..255)
static inline __attribute__((always_inline)) uint16_t knomiRimPixel(uint16_t c, int k) {
  uint32_t r = ((c >> 11) * k) >> 8, g = (((c >> 5) & 63) * k) >> 8, b = ((c & 31) * k) >> 8;
  return (uint16_t)((r << 11) | (g << 5) | b);
}

// ...and back: the darkest colour that knomiRimPixel(.., k) turns into c, so darkening it again gives c exactly. The
// XL needs it when a frame it showed, the rim already darkened in it, becomes the canvas again: the next flush darkens
// the rim once more (ws21_hal.h Ws21Canvas::setDirect()). Each channel v came from a value x with x * k >> 8 == v,
// and the smallest such x is v * 256 / k rounded up. With k 0 everything went to black, and black stays black
static inline uint16_t knomiRimUnpixel(uint16_t c, int k) {
  if (k <= 0) return 0;
  const uint32_t kk = (uint32_t)k;
  uint32_t r = ((c >> 11) * 256u + kk - 1) / kk, g = ((((c >> 5) & 63) * 256u) + kk - 1) / kk, b = ((c & 31) * 256u + kk - 1) / kk;
  r = r > 31 ? 31 : r, g = g > 63 ? 63 : g, b = b > 31 ? 31 : b;  // (only for a colour no darkening made)
  return (uint16_t)((r << 11) | (g << 5) | b);
}
