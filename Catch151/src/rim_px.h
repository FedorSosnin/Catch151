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

// A need bar's label over the rim's shade (the XL: ws21_hal.h Ws21Canvas::labelsOver()). s is a pixel darkened by k
// that held the label: its dark edge (ink) over the picture, covering ea/16 of it, then the white letter over that,
// covering wa/16. Darkening took k of all of it; this gives the label's own share back, so the pixel is the label drawn
// over the darkened picture: its letters as bright as in the middle, their soft edges blending into the shade.
// (picture + label) * k + label * (1 - k) = picture * k + label. Rounded up a step (RL): the darkening and the blends
// that made s each round down; so it's nearer the exact colour than the label drawn over the darkened picture is
// (test/test_blit.cpp).
static inline uint16_t knomiRimLabelPixel(uint16_t s, int k, int wa, int ea, uint16_t ink) {
  if (wa >= 16) return 0xFFFF;  // (all letter: white)
  if (!wa && !ea) return s;     // (none of it)
  const uint32_t e = (uint32_t)ea * (16 - wa), w = 16u * wa, back = 256 - k;  // (the edge's and the white's shares, /256)
  const uint32_t RL = 1u << 16;
  uint32_t r = (s >> 11) + ((((ink >> 11) * e + 31 * w) * back + RL) >> 16);
  uint32_t g = ((s >> 5) & 63) + (((((ink >> 5) & 63) * e + 63 * w) * back + RL) >> 16);
  uint32_t b = (s & 31) + ((((ink & 31) * e + 31 * w) * back + RL) >> 16);
  r = r > 31 ? 31 : r, g = g > 63 ? 63 : g, b = b > 31 ? 31 : b;
  return (uint16_t)((r << 11) | (g << 5) | b);
}
