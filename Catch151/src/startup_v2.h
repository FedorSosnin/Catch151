// V2: the start-up (Fedor: "an initial powerup loading/logo screen where our logo drops down from the top and makes a
// ping sound with a gleam over the logo before loading the full game screen". From the mockup he picked: it falls
// with a small bounce, ping A (a fifth), the gleam and the twinkle, on black, then a circle opens onto the game; and
// "have the icon of the logo above the text").
//
// It plays each time the game starts: a board powering up or restarting, the app opening, the web page loading. A tap
// skips it (and goes no further). Drawn from the game's logo (brand_logo.h), its icon stacked over CATCH 151, a logo
// pixel 3 x 3 screen pixels (Fedor: "Lets go down in size to 3x"). Until the circle opens it is the whole frame
// (v2StartupDraw(), from render()); while it opens the game draws its own frame and the start-up is put round it at
// the flush (v2StartupOverlay(), from pressOverlay()). The computers' tests and the console tools start without it
// (gStartupWanted): the console's STARTUP plays it.
#pragma once
#include "brand_logo.h"

// its moments, in ms from its first frame
#define SU_BLANK 250                              // the screen black
#define SU_FALL 520                               // the fall, speeding up
#define SU_HIT (SU_BLANK + SU_FALL)               // it lands: the ping, two little hops
#define SU_GLEAM (SU_HIT + 60)                    // the gleam crosses it
#define SU_GLEAM_MS 560
#define SU_TWINKLE (SU_GLEAM + SU_GLEAM_MS - 40)  // the twinkle on the 1
#define SU_TWINKLE_MS 360
#define SU_OPEN (SU_HIT + 1300)                   // the circle opens onto the game
#define SU_OPEN_MS 450
#define SU_END (SU_OPEN + SU_OPEN_MS)             // 2.52 s in all
#define SU_FRAME_MS 40                            // drawn at 25 fps while it plays (the arcade games' rate)

// the logo stacked: the icon (logo x 0-29, y 0-30) over CATCH 151 (x 35-120, y 8-22), 4 logo pixels apart
#define SU_W 86
#define SU_H 50
#define SU_ICON_X 28
#define SU_TEXT_Y 35
#define SU_S 2                                         // screen pixels a logo pixel (the pixel grid: 2, a Knomi pixel;
                                                       // 3 fell across the Knomi's pixels, 4 is too big)
#define SU_X0 SNAP2((LCD_WIDTH - SU_W * SU_S) / 2)     // 146
#define SU_Y SNAP2((LCD_HEIGHT - SU_H * SU_S) / 2)     // 182: where it lands
#define SU_TW_X 83                                     // the twinkle: just off the last 1's top right corner
#define SU_TW_Y 34

#ifdef BOARD_HOST
bool gStartupWanted = false;  // the apps and the web page turn it on (host.h hostSetStartup()); the tests don't
#else
bool gStartupWanted = true;
#endif
static bool suOn = false;       // playing
static bool suStarted = false;  // its first frame drawn: its clock running from suT0
static uint32_t suT0 = 0;
static bool suPinged = false;
static bool suEat = false;      // the finger that skipped it is still down: none of it reaches the game

// from setup() (and the console's STARTUP): it plays from the next frame
static void v2StartupBegin() {
  if (!gStartupWanted) return;
  suOn = true;
  suStarted = suPinged = false;
}

static uint32_t suTime() { return suStarted ? millis() - suT0 : 0; }

static bool v2StartupOn() {
  if (suOn && suStarted && suTime() >= SU_END) suOn = false;
  return suOn;
}

// the whole screen the start-up's (before the circle opens)
static bool v2StartupSplash() { return v2StartupOn() && suTime() < SU_OPEN; }

// the logo's pixel (its palette index, 0 = see-through) at (i, j) of the stacked logo
static inline uint8_t suPx(int i, int j) {
  if (i < 0 || i >= SU_W || j < 0 || j >= SU_H) return 0;
  if (j < BRAND_LOGO_H) {
    const int sx = i - SU_ICON_X;
    return sx >= 0 && sx < 30 ? BRAND_LOGO[j * BRAND_LOGO_W + sx] : 0;
  }
  const int sy = j - SU_TEXT_Y;
  return sy >= 0 && sy < 15 ? BRAND_LOGO[(8 + sy) * BRAND_LOGO_W + 35 + i] : 0;
}

// the logo's top at t (false: not on the screen yet). It falls from above the screen, speeding up, then hops 12 px
// and 4 px.
static bool suLogoY(uint32_t t, int *y) {
  if (t < SU_BLANK) return false;
  const int from = -SU_H * SU_S;
  if (t < SU_HIT) {
    const int64_t u = t - SU_BLANK;
    *y = SNAP2(from + (int)((int64_t)(SU_Y - from) * u * u / ((int64_t)SU_FALL * SU_FALL)));
    return true;
  }
  int32_t b = t - SU_HIT;
  if (b < 260) {
    *y = SNAP2(SU_Y - 48 * b * (260 - b) / (260 * 260));  // up 12 px at the top of the hop
    return true;
  }
  b -= 260;
  if (b < 140) {
    *y = SNAP2(SU_Y - 16 * b * (140 - b) / (140 * 140));  // and 4
    return true;
  }
  *y = SU_Y;
  return true;
}

// a colour taken toward the gleam's white (255, 252, 232) by a/256
static inline uint16_t suLit(uint16_t c, int a) {
  int r = (c >> 11) & 31, g = (c >> 5) & 63, b = c & 31;
  r += (31 - r) * a / 256;
  g += (62 - g) * a / 256;
  b += (28 - b) * a / 256;
  return (uint16_t)((r << 11) | (g << 5) | b);
}

// how strongly the gleam lights the logo's pixel (i, j) at t, out of 256: a band leaning like "/" (i + 0.6 j the same
// along it), 3 logo pixels wide, soft at its edges, a thin line behind it, crossing left to right a logo pixel at a
// time. It lights the outline and the shadow too: on the cream letters that's what shows it.
static inline int suGleam(uint32_t t, int i, int j) {
  if (t < SU_GLEAM || t >= SU_GLEAM + SU_GLEAM_MS) return 0;
  const int span = SU_W + 6 * SU_H / 10 + 16;
  const int c = -8 + (int)((t - SU_GLEAM) * span / SU_GLEAM_MS);
  const int q = (10 * i + 6 * j) / 10 - c;
  if (q >= 0 && q <= 2) return 256;
  if (q == -1 || q == 3) return 115;
  if (q == -6) return 179;
  return 0;
}

// the logo with its top at y, as it is at t: each row in stretches of one colour
static void suLogo(int y, uint32_t t) {
  for (int j = 0; j < SU_H; j++) {
    const int sy = y + j * SU_S;
    if (sy + SU_S <= 0 || sy >= LCD_HEIGHT) continue;
    for (int i = 0; i < SU_W;) {
      const uint8_t p = suPx(i, j);
      if (!p) { i++; continue; }
      uint16_t c = BRAND_LOGO_PAL[p];
      if (int a = suGleam(t, i, j)) c = suLit(c, a);
      int k = i + 1;
      while (k < SU_W) {
        const uint8_t q = suPx(k, j);
        if (!q) break;
        uint16_t d = BRAND_LOGO_PAL[q];
        if (int a = suGleam(t, k, j)) d = suLit(d, a);
        if (d != c) break;
        k++;
      }
      gRect(SU_X0 + i * SU_S, sy, (k - i) * SU_S, SU_S, c);
      i = k;
    }
  }
}

// the twinkle: a four-point star just off the last 1's corner, growing and shrinking as the gleam leaves
static void suTwinkle(int y, uint32_t t) {
  if (t < SU_TWINKLE || t >= SU_TWINKLE + SU_TWINKLE_MS) return;
  static const uint8_t sizes[5] = { 1, 2, 4, 2, 1 };
  int f = (t - SU_TWINKLE) * 5 / SU_TWINKLE_MS;
  const int L = sizes[f > 4 ? 4 : f];
  const int cx = SU_X0 + SU_TW_X * SU_S, cy = y + SU_TW_Y * SU_S;
  const uint16_t tip = 0xFF96;  // #fff3b8
  auto px = [&](int i, int j, uint16_t c) { gRect(cx + i * SU_S, cy + j * SU_S, SU_S, SU_S, c); };
  for (int k = 1; k <= L; k++) {
    const uint16_t c = k == L ? tip : 0xFFFF;
    px(k, 0, c);
    px(-k, 0, c);
    px(0, k, c);
    px(0, -k, c);
  }
  if (L >= 3) {
    px(1, 1, tip);
    px(-1, -1, tip);
    px(1, -1, tip);
    px(-1, 1, tip);
  }
  px(0, 0, 0xFFFF);
}

// the start-up's frame (render(), until the circle opens); its first one starts its clock
static void v2StartupDraw() {
  if (!suStarted) {
    suStarted = true;
    suT0 = millis();
  }
  const uint32_t t = suTime();
  if (!suPinged && t >= SU_HIT) {  // the frame it lands in
    suPinged = true;
#ifndef __EMSCRIPTEN__  // (a browser keeps the sound off until the first tap: it would ping late, at that tap)
    sfxPlay(SFX_BOOT);
#endif
  }
  gRect(0, 0, LCD_WIDTH, LCD_HEIGHT, 0x0000);
  int y;
  if (!suLogoY(t, &y)) return;
  suLogo(y, t);
  suTwinkle(y, t);
}

// From each flush (pressOverlay(), before anything else is put over the frame). True while the start-up plays (then
// nothing else goes over it: no press preview, no hover). While the circle opens, the game's frame is in the
// framebuffer: the start-up goes round the circle, black with the logo resting, the game inside it.
static bool v2StartupOverlay() {
  if (!v2StartupOn()) return false;
  const uint32_t t = suTime();
  if (t < SU_OPEN) return true;
  float v = (float)(t - SU_OPEN) / SU_OPEN_MS;
  if (v > 1) v = 1;
  const int r = (int)(v * v * (3 - 2 * v) * 340);  // eased; at 340 the corners (330 from the middle) are in
  uint16_t *fb = (uint16_t *)gfx->getFramebuffer();
  if (!fb) return true;
  const int cx = LCD_WIDTH / 2, cy = LCD_HEIGHT / 2;
  for (int y = 0; y < LCD_HEIGHT; y++) {
    const int dy = (y | 1) - cy, h2 = r * r - dy * dy;  // (the pixel grid: rows in pairs)
    int a = LCD_WIDTH, b = LCD_WIDTH;  // the game's stretch of the row, [a, b)
    if (h2 > 0) {
      const int half = (int)sqrtf((float)h2);
      a = (cx - half) & ~1;  // (on even pixels: the circle's edge in 2 px cells)
      b = (cx + half + 1) & ~1;
      if (a < 0) a = 0;
      if (b > LCD_WIDTH) b = LCD_WIDTH;
    }
    uint16_t *row = fb + y * LCD_WIDTH;
    const int j = y - SU_Y >= 0 ? (y - SU_Y) / SU_S : -1;
    for (int x = 0; x < LCD_WIDTH; x++) {
      if (x >= a && x < b) {  // (the game's: left as drawn)
        x = b - 1;
        continue;
      }
      const uint8_t p = j >= 0 && x >= SU_X0 ? suPx((x - SU_X0) / SU_S, j) : 0;
      row[x] = p ? BRAND_LOGO_PAL[p] : 0x0000;
    }
  }
  return true;
}

// From handleTouch(), with the finger's state: true when the touch is the start-up's (the caller goes no further).
// While it plays a finger skips it; the rest of that touch, down to the lift, is spent.
static bool v2StartupTouch(bool pressed) {
  if (v2StartupOn()) {
    if (pressed) {
      suOn = false;
      suEat = true;
    }
    return true;
  }
  if (!suEat) return false;
  if (!pressed) suEat = false;
  return true;
}
