#pragma once
// V2, the new look: the home screen's header, need bars, icon band and icons (step 1 of the V2 build).
// Catch151.ino includes this after its drawing helpers: it draws with them
// (gfx, setSize, printT, drawMap...) and reads the sketch's state (pet, gNight). Positions are in
// layout_v2.h and colours in palettes_v2.h.
#include "../host/glcdfont.h"  // the classic 5x7 font's pixels, for the labels turned along the bars

// s blended over d, a = 0..256
static inline uint16_t v2Blend(uint16_t d, uint16_t s, int a) {
  int dr = d >> 11, dg = (d >> 5) & 63, db = d & 31;
  int sr = s >> 11, sg = (s >> 5) & 63, sb = s & 31;
  return (uint16_t)(((dr + (((sr - dr) * a) >> 8)) << 11) | ((dg + (((sg - dg) * a) >> 8)) << 5) |
                    (db + (((sb - db) * a) >> 8)));
}

// one 2x2 cell (a Knomi pixel), painted (a = 256) or blended
static inline void v2Cell(uint16_t *fb, int x, int y, uint16_t col, int a) {
  if (x < 0 || y < 0 || x > 464 || y > 464) return;
  uint16_t *p = fb + y * 466 + x;
  if (a >= 256) { p[0] = p[1] = p[466] = p[467] = col; return; }
  p[0] = v2Blend(p[0], col, a); p[1] = v2Blend(p[1], col, a);
  p[466] = v2Blend(p[466], col, a); p[467] = v2Blend(p[467], col, a);
}

#include "grid_v2.h"  // the pixel grid (GRID 1): everything in 4 px cells

// Blends one after another toward fixed colours, as a table for each 565 channel. v2Blend works on each channel apart
// (a channel's result depends on that channel alone), so a pixel goes through the whole chain in three lookups and
// comes out the very colour the blends one by one give. For the passes over most of the screen (v2DimFrame, the radial
// menu's ring), where those blends were much of a frame's time on the Knomi.
struct V2Lut {
  uint16_t r[32], g[64], b[32];  // each channel's result, already in its place in the 565 word
};
static void v2LutStart(V2Lut &L) {  // no blend yet: every colour as it is
  for (int i = 0; i < 64; i++) {
    if (i < 32) L.r[i] = (uint16_t)(i << 11), L.b[i] = (uint16_t)i;
    L.g[i] = (uint16_t)(i << 5);
  }
}
static void v2LutBlend(V2Lut &L, uint16_t s, int a) {  // then v2Blend(that, s, a)
  const int sr = s >> 11, sg = (s >> 5) & 63, sb = s & 31;
  for (int i = 0; i < 64; i++) {
    if (i < 32) {
      int dr = L.r[i] >> 11, db = L.b[i];
      L.r[i] = (uint16_t)((dr + (((sr - dr) * a) >> 8)) << 11);
      L.b[i] = (uint16_t)(db + (((sb - db) * a) >> 8));
    }
    int dg = L.g[i] >> 5;
    L.g[i] = (uint16_t)((dg + (((sg - dg) * a) >> 8)) << 5);
  }
}
static inline uint16_t v2LutPx(const V2Lut &L, uint16_t p) { return L.r[p >> 11] | L.g[(p >> 5) & 63] | L.b[p & 31]; }
// n pixels from p through the table, two at a time where they line up (the Knomi's framebuffer is in PSRAM, where
// fewer, wider reads and writes are what count)
typedef uint32_t __attribute__((may_alias)) v2u32a;
static void v2LutRun(uint16_t *p, int n, const V2Lut &L) {
  if (n <= 0) return;
  if ((uintptr_t)p & 2) {
    *p = v2LutPx(L, *p);
    p++;
    n--;
  }
  v2u32a *q = (v2u32a *)p;
  for (int i = n >> 1; i > 0; i--, q++) {
    uint32_t v = *q;
    *q = v2LutPx(L, (uint16_t)v) | (uint32_t)v2LutPx(L, (uint16_t)(v >> 16)) << 16;
  }
  if (n & 1) p[n - 1] = v2LutPx(L, p[n - 1]);
}

// A shape's 2 px cells (a Knomi pixel each) worked out once, so drawing it each frame has no geometry in it: for each
// pair of rows, its runs of cells alike, a kind each (what the shape does there). classify(x, y) gives the kind of
// the cell whose top left is (x, y), or -1 where the shape isn't; the cells are those of a loop over x0..x1, y0..y1
// in steps of 2, as v2Cell() would draw them (none past the screen's edge); x0 and y0 are even, as every shape's are.
struct V2CellRun {
  uint16_t x0;
  uint8_t cells, kind;  // cells from x0, 2 px each
};
struct V2Cells {
  uint16_t *row = nullptr;  // row pair k's runs: run[row[k]] up to run[row[k + 1]] (V2_CELL_ROWS + 1 of them)
  V2CellRun *run = nullptr;
};
#define V2_CELL_ROWS 233
template <typename F>
static int v2CellsPass(V2Cells *c, int x0, int y0, int x1, int y1, F classify) {  // c null: only counted
  int n = 0;
  for (int k = 0; k < V2_CELL_ROWS; k++) {
    if (c) c->row[k] = (uint16_t)n;
    const int y = 2 * k;
    if (y < y0 || y > y1 || y > 464) continue;
    int lastKind = -1, lastEnd = -1, cells = 0;
    for (int x = x0; x <= x1; x += 2) {
      if (x < 0 || x > 464) continue;
      int kind = classify(x, y);
      if (kind < 0) continue;
      if (kind == lastKind && x == lastEnd && cells < 255) {  // the run goes on
        cells++;
        if (c) c->run[n - 1].cells = (uint8_t)cells;
      } else {
        if (c) c->run[n] = { (uint16_t)x, 1, (uint8_t)kind };
        n++;
        lastKind = kind;
        cells = 1;
      }
      lastEnd = x + 2;
    }
  }
  if (c) c->row[V2_CELL_ROWS] = (uint16_t)n;
  return n;
}
template <typename F>
static void v2CellsBuild(V2Cells &c, int x0, int y0, int x1, int y1, F classify) {
  free(c.row);
  c.row = nullptr;
  c.run = nullptr;
  int n = v2CellsPass(nullptr, x0, y0, x1, y1, classify);
  uint8_t *mem = (uint8_t *)ps_malloc((V2_CELL_ROWS + 1) * sizeof(uint16_t) + n * sizeof(V2CellRun) + 4);
  if (!mem) return;
  c.row = (uint16_t *)mem;
  c.run = (V2CellRun *)(mem + (((V2_CELL_ROWS + 1) * sizeof(uint16_t) + 3) & ~3));
  v2CellsPass(&c, x0, y0, x1, y1, classify);
}
// Draws them: each kind's cells through its table (lut[kind]), or painted paint[kind] where it has none
static void v2CellsDraw(uint16_t *fb, const V2Cells &c, const V2Lut *const *lut, const uint16_t *paint) {
  if (!c.row) return;
  for (int k = 0; k < V2_CELL_ROWS; k++)
    for (int i = c.row[k]; i < c.row[k + 1]; i++) {
      const V2CellRun &u = c.run[i];
      const int n = 2 * u.cells;
      for (int y = 2 * k; y <= 2 * k + 1; y++) {
        uint16_t *p = fb + y * 466 + u.x0;
        if (lut[u.kind]) v2LutRun(p, n, *lut[u.kind]);
        else for (int j = 0; j < n; j++) p[j] = paint[u.kind];
      }
    }
}

#include "hover_v2.h"  // on a computer and the web: the control under the mouse lifted, with its shadow (V2_HOVER)

// A ring segment round the screen's centre: from angle a0 to a1 (degrees, 0 = right, clockwise, less than
// half a turn), r_in..r_out, with round ends centred on its middle radius at a0 and a1.
struct V2Seg {
  float c0, s0, c1, s1;      // the two end directions
  float e0x, e0y, e1x, e1y;  // the round ends' centres, relative to the screen's centre
  float ri2, ro2, h2;
  bool on;                   // false: empty (a1 <= a0)
};
static V2Seg v2Seg(float rIn, float rOut, float a0, float a1) {
  V2Seg g;
  const float D = 0.01745329f;
  g.on = a1 > a0;
  g.c0 = cosf(a0 * D); g.s0 = sinf(a0 * D); g.c1 = cosf(a1 * D); g.s1 = sinf(a1 * D);
  float rm = (rIn + rOut) / 2, h = (rOut - rIn) / 2;
  g.e0x = rm * g.c0; g.e0y = rm * g.s0; g.e1x = rm * g.c1; g.e1y = rm * g.s1;
  g.ri2 = rIn * rIn; g.ro2 = rOut * rOut; g.h2 = h * h;
  return g;
}
// (fx, fy) relative to the screen's centre, r2 = fx^2 + fy^2
static inline bool v2In(const V2Seg &g, float fx, float fy, float r2) {
  if (!g.on) return false;
  if (r2 >= g.ri2 && r2 <= g.ro2 && g.c0 * fy - g.s0 * fx >= 0 && fx * g.s1 - fy * g.c1 >= 0) return true;
  float dx = fx - g.e0x, dy = fy - g.e0y;
  if (dx * dx + dy * dy <= g.h2) return true;
  dx = fx - g.e1x; dy = fy - g.e1y;
  return dx * dx + dy * dy <= g.h2;
}
// the 2 px grid box that holds a segment drawn out to rOut
static void v2SegBox(float rOut, float a0, float a1, float h, int &x0, int &y0, int &x1, int &y1) {
  const float D = 0.01745329f;
  float rm = rOut - h;
  float xa = rm * cosf(a0 * D), ya = rm * sinf(a0 * D), xb = rm * cosf(a1 * D), yb = rm * sinf(a1 * D);
  float xmin = fminf(xa, xb) - h, xmax = fmaxf(xa, xb) + h, ymin = fminf(ya, yb) - h, ymax = fmaxf(ya, yb) + h;
  for (int q = 0; q <= 720; q += 90)  // a right, down, left or up the arc passes through
    if (q > a0 && q < a1) {
      float cx = rOut * cosf(q * D), cy = rOut * sinf(q * D);
      xmin = fminf(xmin, cx); xmax = fmaxf(xmax, cx); ymin = fminf(ymin, cy); ymax = fmaxf(ymax, cy);
    }
  x0 = ((int)(CX + xmin) - 2) & ~1; y0 = ((int)(CY + ymin) - 2) & ~1;
  x1 = (int)(CX + xmax) + 2; y1 = (int)(CY + ymax) + 2;
  if (x0 < 0) x0 = 0;
  if (y0 < 0) y0 = 0;
  if (x1 > 464) x1 = 464;
  if (y1 > 464) y1 = 464;
}

// The bars' empty track is the dark see-through tint everywhere. The band under the icons is too, except
// over dark scenes (night, asleep, the Cave, the Mansion), where it would vanish: there it's white and
// fainter, as in the night mockups.
static bool v2DarkScene() { return gNight || gV2Dark; }
#define V2_RIM_A 46    // 18%
#define V2_TRACK_A 56  // 22%

// ---------- the need bars ----------

// Where the canvas shows 1:1 or bigger (a computer, the web, the XL), the turned letters get soft edges. The Knomi
// shows it at half size, and its 2x2 averaging smooths their steps by itself. (The XL had the Knomi's hard ones until
// 2026-11-29; at full size they were jagged, with stray white dots: Fedor, "a bit too sharp in comparison to other
// graphics".)
#if defined(BOARD_HOST) || defined(BOARD_WS21)
#define V2_SOFT_TEXT 1
#endif
#if defined(V2_SOFT_TEXT) && defined(KNOMI_RIM)
// While set (the XL keeping a label: v2BarLabelKept), the two below don't draw: they note how much of each pixel the
// letter (high byte) and its edge (low byte) cover, 0..16
static uint16_t *gV2LabelCover = nullptr;
#endif

// one character of the classic font at size s, its middle at (px, py), turned so its baseline runs along
// the unit vector (tx, ty) (its top to the left of it). Each canvas pixel takes the font pixel under its
// centre: on the 2 px grid a letter at 45 degrees falls apart, while this way the Knomi's 2x2 averaging
// smooths the turned edges.
static void v2GlyphTurned(uint16_t *fb, uint8_t ch, int s, float px, float py, float tx, float ty, uint16_t col) {
  const int R = s * 5 + 2;
  for (int y = (int)py - R; y <= (int)py + R; y++) {
    if (y < 0 || y > 465) continue;
    for (int x = (int)px - R; x <= (int)px + R; x++) {
      if (x < 0 || x > 465) continue;
      float dx = x + 0.5f - px, dy = y + 0.5f - py;
#ifdef V2_SOFT_TEXT
      // a computer and the web show the canvas 2 to 4 times bigger, the XL 1:1: each pixel takes how much of it the
      // letter covers (16 points in it), so the turned strokes have smooth edges, not steps (Fedor: "pixelation on the
      // 4 bars and its text"). The Knomi keeps the font pixel under the centre: its own 2x2 averaging smooths them there
      int n = 0;
      for (int sy = 0; sy < 4; sy++)
        for (int sx = 0; sx < 4; sx++) {
          float ex = dx + (sx - 1.5f) / 4, ey = dy + (sy - 1.5f) / 4;
          float u = (ex * tx + ey * ty) / s + 2.5f, v = (ey * tx - ex * ty) / s + 3.5f;
          if (u >= 0 && v >= 0 && u < 5 && v < 8 && (GLCD_FONT[ch * 5 + (int)u] >> (int)v & 1)) n++;
        }
      if (!n) continue;
#ifdef KNOMI_RIM
      if (gV2LabelCover) {
        uint16_t &k = gV2LabelCover[y * 466 + x];
        if (n > (k >> 8)) k = (uint16_t)((k & 0xFF) | n << 8);
        continue;
      }
#endif
      fb[y * 466 + x] = n == 16 ? col : v2Blend(fb[y * 466 + x], col, n * 16);
#else
      float u = (dx * tx + dy * ty) / s + 2.5f, v = (dy * tx - dx * ty) / s + 3.5f;  // back into the font
      if (u < 0 || v < 0 || u >= 5 || v >= 8) continue;
      if (GLCD_FONT[ch * 5 + (int)u] >> (int)v & 1) fb[y * 466 + x] = col;
#endif
    }
  }
}

// Its dark edge, drawn before the letters (Fedor, of the bars' words: "too hard to see", then "White with dark
// outlines looks much better"): every pixel within e px of the letter takes col, so the white reads on the sky,
// the sand, the fills and a dark scene alike. One pass, by each pixel's distance to the nearest lit font cell; on
// a computer its outside edge is soft, as the letters' are
static void v2GlyphEdge(uint16_t *fb, uint8_t ch, int s, float px, float py, float tx, float ty, uint16_t col, float e) {
  const int R = s * 5 + 3 + (int)e;
  const float lim = e / s + 0.75f;  // in font cells: how far past the 5 x 8 box a pixel can still be edge
  for (int y = (int)py - R; y <= (int)py + R; y++) {
    if (y < 0 || y > 465) continue;
    for (int x = (int)px - R; x <= (int)px + R; x++) {
      if (x < 0 || x > 465) continue;
      float dx = x + 0.5f - px, dy = y + 0.5f - py;
      float u = (dx * tx + dy * ty) / s + 2.5f, v = (dy * tx - dx * ty) / s + 3.5f;  // into the font, as above
      if (u < -lim || v < -lim || u >= 5 + lim || v >= 8 + lim) continue;
      int i0 = (int)floorf(u - lim), i1 = (int)(u + lim), j0 = (int)floorf(v - lim), j1 = (int)(v + lim);
      if (i0 < 0) i0 = 0;
      if (i1 > 4) i1 = 4;
      if (j0 < 0) j0 = 0;
      if (j1 > 7) j1 = 7;
      float best = 1e9f;  // the nearest lit cell, squared, in cells
      for (int i = i0; i <= i1; i++) {
        uint8_t bits = GLCD_FONT[ch * 5 + i];
        if (!bits) continue;
        float du = u < i ? i - u : u > i + 1 ? u - (i + 1) : 0;
        for (int j = j0; j <= j1; j++) {
          if (!(bits >> j & 1)) continue;
          float dv = v < j ? j - v : v > j + 1 ? v - (j + 1) : 0, d2 = du * du + dv * dv;
          if (d2 < best) best = d2;
        }
      }
      if (best > 1e8f) continue;
      float d = sqrtf(best) * s;  // px from the letter
#ifdef V2_SOFT_TEXT
      float c = e + 0.5f - d;
      if (c <= 0) continue;
#ifdef KNOMI_RIM
      if (gV2LabelCover) {
        uint16_t &k = gV2LabelCover[y * 466 + x];
        int a = c >= 1 ? 16 : (int)(c * 16 + 0.5f);
        if (a > (k & 0xFF)) k = (uint16_t)((k & 0xFF00) | a);
        continue;
      }
#endif
      uint16_t &q = fb[y * 466 + x];
      q = c >= 1 ? col : v2Blend(q, col, (int)(c * 256));
#else
      if (d <= e) fb[y * 466 + x] = col;
#endif
    }
  }
}

// the bytes of the UTF-8 character at s
static int v2Utf8Len(const char *s) {
  uint8_t c = (uint8_t)*s;
  return c < 0x80 ? 1 : c < 0xE0 ? 2 : c < 0xF0 ? 3 : 4;
}

// A bar's label, centred on it along its middle radius, in col with a dark edge (v2GlyphEdge). Latin letters turn
// with the bar, their tops to the rim (bottom to top on the left, top to bottom on the right). Japanese and Korean
// stand upright, one under the other, as they're written in columns anyway; their edge is the letter drawn dark
// round it first.
static void v2BarLabel(uint16_t *fb, const char *lab, float midDeg, uint16_t col) {
  const float D = 0.01745329f, rm = (V2_BAR_RIN + V2_BAR_ROUT) / 2.0f;
  if (gCjkFont) {
    int n = 0;
    for (const char *p = lab; *p; p += v2Utf8Len(p)) n++;
    const float adv = 18;  // a kana or hangul at size 2 is 16 px
    float phi = midDeg * D - adv * n / rm / 2;
    gfx->setTextColor(col);
    setSize(2);
    for (const char *p = lab; *p;) {
      int len = v2Utf8Len(p);
      char one[5] = {};
      memcpy(one, p, len);
      p += len;
      float a = phi + adv / 2 / rm;
      phi += adv / rm;
      int cx = (int)(CX + rm * cosf(a)), cy = (int)(CY + rm * sinf(a)), x = cx - textW(one, 2) / 2, y = cy - 8;
      gfx->setTextColor(UI_INK);
      for (int oy = -2; oy <= 2; oy++)
        for (int ox = -2; ox <= 2; ox++) {
          if ((!ox && !oy) || abs(ox) + abs(oy) > 3) continue;
          setCur(x + ox, y + oy);
          printT(one);
        }
      gfx->setTextColor(col);
      setCur(x, y);
      printT(one);
    }
    return;
  }
  const int s = 2, adv = 6 * s;
  int n = strlen(lab);
  float phi = midDeg * D - (float)adv * n / rm / 2;
  for (int i = 0; i < n; i++) {  // every letter's edge first, so none lies over a letter beside it
    float a = phi + (i + 0.5f) * adv / rm;
    v2GlyphEdge(fb, (uint8_t)lab[i], s, CX + rm * cosf(a), CY + rm * sinf(a), -sinf(a), cosf(a), UI_INK, 2.0f);
  }
  for (int i = 0; i < n; i++) {
    float a = phi + (i + 0.5f) * adv / rm;
    v2GlyphTurned(fb, (uint8_t)lab[i], s, CX + rm * cosf(a), CY + rm * sinf(a), -sinf(a), cosf(a), col);
  }
}

#ifdef KNOMI_RIM
// The Knomi: a bar's label (Latin letters, white with their dark edge) drawn once on a blank screen and its pixels
// kept, so each frame only puts them back (the turned letters were most of the bars' time). A pixel each: its place in
// the canvas, bit 30 for the letters' white (else the dark edge), bit 31 inside the box that lifts the label over the
// rim's shadow (knomiLiftKeep()'s, when it has room for it); a cell where one changes the picture is marked over the
// shadow, as knomiLiftMark() finds them. False if there's no room to keep it (then it's drawn as ever).
// The XL's letters have soft edges (V2_SOFT_TEXT): its pixels keep how much the white (bits 18-22) and the dark edge
// (bits 23-27) cover, 0..16, and are blended back over whatever is under them. They lift no cells: the colour each
// pixel is left (col) goes to the flush, which puts the label back over the rim's shade (knomi_rim.h gKnomiOver).
struct V2LabelPx {
  uint32_t *px = nullptr;
#ifdef BOARD_WS21
  uint16_t *col = nullptr;
#endif
  int n = 0;
  char text[24] = "";
};
static bool v2BarLabelKept(uint16_t *fb, int bi, const char *lab, float mid, int bx0, int by0, int bx1, int by1) {
  static V2LabelPx kept[4];
  V2LabelPx &k = kept[bi];
  if (!k.px || strcmp(k.text, lab) != 0) {
    if (strlen(lab) >= sizeof k.text) return false;
    free(k.px);
    k.px = nullptr;
    k.n = 0;
#ifdef BOARD_WS21
    free(k.col);
    k.col = nullptr;
#endif
    uint16_t *tmp = (uint16_t *)ps_malloc(466 * 466 * sizeof(uint16_t));
    if (!tmp) return false;
#ifdef V2_SOFT_TEXT
    const uint16_t blank = 0;  // (each pixel's two covers: none)
    memset(tmp, 0, 466 * 466 * sizeof(uint16_t));
    gV2LabelCover = tmp;
    v2BarLabel(tmp, lab, mid, UI_WHITE);
    gV2LabelCover = nullptr;
#else
    uint16_t blank = 1;
    while (blank == UI_INK || blank == UI_WHITE) blank++;
    for (int i = 0; i < 466 * 466; i++) tmp[i] = blank;
    v2BarLabel(tmp, lab, mid, UI_WHITE);
#endif
    int n = 0;
    for (int i = 0; i < 466 * 466; i++) n += tmp[i] != blank;
    k.px = (uint32_t *)ps_malloc(n * sizeof(uint32_t) + 4);
#ifdef BOARD_WS21
    k.col = (uint16_t *)ps_malloc(n * sizeof(uint16_t) + 2);
    if (!k.col) {
      free(k.px);
      k.px = nullptr;
    }
#endif
    if (!k.px) {
      free(tmp);
      return false;
    }
    knomiLiftClip(bx0, by0, bx1, by1);
    const int w = bx1 - bx0 + 1, h = by1 - by0 + 1;
    const bool lifts = w > 0 && h > 0 && w * h <= KNOMI_LIFT_MAX;
    for (int i = 0; i < 466 * 466; i++) {
      if (tmp[i] == blank) continue;
      int x = i % 466, y = i / 466;
      bool in = lifts && x >= bx0 && x <= bx1 && y >= by0 && y <= by1;
#ifdef V2_SOFT_TEXT
      k.px[k.n++] = (uint32_t)i | (uint32_t)(tmp[i] >> 8) << 18 | (uint32_t)(tmp[i] & 0xFF) << 23 | (in ? 1u << 31 : 0);
#else
      k.px[k.n++] = (uint32_t)i | (tmp[i] == UI_WHITE ? 1u << 30 : 0) | (in ? 1u << 31 : 0);
#endif
    }
    free(tmp);
    strcpy(k.text, lab);
  }
  for (int i = 0; i < k.n; i++) {
    const uint32_t v = k.px[i], at = v & 0x3FFFF;
#ifdef V2_SOFT_TEXT
    const int wa = v >> 18 & 31, ea = v >> 23 & 31;  // the edge first, then the letter over it, as v2BarLabel draws
    uint16_t c = fb[at];
    if (ea) c = ea >= 16 ? UI_INK : v2Blend(c, UI_INK, ea * 16);
    if (wa) c = wa >= 16 ? UI_WHITE : v2Blend(c, UI_WHITE, wa * 16);
#else
    const uint16_t c = (v >> 30 & 1) ? UI_WHITE : UI_INK;
#endif
#ifdef BOARD_WS21
    k.col[i] = c;  // (no cells lifted: the flush puts the label back over the shade, by this)
#else
    if ((v >> 31) && fb[at] != c) {
      uint32_t y = at / 466, x = at - y * 466, cell = (y >> 1) * KNOMI_CELLS + (x >> 1);
      gKnomiLift[cell >> 5] |= 1u << (cell & 31);
    }
#endif
    fb[at] = c;
  }
#ifdef BOARD_WS21
  if (gKnomiOverN < 4) gKnomiOver[gKnomiOverN++] = { k.px, k.col, k.n, UI_INK };
#endif
  return true;
}
#endif

#ifdef BOARD_HOST
// How much of a pixel (its centre at fx, fy from the screen's centre) a bar covers, 0..256: the bar is everything within
// h of its middle line, the arc of radius rm from a0 to a1 degrees (round ends included), and a pixel half in, half
// out is half covered. On a computer and the web, where the canvas shows 2 to 4 times bigger, the bars are drawn a
// pixel at a time with these soft edges (Fedor: "Now were getting some pixelation on the 4 bars and its text"); the
// Knomi keeps its 2 px cells, a Knomi pixel each
struct V2Arc {
  float rm, h, a0, a1, x0, y0, x1, y1;  // (its ends on the middle line)
};
static V2Arc v2ArcOf(float rm, float h, float a0, float a1) {
  const float D = 0.01745329f;
  return { rm, h, a0, a1, rm * cosf(a0 * D), rm * sinf(a0 * D), rm * cosf(a1 * D), rm * sinf(a1 * D) };
}
static int v2ArcCover(const V2Arc &a, float fx, float fy) {
  if (a.a1 <= a.a0) return 0;
  float t = atan2f(fy, fx) * 57.29578f, d;
  while (t < a.a0) t += 360;
  if (t <= a.a1) d = fabsf(sqrtf(fx * fx + fy * fy) - a.rm);
  else d = fminf(hypotf(fx - a.x0, fy - a.y0), hypotf(fx - a.x1, fy - a.y1));
  float c = a.h - d + 0.5f;
  return c <= 0 ? 0 : c >= 1 ? 256 : (int)(c * 256);
}
#endif
// One need bar on the rim: a soft rim, the see-through track, and the fill in the status colour from the
// bar's lower end (a0 on the left, a1 on the right). All three in one pass over the bar's box.
static void v2Bar(uint16_t *fb, const V2Bar &b, uint8_t val, const char *lab, bool dim) {
  float a0 = b.a0, a1 = b.a1, span = (a1 - a0) * val / 100;
  float f0 = b.leftSide ? a0 : a1 - span, f1 = b.leftSide ? a0 + span : a1;
  uint16_t fill = val >= 50 ? V2_BAR_OK : val >= 25 ? V2_BAR_WARN : V2_BAR_BAD;
  if (dim) fill = v2Blend(fill, C565(0x1e, 0x26, 0x46), 102);  // asleep: 40% toward the night
  V2Seg rim = v2Seg(V2_BAR_RIN - V2_BAR_RIM, V2_BAR_ROUT + V2_BAR_RIM, a0, a1);
  V2Seg track = v2Seg(V2_BAR_RIN, V2_BAR_ROUT, a0, a1);
  V2Seg full = v2Seg(V2_BAR_RIN, V2_BAR_ROUT, f0, f1);
  const uint16_t tcol = V2_TRACK;
  const int ra = V2_RIM_A, ta = V2_TRACK_A;
  int x0, y0, x1, y1;
  v2SegBox(V2_BAR_ROUT + V2_BAR_RIM, a0, a1, (V2_BAR_ROUT - V2_BAR_RIN) / 2.0f + V2_BAR_RIM, x0, y0, x1, y1);
#ifdef BOARD_HOST
  {
    const float rm = (V2_BAR_RIN + V2_BAR_ROUT) / 2.0f, h = (V2_BAR_ROUT - V2_BAR_RIN) / 2.0f;
    const V2Arc aRim = v2ArcOf(rm, h + V2_BAR_RIM, a0, a1), aTrack = v2ArcOf(rm, h, a0, a1), aFull = v2ArcOf(rm, h, f0, f1);
    (void)rim; (void)track; (void)full;
    for (int y = y0; y <= y1 + 1 && y < 466; y++) {
      float fy = y + 0.5f - CY;
      for (int x = x0; x <= x1 + 1 && x < 466; x++) {
        float fx = x + 0.5f - CX;
        int cr = v2ArcCover(aRim, fx, fy);
        if (!cr) continue;
        uint16_t &p = fb[y * 466 + x];
        p = v2Blend(p, tcol, ra * cr >> 8);
        int ct = v2ArcCover(aTrack, fx, fy);
        if (ct) p = v2Blend(p, tcol, ta * ct >> 8);
        int cf = v2ArcCover(aFull, fx, fy);
        if (cf) p = v2Blend(p, fill, cf);
      }
    }
  }
  v2BarLabel(fb, lab, (a0 + a1) / 2, UI_WHITE);
  return;
#endif
  // its cells (V2Cells), worked out again only when its value changes: kind 0 the soft rim, 1 the track, 2 the fill
  const int bi = (int)(&b - V2_BARS) & 3;
  static V2Cells cells[4];
  static int16_t cellsVal[4] = { -1, -1, -1, -1 };
  if (cellsVal[bi] != val || !cells[bi].row) {
    v2CellsBuild(cells[bi], x0, y0, x1, y1, [&](int x, int y) {
      float fy = y + 1 - CY, fx = x + 1 - CX, r2 = fx * fx + fy * fy;
      if (!v2In(rim, fx, fy, r2)) return -1;
      if (v2In(full, fx, fy, r2)) return 2;
      return v2In(track, fx, fy, r2) ? 1 : 0;
    });
    cellsVal[bi] = val;
  }
  V2Lut edge, in;
  v2LutStart(edge);
  v2LutBlend(edge, tcol, ra);
  in = edge;
  v2LutBlend(in, tcol, ta);
  const V2Lut *lut[3] = { &edge, &in, nullptr };
  const uint16_t paint[3] = { 0, 0, fill };
  v2CellsDraw(fb, cells[bi], lut, paint);
#ifdef KNOMI_RIM  // the Knomi: the label over its rim's shadow (knomi_rim.h), so it reads as before
  {
    // its box: the letters along the bar (12 px each, 18 a kana or hangul) and their edge, with room to spare
    const float D = 0.01745329f, rm = (V2_BAR_RIN + V2_BAR_ROUT) / 2.0f, mid = (a0 + a1) / 2.0f;
    int n = 0;
    for (const char *p = lab; *p; p += v2Utf8Len(p)) n++;
    float half = ((gCjkFont ? 18 : 12) * n / 2.0f + 10) / rm;
    int bx0 = 466, by0 = 466, bx1 = 0, by1 = 0;
    for (int k = 0; k <= 8; k++)
      for (int rr = -16; rr <= 16; rr += 32) {
        float a = mid * D - half + 2 * half * k / 8;
        int px = (int)(CX + (rm + rr) * cosf(a)), py = (int)(CY + (rm + rr) * sinf(a));
        bx0 = px < bx0 ? px : bx0, by0 = py < by0 ? py : by0, bx1 = px > bx1 ? px : bx1, by1 = py > by1 ? py : by1;
      }
    bx0 -= 4, by0 -= 4, bx1 += 4, by1 += 4;
    if (gCjkFont || !v2BarLabelKept(fb, bi, lab, mid, bx0, by0, bx1, by1)) {  // (Japanese and Korean: drawn as ever)
      bool kept = knomiLiftKeep(fb, bx0, by0, bx1, by1);
      v2BarLabel(fb, lab, mid, UI_WHITE);
      if (kept) knomiLiftMark(fb, bx0, by0, bx1, by1);
    }
  }
#else
  v2BarLabel(fb, lab, (a0 + a1) / 2, UI_WHITE);
#endif
}

static void v2DrawBars() {
  uint16_t *fb = (uint16_t *)gfx->getFramebuffer();
  bool dim = pet.sleeping;
  if (gGrid >= 12 && gGrid <= 15) {  // today's bars on the rim, sharp (grid_v2.h; 14: the tallest at 2; 15: lower)
    gRimBar(0, pet.fullness, T(S_BAR_FOOD), dim);
    gRimBar(1, pet.joy, T(S_BAR_JOY), dim);
    gRimBar(2, pet.energy, T(S_BAR_ENE), dim);
    gRimBar(3, pet.hygiene, T(S_BAR_HYG), dim);
    return;
  }
  if (gGrid >= 8) {  // (on the buttons, bubbles by its head, or upright bars over the bag: grid_v2.h)
    if (gGrid == 11) gUprightBars();
    return;
  }
  if (G_HUD2) {  // the 2 px grid: four circles, two each side (grid_v2.h)
    int st = gGrid == 7 ? 6 : G_SHARP ? 4 : gGrid - 2;
    gGauge(0, pet.fullness, dim, st);
    gGauge(1, pet.joy, dim, st);
    gGauge(2, pet.energy, dim, st);
    gGauge(3, pet.hygiene, dim, st);
    return;
  }
  if (gGrid) {  // the pixel grid: in whole cells, a picture for each (grid_v2.h)
    gBar(0, pet.fullness, dim);
    gBar(1, pet.joy, dim);
    gBar(2, pet.energy, dim);
    gBar(3, pet.hygiene, dim);
    return;
  }
#ifdef KNOMI_RIM
  knomiLiftClear();  // (the labels mark what goes over the rim's shadow)
#endif
  v2Bar(fb, V2_BARS[0], pet.fullness, T(S_BAR_FOOD), dim);
  v2Bar(fb, V2_BARS[1], pet.joy, T(S_BAR_JOY), dim);
  v2Bar(fb, V2_BARS[2], pet.energy, T(S_BAR_ENE), dim);
  v2Bar(fb, V2_BARS[3], pet.hygiene, T(S_BAR_HYG), dim);
}

// ---------- the icons ----------

// The band's see-through ink: white on a dark scene, the track on a light one; ra over all of it (its 3 px edge
// has only that), ta more inside. The radial menu's ring has it too (radial_v2.h).
static void v2BandInk(uint16_t &col, int &ra, int &ta) {
  bool dark = v2DarkScene();
  col = dark ? UI_WHITE : V2_TRACK;
  ra = dark ? 26 : V2_RIM_A;  // white at 10% and 12%
  ta = dark ? 31 : V2_TRACK_A;
}
// The band under the five icons: one curved see-through strip, its round ends on the bag and the drop.
// It takes the place of the shadows under them.
static void v2DrawBand() {
  if (gGrid) {  // the pixel grid: in whole cells (grid_v2.h)
    uint16_t gc;
    int gra, gta;
    v2BandInk(gc, gra, gta);
    gBand(gc, gra, gta, gStep());
    return;
  }
  uint16_t *fb = (uint16_t *)gfx->getFramebuffer();
  V2Seg rim = v2Seg(V2_BAND_RIN - 3, V2_BAND_ROUT + 3, V2_BAND_A0, V2_BAND_A1);
  V2Seg band = v2Seg(V2_BAND_RIN, V2_BAND_ROUT, V2_BAND_A0, V2_BAND_A1);
  uint16_t col;
  int ra, ta;
  v2BandInk(col, ra, ta);
  int x0, y0, x1, y1;
  v2SegBox(V2_BAND_ROUT + 3, V2_BAND_A0, V2_BAND_A1, (V2_BAND_ROUT - V2_BAND_RIN) / 2.0f + 3, x0, y0, x1, y1);
#ifdef BOARD_HOST
  // a computer and the web: a pixel at a time, its edges soft, as the bars (v2ArcCover(); Fedor: "Yes, smooth them too")
  const float rm = (V2_BAND_RIN + V2_BAND_ROUT) / 2.0f, h = (V2_BAND_ROUT - V2_BAND_RIN) / 2.0f;
  const V2Arc aRim = v2ArcOf(rm, h + 3, V2_BAND_A0, V2_BAND_A1), aBand = v2ArcOf(rm, h, V2_BAND_A0, V2_BAND_A1);
  (void)rim;
  (void)band;
  for (int y = y0; y <= y1 + 1 && y < 466; y++) {
    float fy = y + 0.5f - CY;
    for (int x = x0; x <= x1 + 1 && x < 466; x++) {
      float fx = x + 0.5f - CX;
      int cr = v2ArcCover(aRim, fx, fy);
      if (!cr) continue;
      uint16_t &p = fb[y * 466 + x];
      p = v2Blend(p, col, ra * cr >> 8);
      int cb = v2ArcCover(aBand, fx, fy);
      if (cb) p = v2Blend(p, col, ta * cb >> 8);
    }
  }
#else
  // its cells, worked out once (V2Cells): kind 0 the soft edge only, 1 inside the band
  static V2Cells cells;
  if (!cells.row)
    v2CellsBuild(cells, x0, y0, x1, y1, [&](int x, int y) {
      float fy = y + 1 - CY, fx = x + 1 - CX, r2 = fx * fx + fy * fy;
      if (!v2In(rim, fx, fy, r2)) return -1;
      return v2In(band, fx, fy, r2) ? 1 : 0;
    });
  V2Lut edge, in;
  v2LutStart(edge);
  v2LutBlend(edge, col, ra);
  in = edge;
  v2LutBlend(in, col, ta);
  const V2Lut *lut[2] = { &edge, &in };
  v2CellsDraw(fb, cells, lut, nullptr);
#endif
}

// The icons on their circle. Asleep, all but the moon are slate shadows: ink would vanish on the band. With the
// backpack open, all but the bag are (the band over them has no tail pointing at the bag).
static void v2RepelBagBadge(int cx, int cy);  // (repel_v2.h, below: the Repel)
static bool v2RepelSeat();
static void v2RepelSeatDraw(int cx, int cy);
// a Game Boy colour (V2_GB_KEY), as 565
static uint16_t v2GbCol(char ch) {
  uint32_t c = 0x1B1B25;
  for (const V2GbKey &k : V2_GB_KEY)
    if (k.ch == ch) c = k.rgb;
  return (uint16_t)(((c >> 8) & 0xF800) | ((c >> 5) & 0x07E0) | ((c >> 3) & 0x1F));
}
// the games icon, the Game Boy (sprites_v2.h), in its own colours: its top left at (x, y), cells of s px
static void v2GbIcon(int x, int y, int s) {
  for (int j = 0; j < HOME_ICON_N; j++) {
    const char *row = SPR_V2_HOME_GB[j];
    for (int i = 0; row[i]; i++) {
      if (row[i] == '.') continue;
      int n = 1;
      while (row[i + n] == row[i]) n++;
      gfx->fillRect(x + i * s, y + j * s, n * s, s, v2GbCol(row[i]));
      i += n - 1;
    }
  }
}
// A home icon at 4x, its outline whole, 4 px as the backpack's foods have it (Fedor: "match the outline to the current
// berry icons so they look like they came from the same icon pack"; for a while it was cut to 2 px so they wouldn't
// touch, and they're further apart instead). A gap inside the outline that the outside can't reach is the outline's
// ink too: the line between the bag's strap and its body ("the backpack lost its black line for the strap"). Its top
// left at (x, y); mode 0 its own colours, 1 all in flat, 2 the Game Boy's.
static void v2IconTrim(const char *const *map, int x, int y, int mode, uint16_t flat) {
  const int N = HOME_ICON_N, W = N + 2;
  // (on the stack, not static: internal RAM is what the Wi-Fi and the relay's TLS need)
  uint32_t out[N + 2] = {};  // the outside, a bit a cell: the empty cells reached from the edge (a ring round it)
  int16_t stk[(N + 2) * (N + 2)];
  x = G_W4 ? SNAP4(x) : SNAP2(x);  // (the pixel grid: on its cells)
  y = G_W4 ? SNAP4(y) : SNAP2(y);
  auto empty = [&](int r, int c) { return r < 0 || c < 0 || r >= N || c >= N || map[r][c] == '.'; };
  int sp = 0;
  out[0] = 1;
  stk[sp++] = 0;
  static const int8_t D4[4][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
  while (sp) {
    int v = stk[--sp], r = v / W, c = v % W;
    for (const auto &d : D4) {
      int rr = r + d[0], cc = c + d[1];
      if (rr < 0 || cc < 0 || rr >= W || cc >= W || (out[rr] >> cc & 1) || !empty(rr - 1, cc - 1)) continue;
      out[rr] |= 1u << cc;
      stk[sp++] = (int16_t)(rr * W + cc);
    }
  }
  if (G_FINE) {  // the 2 px grid: the same icon, Scale2x'd into 2 px cells
    gScale2x(N, N,
             [&](int c, int r) -> int32_t {
               if (c < 0 || r < 0 || c >= N || r >= N) return -1;
               char ch = map[r][c];
               if (ch == '.' && !(out[r + 1] >> (c + 1) & 1)) ch = 'k';
               if (ch == '.') return -1;
               return mode == 1 ? flat : mode == 2 ? v2GbCol(ch) : spriteColor(ch);
             },
             [&](int oy, const int32_t *o, int n) {
               gRuns(o, n, [&](int c0, int len, int32_t k) { gfx->fillRect(x + c0 * 2, y + oy * 2, len * 2, 2, (uint16_t)k); });
             });
    return;
  }
  for (int r = 0; r < N; r++) {
    int run = 0;
    int32_t runCol = -1;
    for (int c = 0; c <= N; c++) {
      int32_t col = -1;
      if (c < N) {
        char ch = map[r][c];
        if (ch == '.' && !(out[r + 1] >> (c + 1) & 1)) ch = 'k';  // a gap shut in by the icon: outline ink
        if (ch != '.') col = mode == 1 ? flat : mode == 2 ? v2GbCol(ch) : spriteColor(ch);
      }
      if (col == runCol) continue;
      if (runCol >= 0) gfx->fillRect(x + run * V2_ICON_S, y + r * V2_ICON_S, (c - run) * V2_ICON_S, V2_ICON_S, (uint16_t)runCol);
      run = c;
      runCol = col;
    }
  }
}
static void v2DrawIcons() {
  bool bag = feedMenuUntil != 0;  // the backpack open: all but the bag go dim, as they do while it sleeps (Fedor)
  for (int i = 0; i < BTN_COUNT; i++) {
    int x = buttons[i].cx - BTN_HALF, y = buttons[i].cy - BTN_HALF;
    bool flat = (pet.sleeping && i != BTN_LIGHT) || (bag && i != 0);
    V2_HOVER(x, y, 2 * BTN_HALF, 2 * BTN_HALF);  // under the mouse: lifted (hover_v2.h)
    v2IconTrim(buttons[i].icon, x, y, flat ? 1 : buttons[i].icon == SPR_V2_HOME_GB ? 2 : 0, C565(0x3a, 0x4a, 0x5a));
  }
  V2_HOVER(buttons[0].cx - BTN_HALF, buttons[0].cy - BTN_HALF, 2 * BTN_HALF, 2 * BTN_HALF);  // (lifted with the bag)
  v2RepelBagBadge(buttons[0].cx + 30, buttons[0].cy - 30);  // a Repel running: the minutes left, on the bag
  if (gGrid == 8 && !bag) {  // each need over the button that sees to it (grid_v2.h)
    static const int8_t BI[4] = { 0, 1, 3, 4 };  // FOOD: the bag, JOY: the Game Boy, ENE: the moon, HYG: the drop
    uint8_t v[4] = { pet.fullness, pet.joy, pet.energy, pet.hygiene };
    for (int i = 0; i < 4; i++) gHpBar(buttons[BI[i]].cx, buttons[BI[i]].cy - BTN_HALF - 12, v[i], pet.sleeping);
  }
}

// ---------- the header ----------

// The Pokemon's name, big: size 4 (it was 3 in bold: on the Knomi a size 3 pixel is a pixel and a half wide, its
// strokes 2 and 3 Knomi pixels by turns; Fedor: as crisp as the battles). It must stay 240 px wide to clear the FOOD
// and JOY bars: an 11-letter nickname has its letters a Knomi pixel closer (22 px apart, not 24). Japanese and
// Korean as they were: size 4 where it fits, else 3
static void v2NameText(const char *name, int y) {
  setSize(4);
  int w = textW(name, 4);
  if (gCjkFont) {
    int ns = w <= 260 ? 4 : 3;
    setSize(ns);
    setCur(centerX(name, ns), ns == 4 ? y - 4 : y);
    printT(name);
    return;
  }
  if (w <= 240) {
    setCur(centerX(name, 4), y);
    printT(name);
    return;
  }
  int n = (int)strlen(name), step = 22, x = CX - (n * step - 6) / 2;  // (a letter's ink is 20 px)
  char c[2] = { 0, 0 };
  for (int i = 0; i < n; i++) {
    c[0] = name[i];
    setCur(x + i * step, y);
    printT(c);
  }
}

// The battery on the top line: its outline on the 2 px grid with the level inside, then the percentage, the two
// centred together. The icon in the ink colour, amber under 40%, red under 15% (as the original look had it), green
// with a bolt in place of the level while it charges.
#define V2_BAT_W 28  // the body (its tip is 4 px more)
#define V2_BAT_H 14  // as tall as the digits beside it
static void v2Battery(int pct, bool charging, int y) {
  char t[6];
  snprintf(t, sizeof(t), "%d%%", pct);
  bool cjk = classicFontBegin();  // digits and % in the classic font, as the clock has them
  setSize(2);
  int x = SNAP2(CX - (V2_BAT_W + 4 + 6 + textW(t, 2)) / 2);
  uint16_t ink = inkColor();
  uint16_t col = charging ? UI_BAR_OK : pct >= 40 ? ink : pct >= 15 ? UI_BAR_WARN : UI_BAR_BAD;
  gfx->fillRect(x + 2, y, V2_BAT_W - 4, 2, col);  // the outline, 2 px, its corners cut
  gfx->fillRect(x + 2, y + V2_BAT_H - 2, V2_BAT_W - 4, 2, col);
  gfx->fillRect(x, y + 2, 2, V2_BAT_H - 4, col);
  gfx->fillRect(x + V2_BAT_W - 2, y + 2, 2, V2_BAT_H - 4, col);
  gfx->fillRect(x + V2_BAT_W, y + 4, 4, V2_BAT_H - 8, col);  // the tip
  if (charging) {  // a bolt in 2 px cells across the inside, which is 12 cells by 5
    static const uint8_t BOLT[5][2] = { { 6, 7 }, { 5, 6 }, { 4, 7 }, { 5, 6 }, { 4, 5 } };  // each row's first and last cell
    for (int r = 0; r < 5; r++)
      gfx->fillRect(x + 2 + BOLT[r][0] * 2, y + 2 + r * 2, (BOLT[r][1] - BOLT[r][0] + 1) * 2, 2, C565(0xff, 0xd9, 0x4a));
  } else {  // the level: 20 by 6, 2 px in from the outline
    int fw = SNAP2((V2_BAT_W - 8) * pct / 100);
    if (pct > 0 && fw < 2) fw = 2;
    if (fw) gfx->fillRect(x + 4, y + 4, fw, V2_BAT_H - 8, col);
  }
  gfx->setTextColor(ink);
  setCur(x + V2_BAT_W + 4 + 6, y);
  printT(t);
  classicFontEnd(cjk);
}

// the time for the home's clock, read once a second (on the Waveshare the clock is read over I2C): 0 before it's known
static uint32_t v2ClockEpoch() {
  static uint32_t at = 0, e = 0;
  uint32_t now = millis();
  if (!at || now - at >= 1000) {
    at = now ? now : 1;
    e = rtcEpoch();
  }
  return e;
}

// While your Pokemon sleeps the clock glides down from the top to between it and the icons, big (Fedor: "When the
// pokemon is asleep and the music drifts away, lets have the clock move from the top to the spot above where the icons
// sit but below your pokemon and larger. That way, when a device is on your desk and in rest mode, it becomes a
// clock"). When it wakes, the big clock fades out where it is and the clock is back on top as soon as it's gone
// (Fedor: the glide back up "is just too jarring to move across over your Pokemon ... let's just do that fade
// effect"; the way down "lets you know what happened. Not very jarring ... Maybe just increase that speed a little").
// Already down if it was asleep when the game started. Only on a device (the Knomi, the Waveshare): it's a bedside
// clock there
#define V2_SLEEP_CLOCK_Y 280      // the big clock's top, asleep: between its feet (and shadow) and the icons
#define V2_SLEEP_CLOCK_MS 900     // the glide down (it was 1200)
#define V2_SLEEP_CLOCK_FADE_MS 400  // the fade on waking
// where the clock is (0 on top, 1 down) and how solid the big one is (256: solid; less: fading out on waking)
static float v2SleepClockP(int *alpha = nullptr) {
  static int8_t down = -1;  // -1: not seen yet
  static uint32_t at = 0;
  static float from = 1;    // where the big clock was when it woke: it fades out there
#ifdef BOARD_HOST
  bool want = false;  // a computer and the web: it stays on top (Fedor: it "looks kind of wacky" there; on the Knomi "it
                      // looks proper and like it belongs")
#else
  bool want = pet.sleeping && !pet.ceremony && !pet.isEgg();
#endif
  uint32_t now = millis();
  float t = (now - at) / (float)(down > 0 ? V2_SLEEP_CLOCK_MS : V2_SLEEP_CLOCK_FADE_MS);
  if (t > 1) t = 1;
  if (down < 0) {
    down = want;
    at = now - V2_SLEEP_CLOCK_MS - V2_SLEEP_CLOCK_FADE_MS;
    t = 1;
  } else if (want != (down > 0)) {
    if (!want) from = t * t * (3 - 2 * t);  // woken, mid-glide too: it fades out from where it got to
    down = want;
    at = now;
    t = 0;
  }
  if (alpha) *alpha = 256;
  if (down) return t * t * (3 - 2 * t);  // eased in and out
  if (t >= 1) return 0;  // faded out: on top again
  if (alpha) *alpha = (int)((1 - t) * 256);
  return from;
}

// the clock's characters straight from the font, each font pixel a d x d block blended over what's under it (a, of
// 256): the fade on waking, which the text routines can't draw see-through
static void v2FadeText(int x, int y, const char *s, int d, uint16_t col, int a) {
  uint16_t *fb = (uint16_t *)gfx->getFramebuffer();
  for (int i = 0; s[i]; i++)
    for (int cx = 0; cx < 5; cx++) {
      uint8_t bits = GLCD_FONT[(uint8_t)s[i] * 5 + cx];
      for (int cy = 0; cy < 8; cy++) {
        if (!(bits >> cy & 1)) continue;
        int px = x + (i * 6 + cx) * d, py = y + cy * d;
        for (int yy = py; yy < py + d; yy++)
          for (int xx = px; xx < px + d; xx++)
            if (xx >= 0 && yy >= 0 && xx < 466 && yy < 466) fb[yy * 466 + xx] = v2Blend(fb[yy * 466 + xx], col, a);
      }
    }
}

// The big clock, asleep: h:mm big and AM/PM small beside it, their bottoms level, as the clock screen's
// (drawBigTimeAt()) but smaller, in white on a dark shadow so it reads on the dimmed night. Drawn after the icons, so a
// poop under it never covers the time. Each minute it moves a pixel or two round a small loop, so an AMOLED panel
// isn't holding the same bright pixels all night
static void v2SleepClockDraw() {
  int alpha;
  float p = v2SleepClockP(&alpha);
  uint32_t e = v2ClockEpoch();
  if (p <= 0 || !e || alpha <= 0) return;
  int h = (e / 3600) % 24;
  char t[8];
  snprintf(t, sizeof(t), "%d:%02d", clock12Hour(h), (int)((e / 60) % 60));
  const char *ap = h < 12 ? "AM" : "PM";
#ifdef BOARD_HOST
  int d = 2 + (int)lroundf(4 * p);  // the digits' size: 2 on top (as the clock there), 6 down
#else
  int d = 2 + 2 * (int)lroundf(2 * p);  // even sizes only, so each font pixel lands whole on the Knomi
#endif
  static const int8_t DX[8] = { 0, 2, 4, 2, 0, -2, -4, -2 }, DY[8] = { 0, -2, 0, 2, 0, -2, 0, 2 };
  int k = (e / 60) % 8;
  int tw = textW(t, d) - d, aw = textW(ap, 2) - 2, gap = 10;  // (the widths without the blank after the last letter)
  int x0 = CX - (tw + gap + aw) / 2 + (int)lroundf(DX[k] * p);
  if (t[0] == '1') x0 -= d / 2;  // a 1's ink sits right of its cell's middle
  int y0 = V2_CLOCK_Y + (int)lroundf((V2_SLEEP_CLOCK_Y - V2_CLOCK_Y + DY[k]) * p);
  x0 = SNAP2(x0);
  y0 = SNAP2(y0);
  int ax = SNAP2(x0 + tw + gap), ay = y0 + 7 * d - 14;  // the bottoms of their ink level
  const uint16_t shade = C565(0x0a, 0x0e, 0x1e);
  if (alpha < 256) {  // waking: fading out where it is
    for (int s = 1; s >= 0; s--) {
      v2FadeText(x0 + 2 * s, y0 + 2 * s, t, d, s ? shade : UI_WHITE, alpha);
      v2FadeText(ax + 2 * s, ay + 2 * s, ap, 2, s ? shade : UI_WHITE, alpha);
    }
    return;
  }
  bool cjk = classicFontBegin();
  for (int s = 1; s >= 0; s--) {  // the shadow, then the time
    gfx->setTextColor(s ? shade : UI_WHITE);
    setSize(d);
    setCur(x0 + 2 * s, y0 + 2 * s);
    printT(t);
    setSize(2);
    setCur(ax + 2 * s, ay + 2 * s);
    printT(ap);
  }
  classicFontEnd(cjk);
}

// The clock on top (asleep, it's down under your Pokemon: v2SleepClockDraw()), then the level, the name (big and
// bold) and the status. On a board with a battery (the Waveshare 2.1) the battery takes the clock's place on top
// (Fedor: "We need to find a place to show battery level. Maybe instead of the clock at the top of the screen"); the
// time is on the clock page, and asleep it still comes down under your Pokemon. The Knomi and the computers have no
// battery, so they keep the clock. No streak flame (it's on the card).
static void v2Header(const char *name, uint16_t nameColor, const char *msg, const char *level) {
  static uint32_t batAt = 0;
  static int bat = -1;
  static bool charging = false;
  uint32_t now = millis();
  if (!batAt || now - batAt >= 1000) {  // once a second, as the clock
    batAt = now ? now : 1;
    bat = batPercent();  // -1: no battery (or none connected): the clock
    charging = bat >= 0 && batCharging();
  }
  uint32_t e = v2ClockEpoch();
  float sleepP = v2SleepClockP();
  if (G_HUD2) {  // the 2 px grid: the clock, the level and the mood as ever (size 2 is the grid's own), on even pixels;
                 // the name Scale2x'd (grid_v2.h), or when sharp at 4 on the world's grid
    uint16_t ink = inkColor();
    gfx->setTextColor(ink);
    setSize(2);
    if (e) {
      char clk[12];
      int h = (e / 3600) % 24;
      snprintf(clk, sizeof(clk), "%d:%02d %s", clock12Hour(h), (int)((e / 60) % 60), h < 12 ? "AM" : "PM");
      setCur(SNAP2(centerX(clk, 2)), V2_CLOCK_Y);
      printT(clk);
    }
    if (level) {
      setCur(SNAP2(centerX(level, 2)), V2_LEVEL_Y);
      printT(level);
    }
    if (G_SHARP) {
      gfx->setTextColor(nameColor);
      setSize(4);
      setCur(SNAP4(centerX(name, 4)), V2_NAME_Y);
      printT(name);
      gfx->setTextColor(ink);
    } else {
      gNameFine(name, V2_NAME_Y, nameColor, textW(name, 4));
    }
    setSize(2);
    setCur(SNAP2(centerX(msg, 2)), V2_STATUS_Y);
    printT(msg);
    return;
  }
  if (gGrid) {  // the pixel grid: the small font for the clock, the level and the mood, the name in the big one, all on
                // the cells (grid_v2.h)
    uint16_t ink = inkColor();
    if (e) {
      char clk[12];
      int h = (e / 3600) % 24;
      snprintf(clk, sizeof(clk), "%d:%02d %s", clock12Hour(h), (int)((e / 60) % 60), h < 12 ? "AM" : "PM");
      gTextC(clk, 8, ink);
    }
    if (level) gTextC(level, 32, ink);
    gfx->setTextColor(nameColor);
    setSize(4);
    setCur(SNAP4(centerX(name, 4)), 56);
    printT(name);
    gTextC(msg, 92, ink);
    return;
  }
  gfx->setTextColor(inkColor());
  if (bat >= 0) {
    if (sleepP <= 0 || sleepP >= 0.1f) v2Battery(bat, charging, V2_CLOCK_Y);  // (not while the sleep clock leaves it)
  } else if (e && sleepP <= 0) {  // (no time yet: no clock)
    char clk[12];
    int h = (e / 3600) % 24;
    snprintf(clk, sizeof(clk), "%d:%02d %s", clock12Hour(h), (int)((e / 60) % 60), h < 12 ? "AM" : "PM");
    bool cjk = classicFontBegin();  // digits and AM/PM in the classic font, as on the clock screen
    setSize(2);
    setCur(centerX(clk, 2), V2_CLOCK_Y);
    printT(clk);
    classicFontEnd(cjk);
  }
  if (level) {
    setSize(2);
    setCur(centerX(level, 2), V2_LEVEL_Y);
    printT(level);
  }
  gfx->setTextColor(nameColor);
  v2NameText(name, V2_NAME_Y);
  gfx->setTextColor(inkColor());
  setSize(2);
  setCur(centerX(msg, 2), V2_STATUS_Y);
  printT(msg);
}

// ---------- the text box and the food picker ----------

#define V2_RIM C565(0x3a, 0x4a, 0x5a)   // panels' and buttons' dark rim
#define V2_LINE C565(0xa8, 0xd8, 0xe8)  // the soft line inside a panel

// The V2 panel, a Pokemon-style text box: white, a 3 px dark rim, a soft 2 px line inside. x1 and y1 are
// inside it, as in the mockups.
static void v2Panel(int x0, int y0, int x1, int y1, int r) {
  int w = x1 - x0 + 1, h = y1 - y0 + 1;
  gFillRR(x0 - 3, y0 - 3, w + 6, h + 6, r + 2, V2_RIM);
  gFillRR(x0, y0, w, h, r, UI_WHITE);
  int ri = r - 3 < 2 ? 2 : r - 3;
  gDrawRR(x0 + 3, y0 + 3, w - 6, h - 6, ri, V2_LINE);
  gDrawRR(x0 + 4, y0 + 4, w - 8, h - 8, ri > 1 ? ri - 1 : 1, V2_LINE);
}

// a badge's number, in the classic font in every language, centred on its disc as nearly as the 2 px grid lets
// it: by the digits' ink (their advance less the gap after the last) and rounded toward the middle, where the
// advance put them 1.5 px left and up of it (Fedor: "make sure the numbers above icons and balls are all
// centered in their circle")
static void v2BadgeNum(int cx, int cy, const char *b) {
  bool cjk = classicFontBegin();
  setSize(2);
  int ink = textW(b, 2) - 2;
  setCur((cx - ink / 2 + 1) & ~1, (cy - 6) & ~1);
  printT(b);
  classicFontEnd(cjk);
}

// a count on a red disc with a dark rim (the candies left today)
static void v2CountBadge(int cx, int cy, int n) {
  char b[8];
  snprintf(b, sizeof(b), "%d", n);
  gFillCircle(cx, cy, 12, V2_RIM);
  gFillCircle(cx, cy, 10, UI_BAR_BAD);
  gfx->setTextColor(UI_WHITE);
  v2BadgeNum(cx, cy, b);
}

// The backpack's seats: the foods (the candy while there are any left today), then the Repel's while you hold one
// or one runs, right of the candy, along an arc over the icons, centred under your Pokemon (Fedor), so it stays in
// view and what you tap is seen dropping onto it
static int v2FeedFoods() { return pet.canHaveCandy() ? 4 : 3; }
static int v2FeedCount() { return v2FeedFoods() + (v2RepelSeat() ? 1 : 0); }
// from one seat to the next (degrees round the seats' circle): V2_FEED_STEP px, or less so the ends stay in the span
static float v2FeedStepDeg() {
  int n = v2FeedCount();
  float d = V2_FEED_STEP * 57.29578f / V2_FEED_R;
  if (n > 1 && d * (n - 1) > 2 * V2_FEED_SPAN) d = 2.0f * V2_FEED_SPAN / (n - 1);
  if (n > 1 && d * (n - 1) < 2 * V2_FEED_SPAN_MIN) d = 2.0f * V2_FEED_SPAN_MIN / (n - 1);
  return d;
}
// seat i's direction from the seats' circle's centre (degrees, 0 right, 90 down): the first on the left
static float v2FeedDeg(int i) { return 90 + (v2FeedCount() - 1 - 2 * i) * v2FeedStepDeg() / 2; }
static void v2FeedSeat(int i, int &cx, int &cy) {  // seat i's centre, on the 2 px grid
  float a = v2FeedDeg(i) * 0.01745329f;
  cx = SNAP2(V2_FEED_CX + (int)lroundf(V2_FEED_R * cosf(a)));
  cy = SNAP2(V2_FEED_CY + (int)lroundf(V2_FEED_R * sinf(a)));
}
static int v2FeedAt(int16_t x, int16_t y) {  // the seat under a tap (within half a step of its centre), or -1
  int h = (int)(v2FeedStepDeg() * V2_FEED_R / 114.5916f);
  if (h > 48) h = 48;  // (three seats far apart: a tap between them is off it, and closes it)
  for (int i = 0, n = v2FeedCount(); i < n; i++) {
    int cx, cy;
    v2FeedSeat(i, cx, cy);
    if ((x - cx) * (x - cx) + (y - cy) * (y - cy) <= h * h) return i;
  }
  return -1;
}
#ifdef BOARD_HOST
void v2HostFeedSeat(int i, int *x, int *y) { v2FeedSeat(i, *x, *y); }  // (for the screenshot tool)
#endif
// is (px, py) inside the triangle a, b, c (either way round)?
static bool v2InTri(float px, float py, float ax, float ay, float bx, float by, float cx, float cy) {
  float d1 = (px - bx) * (ay - by) - (ax - bx) * (py - by);
  float d2 = (px - cx) * (by - cy) - (bx - cx) * (py - cy);
  float d3 = (px - ax) * (cy - ay) - (cx - ax) * (py - ay);
  return !(((d1 < 0) || (d2 < 0) || (d3 < 0)) && ((d1 > 0) || (d2 > 0) || (d3 > 0)));
}

#define V2_FEED_RISE_MS 300   // the band rises out of the bag, a little past its place...
#define V2_FEED_SLIDE_MS 400  // ...settles back down onto it...
#define V2_FEED_PIP_MS 120    // ...then its pip grows down into the bag
#define V2_FEED_PIP_LEN 14
// the backpack's band's rim: its own green, darker (Fedor: it was the panels' slate, "a strange black outline")
#define V2_FEED_EDGE C565(0x2e, 0x78, 0x3e)
// the band's pip, len px long: a speech bubble's tail from its lower edge to the bag, in its green with its rim
// round it. It leaves the outer edge straight toward the bag, or the round end where the band stops short of it
static void v2FeedPip(const V2Seg &band, float a1, int len) {
  uint16_t *fb = (uint16_t *)gfx->getFramebuffer();
  const uint16_t green = C565(0x58, 0xb8, 0x68);
  float bx = buttons[0].cx, by = buttons[0].cy;
  float th = atan2f(by - V2_FEED_CY, bx - V2_FEED_CX) * 57.29578f, px, py, ux, uy;
  if (th <= a1) {  // over the band's edge
    ux = cosf(th * 0.01745329f), uy = sinf(th * 0.01745329f);
    px = V2_FEED_CX + ux * V2_FEED_ROUT, py = V2_FEED_CY + uy * V2_FEED_ROUT;
  } else {  // past its first seat: off the round end
    int ex, ey;
    v2FeedSeat(0, ex, ey);
    float dx = bx - ex, dy = by - ey, d = sqrtf(dx * dx + dy * dy);
    ux = dx / d, uy = dy / d;
    px = ex + ux * (V2_FEED_ROUT - V2_FEED_RIN) / 2, py = ey + uy * (V2_FEED_ROUT - V2_FEED_RIN) / 2;
  }
  float nx = -uy, ny = ux, hw = 9;
  float b0x = px - ux * 2, b0y = py - uy * 2, tx = px + ux * len, ty = py + uy * len;  // its base, inside the band
  float ia_x = b0x + nx * hw, ia_y = b0y + ny * hw, ib_x = b0x - nx * hw, ib_y = b0y - ny * hw;
  float oa_x = b0x + nx * (hw + 4), oa_y = b0y + ny * (hw + 4), ob_x = b0x - nx * (hw + 4), ob_y = b0y - ny * (hw + 4);
  float ot_x = tx + ux * 4, ot_y = ty + uy * 4;
  int x0 = (int)fminf(fminf(oa_x, ob_x), ot_x) - 2, x1 = (int)fmaxf(fmaxf(oa_x, ob_x), ot_x) + 2;
  int y0 = (int)fminf(fminf(oa_y, ob_y), ot_y) - 2, y1 = (int)fmaxf(fmaxf(oa_y, ob_y), ot_y) + 2;
#ifdef BOARD_HOST
  // a computer and the web: each pixel takes how much of it the tail and its rim cover (16 points in it), soft edges
  for (int y = y0; y <= y1 && y <= 465; y++)
    for (int x = x0; x <= x1 && x <= 465; x++) {
      if (x < 0 || y < 0) continue;
      int ni = 0, no = 0;
      for (int sy = 0; sy < 4; sy++)
        for (int sx = 0; sx < 4; sx++) {
          float cx = x + (sx + 0.5f) / 4, cy = y + (sy + 0.5f) / 4;
          if (v2InTri(cx, cy, ia_x, ia_y, ib_x, ib_y, tx, ty)) ni++;
          else if (v2InTri(cx, cy, oa_x, oa_y, ob_x, ob_y, ot_x, ot_y)) {
            float fx = cx - V2_FEED_CX, fy = cy - V2_FEED_CY;
            if (!v2In(band, fx, fy, fx * fx + fy * fy)) no++;
          }
        }
      uint16_t &p = fb[y * 466 + x];
      if (no) p = v2Blend(p, V2_FEED_EDGE, no * 16);
      if (ni) p = v2Blend(p, green, ni * 16);
    }
  return;
#endif
  for (int y = y0 & ~1; y <= y1 && y <= 464; y += 2)
    for (int x = x0 & ~1; x <= x1 && x <= 464; x += 2) {
      if (x < 0 || y < 0) continue;
      float cx = x + 1, cy = y + 1;
      if (v2InTri(cx, cy, ia_x, ia_y, ib_x, ib_y, tx, ty)) {
        v2Cell(fb, x, y, green, 256);
      } else if (v2InTri(cx, cy, oa_x, oa_y, ob_x, ob_y, ot_x, ot_y)) {
        float fx = cx - V2_FEED_CX, fy = cy - V2_FEED_CY;
        if (!v2In(band, fx, fy, fx * fx + fy * fy)) v2Cell(fb, x, y, V2_FEED_EDGE, 256);
      }
    }
}

// The food picker: a band in the bag's own green over the icons' band, curved as it is (Fedor: the straight
// bubble covered your Pokemon), with a darker green rim and a lighter green line inside; each item on a soft
// green seat (the candy with its count left today, the Repel with how many and its minutes while one runs).
// Opened, it slides up from below, a little past its place and back, and lands with a pip pointing down into
// the bag (Fedor: "show that the menu holding the fruit, candy, and repel, all came from the backpack")
static void v2DrawFoodPicker(int) {
  static const char *const *const FOOD[4] = { SPR_HOME_FOOD, SPR_BERRY_ORAN, SPR_BERRY_PINAP, SPR_CANDY };
  int foods = v2FeedFoods(), count = v2FeedCount();
  uint32_t e = millis() - v2FeedOpenT;
  int dy = 0;  // how far below its place it is
  if (e < V2_FEED_RISE_MS) {  // up from 110 px below to 6 px over, slowing (ease out)
    float u = 1 - e / (float)V2_FEED_RISE_MS;
    dy = SNAP2((int)lroundf(-6 + 116 * u * u * u));
  } else if (e < V2_FEED_SLIDE_MS) {  // and down onto its place: landed
    float s = (e - V2_FEED_RISE_MS) / (float)(V2_FEED_SLIDE_MS - V2_FEED_RISE_MS);
    dy = SNAP2((int)lroundf(-6 * (1 - s * s * (3 - 2 * s))));
  }
  float a0 = v2FeedDeg(count - 1), a1 = v2FeedDeg(0);  // its round ends centred on the last seat and the first
  const uint16_t green = C565(0x58, 0xb8, 0x68), line = C565(0x8f, 0xd6, 0x9a), seat = C565(0xa6, 0xd9, 0xae);
  V2Seg rim = v2Seg(V2_FEED_RIN - 3, V2_FEED_ROUT + 3, a0, a1), band = v2Seg(V2_FEED_RIN, V2_FEED_ROUT, a0, a1);
  V2Seg lineOut = v2Seg(V2_FEED_RIN + 3, V2_FEED_ROUT - 3, a0, a1), lineIn = v2Seg(V2_FEED_RIN + 6, V2_FEED_ROUT - 6, a0, a1);
  uint16_t *fb = (uint16_t *)gfx->getFramebuffer();
  // the box it fits in: every seat and the round ends' reach past them (half the band and its rim: 45 px; it was
  // 40, and cut the ends' rim off, Fedor: "its missing pieces"), down to the rim under the middle
  int x0 = 466, y0 = 466, x1 = 0, y1 = V2_FEED_CY + V2_FEED_ROUT + 4;
  for (int i = 0; i < count; i++) {
    int sx, sy;
    v2FeedSeat(i, sx, sy);
    if (sx - 50 < x0) x0 = sx - 50;
    if (sx + 50 > x1) x1 = sx + 50;
    if (sy - 50 < y0) y0 = sy - 50;
  }
  x0 &= ~1;
  y0 &= ~1;
  if (x0 < 0) x0 = 0;
  if (x1 > 464) x1 = 464;
#ifdef BOARD_HOST
  {  // a computer and the web: a pixel at a time, rim, band and line with soft edges (v2ArcCover(), as the bars)
    const float rm = (V2_FEED_RIN + V2_FEED_ROUT) / 2.0f, h = (V2_FEED_ROUT - V2_FEED_RIN) / 2.0f;
    const V2Arc aRim = v2ArcOf(rm, h + 3, a0, a1), aBand = v2ArcOf(rm, h, a0, a1), aOut = v2ArcOf(rm, h - 3, a0, a1),
                aIn = v2ArcOf(rm, h - 6, a0, a1);
    (void)rim;
    (void)lineOut;
    (void)lineIn;
    for (int y = y0; y <= y1 + 1; y++) {  // (y where it rests; it's drawn dy lower while it slides)
      int yy = y + dy;
      if (yy < 0 || yy > 465) continue;
      float fy = y + 0.5f - V2_FEED_CY;
      for (int x = x0; x <= x1 + 1 && x < 466; x++) {
        float fx = x + 0.5f - V2_FEED_CX;
        int cr = v2ArcCover(aRim, fx, fy);
        if (!cr) continue;
        uint16_t &p = fb[yy * 466 + x];
        p = v2Blend(p, V2_FEED_EDGE, cr);
        int cb = v2ArcCover(aBand, fx, fy);
        if (cb) p = v2Blend(p, green, cb);
        int cl = v2ArcCover(aOut, fx, fy) - v2ArcCover(aIn, fx, fy);
        if (cl > 0) p = v2Blend(p, line, cl);
      }
    }
  }
#else
  for (int y = y0; y <= y1; y += 2) {  // (y where it rests; it's drawn dy lower while it slides)
    if (y + dy < 0 || y + dy > 464) continue;
    float fy = y + 1 - V2_FEED_CY;
    for (int x = x0; x <= x1; x += 2) {
      float fx = x + 1 - V2_FEED_CX, r2 = fx * fx + fy * fy;
      if (!v2In(rim, fx, fy, r2)) continue;
      uint16_t c = !v2In(band, fx, fy, r2) ? V2_FEED_EDGE : v2In(lineOut, fx, fy, r2) && !v2In(lineIn, fx, fy, r2) ? line : green;
      v2Cell(fb, x, y + dy, c, 256);
    }
  }
#endif
  if (e >= V2_FEED_SLIDE_MS) {  // landed: the pip grows down into the bag
    uint32_t p = e - V2_FEED_SLIDE_MS;
    int len = p >= V2_FEED_PIP_MS ? V2_FEED_PIP_LEN : (int)(V2_FEED_PIP_LEN * p / V2_FEED_PIP_MS);
    if (len >= 4) v2FeedPip(band, a1, len);
  }
  int candyX = 0, candyY = 0;
  for (int i = 0; i < count; i++) {
    int cx, cy;
    v2FeedSeat(i, cx, cy);
    cy += dy;
    gFillCircle(cx, cy, V2_FEED_SEAT_R, seat);
    {
      V2_HOVER(cx - V2_FEED_SEAT_R, cy - V2_FEED_SEAT_R, 2 * V2_FEED_SEAT_R, 2 * V2_FEED_SEAT_R);  // under the mouse: lifted off its seat (hover_v2.h)
      if (i < foods) drawMap(FOOD[i], HOME_ICON_N, cx - V2_ICON_HALF, cy - V2_ICON_HALF, V2_ICON_S, false);
      else v2RepelSeatDraw(cx, cy);
    }
    if (i == 3) candyX = cx, candyY = cy;
  }
  if (foods == 4) {
    V2_HOVER(candyX - V2_FEED_SEAT_R, candyY - V2_FEED_SEAT_R, 2 * V2_FEED_SEAT_R, 2 * V2_FEED_SEAT_R);  // (lifted with its candy)
    v2CountBadge(candyX + 30, candyY - 37, pet.candiesLeft());
  }
}

// ---------- the scenes: the home's backdrop, in the Pokemon's Travel zone ----------
// All on a 4 px grid (one 8-bit pixel = 2 Knomi pixels), drawn the way the V2 mockups' scripts draw them
// (pixelhills.py, zones_px.py, mansion2.py; dusk and night as batch3.py's render_tod). Colours are
// 0xRRGGBB and mixed in 8-bit RGB, as there. Nothing in a scene moves yet, so it is drawn once into a
// buffer and copied in every frame; it's drawn again only when the zone or the time of day changes. While
// the Pokemon walks (step 4, walk_v2.h) the layers are drawn into strips of their own instead.

typedef uint32_t Rgb;
#define V2_W 466
#define Z_MEADOW 5  // after the five zones: while there's no Pokemon yet
static inline uint16_t sc565(Rgb c) { return ((c >> 8) & 0xF800) | ((c >> 5) & 0x07E0) | ((c >> 3) & 0x1F); }
static inline Rgb scRgb(int r, int g, int b) {
  r = r < 0 ? 0 : r > 255 ? 255 : r;
  g = g < 0 ? 0 : g > 255 ? 255 : g;
  b = b < 0 ? 0 : b > 255 ? 255 : b;
  return (Rgb)r << 16 | (Rgb)g << 8 | (Rgb)b;
}
static inline Rgb scMix(Rgb a, Rgb b, double t) {  // the mockups' lerp()
  int ar = a >> 16, ag = (a >> 8) & 255, ab = a & 255, br = b >> 16, bg = (b >> 8) & 255, bb = b & 255;
  return scRgb((int)(ar + (br - ar) * t), (int)(ag + (bg - ag) * t), (int)(ab + (bb - ab) * t));
}

static uint16_t *scFb;      // where the scene is drawn: the screen, or a walk layer's strip (walk_v2.h)
static int scW = V2_W, scH = V2_W, scDX = 0, scDY = 0;  // scFb is scW x scH; a screen point lands at x + scDX, y + scDY
static bool scKeyed = false;  // drawing a strip: never its "nothing here" colour (V2_STRIP_KEY)
#define V2_STRIP_KEY 0xF81F   // magenta, which no scene uses
static void scScreen() {      // draw on the screen
  scFb = (uint16_t *)gfx->getFramebuffer();
  scW = scH = V2_W;
  scDX = scDY = 0;
  scKeyed = false;
}
static uint8_t scGradeTod;  // 0: colours as given; 1, 2: a day scene's land at dusk or at night; 3, 4: a menu's room, dimmed
static Rgb scGrade(Rgb c) {
  if (!scGradeTod) return c;
  if (scGradeTod == 3) return scMix(c, 0x120E22, .58);  // the lights down (rooms2_px.py dim())
  if (scGradeTod == 4) return scMix(c, 0x120E22, .62);  // ...a little further, behind a medal's card
  int r = c >> 16, g = (c >> 8) & 255, b = c & 255;
  if (scGradeTod == 2) return scRgb((int)(r * .30 + 8), (int)(g * .36 + 12), (int)(b * .55 + 30));  // about a third of the light, toward blue
  return scMix(scRgb((int)(r * .94), (int)(g * .90), (int)(b * .84)), 0xFFAA6E, .16);                 // a warm wash
}
// a rectangle with both corners inside it, as PIL draws them
static void scRect(int x0, int y0, int x1, int y1, Rgb c) {
  x0 += scDX, x1 += scDX, y0 += scDY, y1 += scDY;
  if (x0 < 0) x0 = 0;
  if (y0 < 0) y0 = 0;
  if (x1 > scW - 1) x1 = scW - 1;
  if (y1 > scH - 1) y1 = scH - 1;
  if (x0 > x1 || y0 > y1) return;
  uint16_t v = sc565(scGrade(c));
  if (scKeyed && v == V2_STRIP_KEY) v ^= 0x20;
  for (int y = y0; y <= y1; y++) {
    uint16_t *p = scFb + y * scW + x0;
    for (int x = x0; x <= x1; x++) *p++ = v;
  }
}
static inline void scCell(int x, int y, Rgb c) { scRect(x, y, x + 3, y + 3, c); }

struct ScKey { char ch; Rgb c; };
static void scSprite(const char *const *rows, int nr, int x, int y, int s, const ScKey *keys, int nk) {
  if (G_FINE && s != 2 && s != 6) {  // the 2 px grid: drawn at 4 with twice the pixels, Scale2x'd into 2 px cells (one
                                     // drawn at 3: its smaller drawing; 2 and 6 are on this grid as they are)
    if (s == 3) rows = gSmallOf(rows, nr, s, x, y);
    x = SNAP2(x);
    y = SNAP2(y);
    int w = (int)strlen(rows[0]);
    gScale2x(w, nr,
             [&](int c, int r) -> int32_t {
               if (c < 0 || r < 0 || c >= w || r >= nr) return -1;
               for (int k = 0; k < nk; k++)
                 if (keys[k].ch == rows[r][c]) return k;
               return -1;
             },
             [&](int oy, const int32_t *o, int n) {
               gRuns(o, n, [&](int c0, int len, int32_t k) { scRect(x + c0 * 2, y + oy * 2, x + (c0 + len) * 2 - 1, y + oy * 2 + 1, keys[k].c); });
             });
    return;
  }
  if (G_W4) {  // the pixel grid: one cell a pixel, on the cells (a smaller drawing for some drawn at 3x: grid_v2.h)
    rows = gSmallOf(rows, nr, s, x, y);
    s = 4;
    x = SNAP4(x);
    y = SNAP4(y);
  }
  for (int j = 0; j < nr; j++)
    for (int i = 0; rows[j][i]; i++)
      for (int k = 0; k < nk; k++)
        if (keys[k].ch == rows[j][i]) {
          scRect(x + i * s, y + j * s, x + i * s + s - 1, y + j * s + s - 1, keys[k].c);
          break;
        }
}

// a scene's colours (the mockups' PX entries)
struct ScPal { Rgb top, bot, far, mid, near, dark, trunk, cloud, cloudSh, sun, halo; double lit; Rgb fl[3]; };
static const ScPal SC_DAY = { 0x7FBDE6, 0xD8EEE8, 0xA7D7B0, 0x86C58E, 0x6DB673, 0x3F7E52, 0x7E5530,
                              0xFFFFFF, 0xCFE3EF, 0xFFE48A, 0xFFF3C8, .28, { 0xFFFFFF, 0xFFD95E, 0xF08AA4 } };
static const ScPal SC_NIGHT = { 0x0C1224, 0x233058, 0x25364C, 0x1E2E40, 0x1A2A36, 0x101C26, 0x1A1A22,
                                0x2E3858, 0x252E4A, 0xE8EEF5, 0x2A3456, .10, { 0x5A6A8A, 0x6A6A5A, 0x6A5A72 } };
static const ScPal SC_DUSK_SKY = { 0xC75A4A, 0xF6B46A, 0, 0, 0, 0, 0, 0xFFD9B8, 0xE89A7C, 0xFFF1C8, 0xFFD29A, .22, { 0, 0, 0 } };

// the role colours of a tree, pine, palm or rock standing on `base`
static void scTreeKeys(ScKey *k, const ScPal &p, Rgb base, Rgb dark) {
  k[0] = { '1', dark };
  k[1] = { '2', scMix(base, 0xFFFFFF, p.lit + .1) };
  k[2] = { '3', scMix(base, dark, .25) };
  k[3] = { '4', scMix(base, dark, .6) };
  k[4] = { '5', p.trunk };
}
static void scRole(const char *const *rows, int nr, int x, int y, int s, const ScPal &p, Rgb base) {
  ScKey k[5];
  scTreeKeys(k, p, base, p.dark);
  scSprite(rows, nr, x, y, s, k, 5);
}

// ----- sky, sun and moon, clouds -----
static void scSky(Rgb top, Rgb bot) {
  Rgb c[3] = { top, scMix(top, bot, .5), bot };
  const int edge[4] = { 0, 124, 196, 300 };
  for (int i = 0; i < 3; i++) scRect(0, edge[i], V2_W, edge[i + 1], c[i]);
  const int G = gStep();  // (the 2 px grid: a finer checker)
  for (int i = 1; i <= 2; i++)  // two rows of checker each side of where the bands meet
    for (int y = edge[i] - 8; y < edge[i] + 8; y += G)
      for (int x = 0; x < V2_W; x += G)
        if ((x / G + y / G) % 2 == 0) scRect(x, y, x + G - 1, y + G - 1, y < edge[i] ? c[i] : c[i - 1]);
}
static void scDisc(int x, int y, int r, Rgb col, int ox, int oy) {
  const int G = gStep();  // (the 2 px grid: 2 px cells)
  for (int cy = y - r - 4; cy < y + r + 4; cy += G)
    for (int cx = x - r - 4; cx < x + r + 4; cx += G) {
      int dx = cx + G / 2 - x - ox, dy = cy + G / 2 - y - oy;
      if (dx * dx + dy * dy <= r * r) scRect(cx / G * G, cy / G * G, cx / G * G + G - 1, cy / G * G + G - 1, col);
    }
}
static const int16_t SC_STARS[10][2] = { {70, 130}, {118, 96}, {160, 158}, {342, 74}, {334, 196},
                                         {404, 120}, {96, 200}, {268, 152}, {392, 176}, {196, 140} };  // clear of the name
// In a battle the sun and the moon that sit on the right at home, by the name, go up over the wild Pokemon's head
// and a little left of it: at home's place they were behind it (Fedor: "When battling at the beach at night, the moon
// is behind the pokemon you are battling. Often making the sprite look like it has an issue. Lets move the moon
// upward, higher into the sky and slightly left"); the day's sun on the Beach and in the Forest, the Mansion's moon,
// and a wild battle's sun and moon (scMeadowBattle), too
#define V2_BTL_SUN_X 300
#define V2_BTL_SUN_Y 66
static bool scBattleSky = false;  // painting a battle's backdrop (scBattle)
static int scSunX(int home) { return scBattleSky ? V2_BTL_SUN_X : home; }
static int scSunY(int home) { return scBattleSky ? V2_BTL_SUN_Y : home; }
// the sun in its halo, fading out in a checker; at night a crescent moon and square stars
static void scSun(const ScPal &p, bool night, int x, int y) {
  Rgb mid = scMix(p.top, p.bot, .5);
  if (night) {
    for (auto &s : SC_STARS) scCell(s[0] / 4 * 4, s[1] / 4 * 4, 0xFFFFFF);
    scDisc(x, y, 22, p.sun, 0, 0);
    scDisc(x, y, 18, mid, 10, -8);
    return;
  }
  scDisc(x, y, 34, p.halo, 0, 0);
  const int G = gStep();
  for (int cy = y - 34; cy < y + 34; cy += G)
    for (int cx = x - 34; cx < x + 34; cx += G) {
      int r2 = (cx + G / 2 - x) * (cx + G / 2 - x) + (cy + G / 2 - y) * (cy + G / 2 - y);
      if (r2 > 28 * 28 && r2 <= 34 * 34 && (cx / G + cy / G) % 2) scRect(cx / G * G, cy / G * G, cx / G * G + G - 1, cy / G * G + G - 1, mid);
    }
  scDisc(x, y, 24, p.sun, 0, 0);
}
static void scCloud(const ScPal &p, int x, int y, int s) {
  const ScKey k[2] = { { 'x', p.cloud }, { 's', p.cloudSh } };
  scSprite(SPR_V2_CLOUD, 5, x, y, s, k, 2);
}

// ----- hills -----
struct ScEll { int16_t x0, y0, x1, y1; };
struct ScLayer { Rgb col; const ScEll *e; uint8_t n; };
static const ScEll SC_FAR[3] = { { -120, 214, 230, 500 }, { 200, 200, 600, 520 }, { 20, 226, 446, 330 } };  // [2]: the Mansion's rise
static const ScEll SC_MID[2] = { { -200, 246, 300, 600 }, { 240, 256, 700, 620 } };
static const ScEll SC_NEAR[1] = { { -400, 276, 866, 1100 } };
static const ScEll SC_DUNES[2] = { { -200, 262, 300, 600 }, { 240, 270, 700, 620 } };
// The Beach's shore is the near hill's oval too. It was 8 px lower, so a Pokemon at home there stood on the sand's
// very edge with the top of its shadow on the sea, more or less of it with each step as the sand bobbed and the sea
// didn't (Fedor: "the Blastoise on my Mac sometimes ends up in the air on the beach ... when he steps, his shadow
// hovers a bit")
// Where a Pokemon at x stands at home: the near hill's top edge (SC_NEAR, the Beach's shore too)
// falls away from the middle, and the buddies and the visitor at the sides stand that much lower than yours (Fedor:
// "the pokemon needs to be placed on an arc as they get closer to the edges of the screen. Since the background drops
// down on a curve. Blastoise is in the air a bit too much"): 10 px at 368, 16 at the ends of a row of four
static int v2GroundAt(int x) {
  const ScEll &e = SC_NEAR[0];
  float rx = (e.x1 - e.x0) / 2.0f, ry = (e.y1 - e.y0) / 2.0f, u = (x - (e.x0 + e.x1) / 2.0f) / rx;
  if (u > 1) u = 1;
  if (u < -1) u = -1;
  return PET_GROUND + SNAP2((int)lroundf(ry * (1 - sqrtf(1 - u * u))));
}
// Is (x, y) inside the oval in box e: ((x - cx) / rx)^2 + ((y - cy) / ry)^2 <= 1, as the mockups test it.
// Worked in whole numbers (everything doubled, so the centre is whole), which is exact; only a point exactly
// on the edge is left to floating point, rounded as Python rounds it there.
static bool scInEll(int x, int y, const ScEll &e) {
  int32_t X = 2 * x - (e.x0 + e.x1), Y = 2 * y - (e.y0 + e.y1), RX = e.x1 - e.x0, RY = e.y1 - e.y0;
  int64_t l = (int64_t)(X * X) * (RY * RY) + (int64_t)(Y * Y) * (RX * RX), r = (int64_t)(RX * RX) * (RY * RY);
  if (l != r) return l < r;
  volatile double a = (double)X / RX, b = (double)Y / RY;  // volatile: each step rounded on its own, as there
  volatile double a2 = a * a, b2 = b * b;
  volatile double s = a2 + b2;
  return s <= 1.0;
}
static int scLay(const ScLayer *L, int nl, int x, int y) {
  for (int i = nl - 1; i >= 0; i--)
    for (int k = 0; k < L[i].n; k++)
      if (scInEll(x, y, L[i].e[k])) return i + 1;
  return 0;
}
// Stepped hills, each with a lit top row and a checker fringe under it. from = 1 draws them all; 2 draws
// the nearer ones again, over the trees and houses that stand on the far ones; 3 the near one alone, over
// what stands on the middle ones.
static void scHills(const ScLayer *L, int nl, double lit, int from) {
  Rgb litc[3], half[3];
  for (int i = 0; i < nl; i++) {
    litc[i] = scMix(L[i].col, 0xFFFFFF, lit);
    half[i] = scMix(L[i].col, 0xFFFFFF, lit / 2);
  }
  int y0 = -scDY > 192 ? -scDY / 4 * 4 : 192, y1 = scH - scDY;  // the hills all start below y 200
  if (G_FINE) {  // the 2 px grid: 2 px cells; the lit edge two of them, then two of checker, as thick as before
    for (int cy = y0; cy < y1; cy += 2)
      for (int cx = -scDX; cx < scW - scDX; cx += 2) {
        int l = scLay(L, nl, cx + 1, cy + 1);
        if (l < from) continue;
        Rgb c = L[l - 1].col;
        if (scLay(L, nl, cx + 1, cy - 1) != l || scLay(L, nl, cx + 1, cy - 3) != l) c = litc[l - 1];
        else if ((scLay(L, nl, cx + 1, cy - 5) != l || scLay(L, nl, cx + 1, cy - 7) != l) && (((cx >> 1) + (cy >> 1)) & 1) == 0) c = half[l - 1];
        scRect(cx, cy, cx + 1, cy + 1, c);
      }
    return;
  }
  for (int cy = y0; cy < y1; cy += 4)
    for (int cx = -scDX; cx < scW - scDX; cx += 4) {  // a strip's margins are whole cells
      int l = scLay(L, nl, cx + 2, cy + 2);
      if (l < from) continue;
      Rgb c = L[l - 1].col;
      if (scLay(L, nl, cx + 2, cy + 2 - 4) != l) c = litc[l - 1];
      else if (scLay(L, nl, cx + 2, cy + 2 - 8) != l && (((cx >> 2) + (cy >> 2)) & 1) == 0) c = half[l - 1];
      scCell(cx, cy, c);
    }
}

// ----- details -----
static void scGrass(const ScPal &p, const int16_t (*pts)[2], int n) {
  const ScKey k[2] = { { 'G', p.dark }, { 'g', scMix(p.near, p.dark, .35) } };
  for (int i = 0; i < n; i++) scSprite(SPR_V2_TALLGRASS, 5, pts[i][0], pts[i][1], 3, k, 2);
}
static void scFlowers(const int16_t (*pts)[2], int n, const Rgb *cols, int nc) {
  for (int i = 0; i < n; i++) scCell(pts[i][0] / 4 * 4, pts[i][1] / 4 * 4, cols[i % nc]);
}
static void scFence(int y, int x0, int x1, Rgb post, Rgb rail, int step) {
  for (int x = x0; x < x1; x += step) {
    scRect(x, y - 16, x + 3, y + 3, post);
    scRect(x, y - 16, x + 3, y - 13, scMix(post, 0xFFFFFF, .3));
  }
  scRect(x0, y - 12, x1, y - 9, rail);
  scRect(x0, y - 4, x1, y - 1, rail);
}
static void scHouse(int x, int y, bool lit) {
  const ScKey k[8] = { { 'k', 0x1B1B25 }, { 'r', 0xE8503A }, { 'R', 0xB53224 }, { 'w', 0xFFFFFF },
                       { 'b', 0x7CC4EA }, { 'B', 0x4F93C4 }, { 'C', 0x7E5530 }, { 'y', 0xF8D990 } };
  scSprite(SPR_V2_HOUSE, 12, x, y, 3, k, 8);
  if (!lit) return;
  uint8_t g = scGradeTod;  // at night its windows light up, warm and ungraded
  scGradeTod = 0;
  const ScKey w[2] = { { 'b', 0xF0C04A }, { 'B', 0xC08410 } };
  scSprite(SPR_V2_HOUSE, 12, x, y, 3, w, 2);
  scGradeTod = g;
}

// ----- the zones -----
static ScPal scFieldPal() {
  ScPal p = SC_DAY;
  p.top = 0xA8DCF0; p.bot = 0xE2F2EA; p.far = 0xA6DC90; p.mid = 0x8FCE7A; p.near = 0x79BD4F; p.dark = 0x4F8A32;
  return p;
}
static ScPal scForestPal() {
  ScPal p = SC_DAY;
  p.top = 0x9FD6F0; p.bot = 0xDCEFE4; p.far = 0x5FA36C; p.mid = 0x3F8A4C; p.near = 0x4F9A55; p.dark = 0x1F4A2A; p.lit = .18;
  return p;
}
static ScPal scBeachPal() {
  ScPal p = SC_DAY;
  p.near = 0xE2CF98; p.mid = 0xECDCAC; p.dark = 0xB89A5E; p.trunk = 0x8A5A30;
  return p;
}
static ScPal scCavePal() {
  ScPal p = SC_DAY;
  p.top = 0x201C2C; p.bot = 0x2F2A3F; p.far = 0x3A3450; p.mid = 0x494258; p.near = 0x544B63; p.dark = 0x1A1624; p.lit = .12;
  return p;
}
static ScPal scMansionPal() {
  ScPal p = SC_NIGHT;
  p.top = 0x140F2C; p.bot = 0x2A2350; p.far = 0x241E40; p.mid = 0x1E2034; p.near = 0x25283A; p.dark = 0x0D0B20; p.lit = .12;
  p.cloud = 0x3A3260; p.cloudSh = 0x2C2650;
  return p;
}

// the three hill layers every zone shares (the Mansion adds its rise to the far ones)
static void scStdHills(const ScPal &p, int from, bool rise = false) {
  ScLayer L[3] = { { p.far, SC_FAR, (uint8_t)(rise ? 3 : 2) }, { p.mid, SC_MID, 2 }, { p.near, SC_NEAR, 1 } };
  scHills(L, 3, p.lit, from);
}

// The holidays (holiday_v2.h; Fedor: "a snowman somewhere in the background for all the scenes"): a snowman on the far
// hill of the home's scene, among the trees and the house there, so the middle hills cover its feet as they do theirs;
// on the Beach, on the dune by the left palm. Painted with the scene (scSnowman set while the home's scene and its
// walk's layers are painted, which keeps it out of the battles' and the games' backdrops), so it costs nothing a frame
// PARKED (Fedor, 2026-12-03: "Let's scrap the snowman for now. Maybe keep the files handy ... the snowflakes and the
// hats are probably more than enough"): V2_SNOWMAN 1 puts it back, in the still scenes and the walk's layers alike
#define V2_SNOWMAN 0
static bool scSnowman = false;
static const char *const SPR_V2_SNOWMAN[18] = {  // 15x18: a top hat with a red band, coal eyes, a carrot, a red
  "......ooo......",                             // scarf, two stick arms, three buttons
  ".....oHHHo.....",
  ".....oHHHo.....",
  "....ooRRRoo....",
  "....oHHHHHo....",
  ".....oWWWo.....",
  "....oWkWkwo....",
  "....oWWccco....",
  ".....owwwo.....",
  "....oRRRRRo....",
  "b..oWWWWWRro..b",
  ".b.oWWWWWRwo.b.",
  "..bWWWWkWWwwb..",
  "..oWWWWWWWwwo..",
  "..oWWWWkWWwwo..",
  "..oWWWWWWwwwo..",
  "...oWWWWwwwo...",
  "....ooooooo....",
};
// the top of a layer of hills at column x: the first row down inside one of its ovals
static int scHillTop(const ScEll *e, int n, int x) {
  for (int y = 100; y < 420; y++)
    for (int k = 0; k < n; k++)
      if (scInEll(x, y, e[k])) return y;
  return 420;
}
// the snowman, 2 px a pixel, its middle at x and its feet 4 px into the hill whose top is there
static void scSnowmanOn(const ScEll *hill, int n, int x) {
  static const ScKey keys[9] = { { 'o', 0x2A3048 }, { 'W', 0xF4F8FF }, { 'w', 0xBFD0E6 }, { 'k', 0x1B1B25 },
                                 { 'c', 0xF5863D }, { 'R', 0xD8383C }, { 'r', 0x9A2028 }, { 'H', 0x2A2A34 },
                                 { 'b', 0x7E5530 } };
  int base = scHillTop(hill, n, x) + 4;
  scSprite(SPR_V2_SNOWMAN, 18, SNAP2(x - 15), SNAP2(base - 36), 2, keys, 9);
}
// where it stands in each zone's scene: on the far hill left of your Pokemon, clear of the trees, the house, the
// crystals and the mansion (on the Mansion's rise, under the bare tree); on the Beach, the dune
static void scSnowmanFar(uint8_t zone) {
  if (!V2_SNOWMAN || !scSnowman) return;
  // (well left of the middle, so even a big Pokemon like Charizard doesn't hide it)
  static const int16_t X[Z_MEADOW + 1] = { 128, 130, 132, 92, 124, 140 };  // Forest, Beach, Cave, Mansion, Field, meadow
  int x = X[zone <= Z_MEADOW ? zone : Z_MEADOW];
  if (zone == Z_BEACH) scSnowmanOn(SC_DUNES, 2, x);
  else scSnowmanOn(SC_FAR, zone == Z_MANSION ? 3 : 2, x);
}

static const int16_t SC_GRASS6[6][2] = { {58, 316}, {112, 300}, {330, 300}, {380, 318}, {40, 344}, {414, 342} };
static const int16_t SC_FLOWERS5[5][2] = { {168, 324}, {296, 330}, {150, 352}, {318, 356}, {232, 346} };

static void scLandMeadow(const ScPal &p) {
  static const int16_t trees[5][2] = { {64, 196}, {100, 206}, {326, 194}, {362, 186}, {398, 200} };
  scStdHills(p, 1);
  for (auto &t : trees) scRole(SPR_V2_TREE, 10, t[0], t[1], 3, p, p.mid);
  scSnowmanFar(Z_MEADOW);
  scStdHills(p, 2);
  scGrass(p, SC_GRASS6, 6);
  scFlowers(SC_FLOWERS5, 5, p.fl, 3);
}

static const int16_t SC_FIELD_TREES[3][2] = { {326, 194}, {362, 186}, {398, 200} };
static void scLandField(const ScPal &p, bool night) {
  const ScKey bird[1] = { { 'k', 0x18181F } };
  scSprite(SPR_V2_BIRD_UP, 3, 196, 150, 3, bird, 1);
  scSprite(SPR_V2_BIRD_UP, 3, 226, 140, 3, bird, 1);
  scStdHills(p, 1);
  scHouse(50, 186, night);
  for (auto &t : SC_FIELD_TREES) scRole(SPR_V2_TREE, 10, t[0], t[1], 3, p, p.mid);
  scSnowmanFar(Z_FIELD);
  scStdHills(p, 2);
  scFence(262, 0, 160, 0x9A6F43, 0xB38A58, 24);  // the Field tile's wooden fence
  scFence(266, 312, 466, 0x9A6F43, 0xB38A58, 24);
  scGrass(p, SC_GRASS6, 6);
  scFlowers(SC_FLOWERS5, 5, p.fl, 3);
}

static const int16_t SC_FOREST_BIG[4][2] = { {14, 246}, {52, 258}, {384, 254}, {418, 244} };
#define SC_FOREST_PINK 0xE9587A
// the far hills' top at x (the highest of their two ovals there), or 999 where neither reaches
static int scFarTop(int x) {
  int top = 999;
  for (int k = 0; k < 2; k++) {
    const ScEll &e = SC_FAR[k];
    double cx = (e.x0 + e.x1) / 2.0, rx = (e.x1 - e.x0) / 2.0, cy = (e.y0 + e.y1) / 2.0, ry = (e.y1 - e.y0) / 2.0;
    double d = (x - cx) / rx;
    if (d * d < 1) {
      int t = (int)(cy - ry * sqrt(1 - d * d));
      if (t < top) top = t;
    }
  }
  return top;
}
// a wall of pines on the far hills, open behind the pet; each stands at least 4 px into the hill under its trunk
// (Fedor: one hung in the air where the hill dips, left of the pet)
static void scPineWall(const ScPal &p) {
  for (int tx = 0; tx < V2_W; tx += 26) {
    if (tx > 150 && tx < 300) continue;
    int y = 178 + (tx * 37 % 18), top = scFarTop(tx + 8);  // (its trunk: the middle of its 36 px)
    if (top < 999 && y + 36 < top + 4) y = top + 4 - 36;
    scRole(SPR_V2_PINE, 12, tx - 10, y, 3, p, p.far);
  }
}
static void scLandForest(const ScPal &p) {
  static const int16_t grass[4][2] = { {112, 300}, {330, 300}, {40, 344}, {414, 342} };
  static const int16_t flowers[3][2] = { {150, 330}, {300, 336}, {180, 352} };
  const Rgb pink = SC_FOREST_PINK;
  scStdHills(p, 1);
  scPineWall(p);
  scSnowmanFar(Z_FOREST);
  scStdHills(p, 2);
  for (auto &t : SC_FOREST_BIG) scRole(SPR_V2_PINE, 12, t[0], t[1], 4, p, p.mid);
  scStdHills(p, 3);  // the near hill again, over the big pines' feet: they stand on the middle hills
  scGrass(p, grass, 4);
  scFlowers(flowers, 3, &pink, 1);
}

#define SC_SEA 0x4F96C4
#define SC_SEA_HI 0xBFE6F5
static void scPalmKeys(ScKey *k, const ScPal &p) { scTreeKeys(k, p, 0x58B868, 0x2F6A3A); }
static void scLandBeach(const ScPal &p) {
  static const int16_t glint[25][2] = {  // where the mockup's waves glint (its random.Random(3))
    {120, 236}, {300, 236}, {276, 236}, {64, 236}, {188, 236}, {308, 248}, {240, 248}, {320, 248}, {296, 248},
    {32, 248}, {308, 260}, {4, 260}, {464, 260}, {428, 260}, {240, 260}, {132, 272}, {280, 272}, {116, 272},
    {96, 272}, {364, 272}, {240, 284}, {276, 284}, {428, 284}, {280, 284}, {240, 284} };
  const Rgb sea = SC_SEA, seaHi = SC_SEA_HI;
  scRect(0, 224, V2_W, 300, sea);
  scRect(0, 224, V2_W, 227, scMix(sea, 0xFFFFFF, .35));  // the horizon
  for (auto &g : glint) scRect(g[0], g[1], g[0] + 11, g[1] + 3, g[1] < 260 ? seaHi : scMix(seaHi, sea, .4));
  ScLayer L[2] = { { p.mid, SC_DUNES, 2 }, { p.near, SC_NEAR, 1 } };
  scHills(L, 2, p.lit, 1);
  ScKey palm[5];  // palms on the dunes, a size up so they read at the Knomi's size
  scPalmKeys(palm, p);
  scSprite(SPR_V2_PALM, 12, 34, 224, 4, palm, 5);
  scSprite(SPR_V2_PALM, 12, 368, 236, 4, palm, 5);
  scSnowmanFar(Z_BEACH);
  scHills(L, 2, p.lit, 2);
  const ScKey shell[3] = { { 'p', 0xF08AA4 }, { 'w', 0xFFFFFF }, { 'o', 0xF5863D } };
  scSprite(SPR_V2_STARFISH, 4, 96, 318, 3, shell, 3);
  scSprite(SPR_V2_SHELL, 3, 350, 324, 3, shell, 3);
  scSprite(SPR_V2_STARFISH, 4, 60, 346, 3, shell, 3);
  scSprite(SPR_V2_SHELL, 3, 396, 344, 3, shell, 3);
  const ScKey crab[3] = { { 'r', 0xE86F5F }, { 'w', 0xFFFFFF }, { 'k', 0x1B1B25 } };
  scSprite(SPR_V2_CRAB, 6, 300, 332, 3, crab, 3);
}

static const ScKey SC_CRYSTAL_KEYS[2] = { { 't', 0x8FF0E0 }, { 'T', 0x3FB8A8 } };
static void scCaveWall(const ScPal &p) {  // the back wall and the stalactites
  scRect(0, 0, V2_W, V2_W, p.top);
  for (int cy = 0; cy < 300; cy += 4)  // the back wall: a lighter hollow in the middle
    for (int cx = 0; cx < V2_W; cx += 4) {
      float a = (cx + 2 - 233) / 150.0f, b = (cy + 2 - 190) / 130.0f, r = a * a + b * b;
      if (r < 1) scCell(cx, cy, (r > .45f || (r > .35f && (cx / 4 + cy / 4) % 2)) ? p.bot : 0x3A3450);
    }
  static const int16_t drip[6][3] = { {40, 70, 120}, {110, 40, 80}, {170, 30, 60}, {300, 36, 70}, {360, 44, 96}, {430, 70, 130} };
  for (auto &s : drip)  // stalactites, lit on their left edge
    for (int cy = 0; cy < s[2]; cy += 4) {
      float half = s[1] / 2.0f * (1 - (float)cy / s[2]);
      for (int cx = (int)(s[0] - half) / 4 * 4; cx <= (int)(s[0] + half); cx += 4)
        scCell(cx, cy, cx < s[0] - half + 4 ? 0x5A5270 : 0x494258);
    }
}
static void scCaveBack() {  // crystals on the far floor
  static const int16_t back[4][3] = { {70, 196, 3}, {96, 206, 2}, {350, 192, 3}, {378, 204, 2} };
  for (auto &c : back) scSprite(SPR_V2_CRYSTAL, 6, c[0], c[1], c[2], SC_CRYSTAL_KEYS, 2);
}
static void scCaveGlints() {  // glints in the dark
  static const int16_t glint[6][2] = { {120, 150}, {340, 140}, {200, 230}, {260, 210}, {150, 260}, {320, 250} };
  for (int k = 0; k < 6; k++) scCell(glint[k][0] / 4 * 4, glint[k][1] / 4 * 4, k % 2 ? 0x8FF0E0 : 0x3FB8A8);
}
static void scCave() {
  const ScPal p = scCavePal();
  scCaveWall(p);
  scStdHills(p, 1);
  static const int16_t front[4][3] = { {60, 300, 4}, {90, 316, 3}, {374, 304, 4}, {404, 324, 3} };
  scCaveBack();
  scSnowmanFar(Z_CAVE);
  scStdHills(p, 2);
  for (auto &c : front) scSprite(SPR_V2_CRYSTAL, 6, c[0], c[1], c[2], SC_CRYSTAL_KEYS, 2);
  scRole(SPR_V2_ROCK, 5, 150, 330, 3, p, p.near);
  scRole(SPR_V2_ROCK, 5, 300, 336, 3, p, p.near);
  scCaveGlints();
}

// MANSION_PAL in sprites_v2.h has no I, J or O: a letter isn't its index
static Rgb scMansionCol(char c) {
  switch (c) {
    case 'A': return 0x3D3262; case 'B': return 0x2C2448; case 'C': return 0x342A55; case 'D': return 0x1E1838;
    case 'E': return 0x4E4280; case 'F': return 0x7A6AA8; case 'G': return 0x2A2244; case 'H': return 0x4A2E1A;
    case 'K': return 0x0D0B20; case 'L': return 0xF0C04A; case 'M': return 0x141024; case 'N': return 0xFFF0B0;
    case 'P': return 0xB070F0;
  }
  return 0;
}
// the big mansion at 4x: outlined (every empty cell touching it is ink), then moonlight on its left edges
static void scMansion(int x, int y, int s = 4) {
  const int MW = 58, MH = 34;
  auto at = [&](int cx, int cy) -> char {
    if (cx < 0 || cy < 0 || cx >= MW || cy >= MH) return '.';
    return SPR_V2_MANSION[cy][cx];
  };
  for (int cy = 0; cy < MH; cy++)  // as the mockup: the outline stays inside the sprite's grid
    for (int cx = 0; cx < MW; cx++)
      if (at(cx, cy) == '.' && (at(cx + 1, cy) != '.' || at(cx - 1, cy) != '.' || at(cx, cy + 1) != '.' || at(cx, cy - 1) != '.'))
        scRect(x + cx * s, y + cy * s, x + cx * s + s - 1, y + cy * s + s - 1, 0x0D0B20);
  for (int cy = 0; cy < MH; cy++)
    for (int cx = 0; cx < MW; cx++) {
      char c = at(cx, cy);
      if (c == '.') continue;
      Rgb col = ((c == 'A' || c == 'C') && at(cx - 1, cy) == '.') ? 0x5A4C8A : scMansionCol(c);
      scRect(x + cx * s, y + cy * s, x + cx * s + s - 1, y + cy * s + s - 1, col);
    }
}

static void scMansionFar(const ScPal &p) {  // on the rise: the mansion and a bare tree
  scMansion(233 - 58 * 2, 230 - 34 * 4);  // centred behind the pet, its walls standing on the rise
  const ScKey bare[1] = { { '1', p.dark } };
  scSprite(SPR_V2_BARE, 11, 28, 170, 4, bare, 1);
}
// down the right slope, behind an iron fence, all on the middle hill, where the near hill's edge covers the
// fence's foot (Fedor: the fence and graves hung over the hill the Pokemon walks on). The fence stands 22 px
// higher than the mockup had it, so it still shows over that edge; the mockup's three front stones, which the
// edge would hide but for slivers, are gone.
static void scGraveyard(int dx, int dy) {
  static const int16_t stones[4][2] = { {352, 258}, {378, 252}, {404, 262}, {428, 256} };
  const ScKey stone[2] = { { 'o', 0x0D0B20 }, { 's', 0x5A5F7C } };
  for (int i = 0; i < 4; i++)
    scSprite(i == 1 ? SPR_V2_CROSS : SPR_V2_TOMB, 7, stones[i][0] + dx, stones[i][1] + dy, 3, stone, 2);
  scFence(290 + dy, 340 + dx, 466 + dx, 0x0D0B20, 0x0D0B20, 18);
  for (int x = 340; x < 466; x += 18) scRect(x + 1 + dx, 270 + dy, x + 2 + dx, 273 + dy, 0x0D0B20);  // spikes
}
static void scMansionZone() {
  const ScPal p = scMansionPal();
  scSky(p.top, p.bot);
  scSun(p, true, scSunX(372), scSunY(128));
  scCloud(p, 60, 150, 3);
  scStdHills(p, 1, true);
  scMansionFar(p);
  scSnowmanFar(Z_MANSION);
  scStdHills(p, 2);
  scGraveyard(0, 0);
  scStdHills(p, 3);  // the near hill again, over the graveyard's feet: it's on the middle hill
  static const int16_t grass[2][2] = { {40, 330}, {120, 304} };
  scGrass(p, grass, 2);
}

// Draws a whole scene on the canvas. tod: 0 day, 1 dusk, 2 night. The Cave and the Mansion look the same at
// every hour; the others are drawn by day with their land graded, under a dusk or a night sky.
static ScPal scZonePal(uint8_t zone) {
  return zone == Z_FIELD ? scFieldPal() : zone == Z_FOREST ? scForestPal() : zone == Z_BEACH ? scBeachPal()
       : zone == Z_CAVE ? scCavePal() : zone == Z_MANSION ? scMansionPal() : SC_DAY;
}
static void scPaint(uint8_t zone, uint8_t tod) {
  scScreen();
  scGradeTod = 0;
  if (zone == Z_CAVE) { scCave(); return; }
  if (zone == Z_MANSION) { scMansionZone(); return; }
  ScPal p = scZonePal(zone);
  if (tod == 0) {  // the zone's own sky
    scSky(p.top, p.bot);
    if (zone == Z_FIELD) {
      scSun(p, false, 110, 134);
      scCloud(p, 260, 110, 4);
      scCloud(p, 330, 182, 3);
    } else if (zone == Z_FOREST) {
      scSun(p, false, scSunX(352), scSunY(128));
      scCloud(p, 118, 104, 4);
    } else {
      scSun(p, false, scSunX(352), scSunY(128));
      scCloud(p, 116, 104, 4);
      scCloud(p, 292, 184, 4);
    }
  } else {  // the dusk or night sky, the same over every zone
    const ScPal &s = tod == 2 ? SC_NIGHT : SC_DUSK_SKY;
    scSky(s.top, s.bot);
    scSun(s, tod == 2, scSunX(352), scSunY(128));
    scCloud(s, 116, 104, 4);
    scCloud(s, 292, 184, 4);
  }
  scGradeTod = tod;
  if (zone == Z_FIELD) scLandField(p, tod == 2);
  else if (zone == Z_FOREST) scLandForest(p);
  else if (zone == Z_BEACH) scLandBeach(p);
  else scLandMeadow(p);
  scGradeTod = 0;
}

// A whole-screen backdrop from the buffer: painted again only when its key changes. The home's scene is
// one (its key is zone * 4 + tod) and the games' backgrounds are others, so one buffer serves them all.
// Without the buffer (no memory) it's painted every frame.
static uint16_t *v2SceneBuf = nullptr;
static int v2SceneKey = -1;
static void v2Cached(int key, void (*paint)(int), int arg, int rows = V2_W) {
  uint16_t *fb = (uint16_t *)gfx->getFramebuffer();
  if (!v2SceneBuf) v2SceneBuf = (uint16_t *)ps_malloc(V2_W * V2_W * sizeof(uint16_t));
  if (key == v2SceneKey && v2SceneBuf) {
    memcpy(fb, v2SceneBuf, rows * V2_W * sizeof(uint16_t));
    return;
  }
  scScreen();
  scGradeTod = 0;
  paint(arg);
  scGradeTod = 0;
  if (v2SceneBuf) {
    memcpy(v2SceneBuf, fb, V2_W * V2_W * sizeof(uint16_t));
    v2SceneKey = key;
  }
}

// the home's scene, V2_SCENE_UP higher than it's painted: that many rows off its top, the rows over its bottom again
// in the rows it leaves (the near ground, under the icons)
static void v2SceneUp(int rows) {
  uint16_t *fb = (uint16_t *)gfx->getFramebuffer();
  memmove(fb, fb + V2_SCENE_UP * V2_W, (size_t)(rows - V2_SCENE_UP) * V2_W * sizeof(uint16_t));
  for (int y = rows - V2_SCENE_UP; y < rows; y++) memcpy(fb + y * V2_W, fb + (y - V2_SCENE_UP) * V2_W, V2_W * sizeof(uint16_t));
}
static bool v2Holiday();  // (holiday_v2.h)
#define V2_SNOWMAN_KEY 40  // a home scene's key with the holidays' snowman: its key without, plus this
static void scPaintKey(int key) {
  scSnowman = key >= V2_SNOWMAN_KEY;
  key %= V2_SNOWMAN_KEY;
  scPaint(key / 4, key % 4);
  scSnowman = false;
  v2SceneUp(V2_W);
}
static void v2DrawScene(uint8_t zone, uint8_t tod) {
  if (zone == Z_CAVE || zone == Z_MANSION) tod = 0;
  int key = zone * 4 + tod + (V2_SNOWMAN && v2Holiday() ? V2_SNOWMAN_KEY : 0);
  v2Cached(key, scPaintKey, key);
}

// the time of day by the clock: night after 8 pm and before 6 am, dusk in the two hours either side of
// the day (0 day, 1 dusk, 2 night)
static uint8_t v2HourTod() {
  int h = sceneHour();
  if (h < 6 || h >= 20) return 2;
  return (h < 8 || h >= 18) ? 1 : 0;
}
// the home's zone (with no Pokemon yet, the meadow) and its time of day: night too while it sleeps
static uint8_t v2HomeZone() { return pet.isEgg() ? Z_MEADOW : zoneOf(pet.speciesId); }
// the species shown by name while it evolves: the form it's leaving (evoPmd), until it has evolved (Fedor: "during
// the evolution it said Venusaur is evolving")
static int16_t v2ShownSpecies() { return pet.evolving() && evoPmd.loaded && evoPmd.dex ? evoPmd.dex : pet.speciesId; }
static uint8_t v2HomeTod() { return pet.sleeping ? 2 : v2HourTod(); }

// a soft shadow under the pet, on the 4 px grid, wherever it stands
static void v2PetShadow(int cx, int cy, int rx) {
  uint16_t *fb = (uint16_t *)gfx->getFramebuffer();
  int a = gNight || gV2Dark ? 90 : 77;  // 35% at night, 30% by day
  const int G = gStep();  // (the 2 px grid: 2 px cells)
  for (int y = (cy - 8) / G * G; y <= cy + 8; y += G)
    for (int x = (cx - rx - 4) / G * G; x <= cx + rx + 4; x += G) {
      float dx = (x + G / 2.0f - cx) / (float)rx, dy = (y + G / 2.0f - cy) / 7.0f;
      if (dx * dx + dy * dy > 1) continue;
      for (int yy = y; yy < y + G && yy < V2_W; yy++)
        for (int xx = x; xx < x + G && xx < V2_W; xx++)
          if (xx >= 0 && yy >= 0) fb[yy * V2_W + xx] = v2Blend(fb[yy * V2_W + xx], 0, a);
    }
}

// a name over a dark scene: the Pokemon's own colour, brightened (Gengar's comes out lilac)
static uint16_t v2LightAccent(uint16_t c) {
  int r = (c >> 11) << 3, g = ((c >> 5) & 63) << 2, b = (c & 31) << 3, m = r > g ? (r > b ? r : b) : (g > b ? g : b);
  if (m < 1) m = 1;
  Rgb s = scMix(scRgb(r * 255 / m, g * 255 / m, b * 255 / m), 0xFFFFFF, .25);
  return sc565(s);
}

// ---------- step 3: the games' backgrounds ----------
// The home scenes' style (the 4 px grid, dithered bands, lit edges), drawn as the mockups' games_px.py
// draws them; Dungeon Crawler's tiles are rooms_px.py's and the battle's bases rooms2_px.py's (battle_hud).
// The game layouts don't move: where a mockup and the game differ (Rock Hopper's ground, Volley's court, where
// the fighters stand), the picture is moved to fit the game.

#define SC_NONE 0xFF000000u  // no colour: an oval without a lit top row or without an underside

// the mockups' floor division by 4 and modulo, which round down for negative numbers too
static inline int scFl4(int v) { return v >= 0 ? v / 4 : -((3 - v) / 4); }
static inline int scMod(int a, int m) {
  int r = a % m;
  return r < 0 ? r + m : r;
}
static inline ScEll scE(int x0, int y0, int x1, int y1) { return { (int16_t)x0, (int16_t)y0, (int16_t)x1, (int16_t)y1 }; }

// flat bands from x0 to x1, with two rows of checker each side of where two meet (dither_bands)
static void scBands(const Rgb *cols, const int16_t *edges, int n, int x0, int x1) {
  for (int i = 0; i < n; i++) scRect(x0, edges[i], x1, edges[i + 1], cols[i]);
  for (int i = 1; i < n; i++)
    for (int y = edges[i] - 8; y < edges[i] + 8; y += 4)
      for (int x = scFl4(x0) * 4; x < x1; x += 4)
        if ((scFl4(x) + scFl4(y)) % 2 == 0) scCell(x, y, y < edges[i] ? cols[i] : cols[i - 1]);
}

// an oval on the grid (e is its box), with a lit top row and a darker underside when given (ell_cells)
static void scOval(const ScEll &e, Rgb col, Rgb lit = SC_NONE, Rgb under = SC_NONE) {
  int y0 = scFl4(e.y0) * 4, x0 = scFl4(e.x0) * 4;  // cells off the screen are skipped: the grid stays the same
  int y1 = e.y1 + 4 < V2_W ? e.y1 + 4 : V2_W, x1 = e.x1 + 4 < V2_W ? e.x1 + 4 : V2_W;
  for (int cy = y0 < 0 ? 0 : y0; cy < y1; cy += 4)
    for (int cx = x0 < 0 ? 0 : x0; cx < x1; cx += 4) {
      if (!scInEll(cx + 2, cy + 2, e)) continue;
      Rgb c = col;
      if (lit != SC_NONE && !scInEll(cx + 2, cy - 2, e)) c = lit;
      else if (under != SC_NONE && !scInEll(cx + 2, cy + 10, e)) c = under;
      scCell(cx, cy, c);
    }
}

// a patch of tall grass growing out of ground of colour base
static void scTall(int x, int y, Rgb base) {
  const ScKey k[2] = { { 'G', SC_DAY.dark }, { 'g', scMix(base, SC_DAY.dark, .35) } };
  scSprite(SPR_V2_TALLGRASS, 5, x, y, 3, k, 2);
}

// a game's sky in three bands: its own colours by day, the dusk or the night sky's otherwise, with stars at
// night (they and the sky are never graded)
static void scGameSky(const Rgb *day, const int16_t *edges, uint8_t tod) {
  Rgb c[3] = { day[0], day[1], day[2] };
  if (tod) {
    const ScPal &s = tod == 2 ? SC_NIGHT : SC_DUSK_SKY;
    c[0] = s.top;
    c[1] = scMix(s.top, s.bot, .5);
    c[2] = s.bot;
  }
  scBands(c, edges, 3, 0, V2_W);
  if (tod == 2)
    for (auto &s : SC_STARS) scCell(s[0] / 4 * 4, s[1] / 4 * 4, 0xFFFFFF);
}
static ScPal scSkyPal(uint8_t tod) {  // the day palette with the clouds of the hour
  ScPal p = SC_DAY;
  if (tod) {
    const ScPal &s = tod == 2 ? SC_NIGHT : SC_DUSK_SKY;
    p.cloud = s.cloud;
    p.cloudSh = s.cloudSh;
  }
  return p;
}

// Berry Drop: a forest clearing framed by two big trees, a leafy canopy along the top with vines hanging
// from it, pale pines far off, a grassy floor (g_tilt). At dusk and at night it's graded like the home
// scenes, under that hour's sky.
static void scTilt(int tod) {
  static const Rgb sky[3] = { 0x9FD6F0, 0xC6E8EC, 0xE2F2EA };
  static const int16_t edge[4] = { 0, 150, 250, 466 };
  scGameSky(sky, edge, tod);
  scGradeTod = tod;
  const ScKey pale[5] = { { '1', 0x8CC49A }, { '2', 0xB6DCBC }, { '3', 0xA2D2AC }, { '4', 0x8CC49A }, { '5', 0x8CC49A } };
  for (int tx = -10; tx < V2_W; tx += 30) scSprite(SPR_V2_PINE, 12, tx, 250 + scMod(tx * 13, 20), 4, pale, 5);
  scOval(scE(-200, 330, 666, 700), 0x6DB673, 0x9AD69C);  // the clearing's floor
  const Rgb bark = 0x7E5530, barkD = 0x5A3A20, barkL = 0xA07040;
  static const int16_t trunk[2][2] = { { 20, 84 }, { 382, 446 } };
  for (auto &t : trunk)  // two trunks, lit on the left, with grooves in the bark
    for (int cy = 60; cy < 420; cy += 4)
      for (int cx = t[0]; cx < t[1]; cx += 4)
        scCell(cx, cy, cx < t[0] + 8 ? barkL : (cx / 4 % 4 == 0 || cx > t[1] - 8) ? barkD : bark);
  static const ScEll canopy[7] = { { -40, -60, 140, 120 }, { 60, -80, 220, 70 }, { 180, -90, 300, 50 }, { 250, -80, 410, 70 },
                                   { 330, -60, 510, 120 }, { -30, 40, 120, 150 }, { 350, 40, 500, 150 } };
  for (auto &e : canopy) scOval(e, 0x3F8A4C, SC_NONE, 0x2F6A3A);
  for (int i = 0; i < 5; i++) scOval(scE(canopy[i].x0 + 20, canopy[i].y0 + 10, canopy[i].x1 - 30, canopy[i].y1 - 30), 0x58B868);
  static const int16_t vine[4][2] = { { 120, 150 }, { 150, 100 }, { 316, 130 }, { 346, 170 } };
  for (auto &v : vine) {  // vines with their leaves
    for (int cy = 40; cy < 40 + v[1]; cy += 4) scCell(v[0], cy, 0x2F6A3A);
    for (int cy = 52; cy < 40 + v[1]; cy += 16) {
      scCell(v[0] + 4, cy, 0x58B868);
      scCell(v[0] - 4, cy + 8, 0x58B868);
    }
  }
  static const int16_t grass[4][2] = { { 96, 380 }, { 140, 400 }, { 300, 392 }, { 344, 376 } };
  for (auto &g : grass) scTall(g[0], g[1], 0x6DB673);
  scGradeTod = 0;
}

// Rock Hopper: a dithered sky, two rows of pines (a pale far row, a big near row), a dirt track with a lit grass
// edge, pebbles (g_run). The game's ground line is RUN_GROUND_Y, 18 px under the mockup's track, so the land
// moves down with it. The sky, its clouds and the hills behind come from the buffer; the pines and the track
// are drawn every frame, each sliding at its own speed as the run goes on (as V1's two rows of pines did).
#define V2_RUN_DY (RUN_GROUND_Y - 322)
static void scRunSky(int tod) {
  static const Rgb sky[3] = { 0x8FCBE8, 0xB8E0EA, 0xDCF0E8 };
  static const int16_t edge[4] = { 0, 120, 210, 466 };
  scGameSky(sky, edge, tod);
  ScPal p = scSkyPal(tod);
  scCloud(p, 80, 120, 4);
  scCloud(p, 320, 96, 3);
  scGradeTod = tod;
  scOval(scE(-100, 236 + V2_RUN_DY, 260, 420 + V2_RUN_DY), 0xA7D7B0, 0xC4E6C8);
  scOval(scE(200, 226 + V2_RUN_DY, 600, 420 + V2_RUN_DY), 0xA7D7B0, 0xC4E6C8);
  scGradeTod = 0;
}
static const int16_t V2_PEBBLES[40][3] = {  // where the mockup's random.Random(2) put them; 1: a dark one
  {440,460,0},{432,348,1},{44,352,0},{184,448,1},{84,436,0},{412,424,1},{436,380,0},{128,416,1},{108,416,0},{16,416,1},
  {348,360,0},{220,420,1},{200,444,0},{368,452,1},{260,460,0},{188,408,1},{224,404,0},{136,456,1},{16,452,0},{12,388,1},
  {236,460,0},{160,456,1},{192,396,0},{456,452,1},{268,360,0},{284,364,1},{120,368,0},{12,364,1},{164,364,0},{68,404,1},
  {260,388,0},{260,428,1},{284,364,0},{456,396,1},{404,392,0},{376,408,1},{464,456,0},{388,388,1},{404,416,0},{180,388,1} };
static void scRunLand(float dist, uint8_t tod) {
  scGradeTod = tod;
  ScKey farK[5], nearK[5];
  scTreeKeys(farK, SC_DAY, 0x86C58E, SC_DAY.dark);
  scTreeKeys(nearK, SC_DAY, 0x5F9E68, SC_DAY.dark);
  int of = SNAP2((int)(dist * 0.2f)), on = SNAP2((int)(dist * 0.45f)), og = SNAP2((int)dist);  // on even pixels
  for (int k = (of + 10) / 34 - 2;; k++) {  // the far row: a pine every 34 px, its height by where it stands
    int wx = -10 + 34 * k, x = wx - of;
    if (x >= V2_W) break;
    if (x > -40) scSprite(SPR_V2_PINE, 12, x, 222 + V2_RUN_DY + scMod(wx * 7, 16), 4, farK, 5);
  }
  for (int k = (on + 30) / 70 - 2;; k++) {  // the near row, every 70 px and half as big again
    int wx = -30 + 70 * k, x = wx - on;
    if (x >= V2_W) break;
    if (x > -60) scSprite(SPR_V2_PINE, 12, x, 248 + V2_RUN_DY + scMod(wx * 11, 12), 6, nearK, 5);
  }
  const int gy = 322 + V2_RUN_DY;
  scRect(0, gy, V2_W, V2_W, 0x8A5A34);        // the track,
  scRect(0, gy, V2_W, gy + 3, 0x79BD4F);      // its grass edge: a lit row,
  scRect(0, gy + 4, V2_W, gy + 7, 0x5F9E3E);  // a darker one,
  for (int c = scFl4(og) - 1; c * 4 - og < V2_W; c++)  // and a row of checker into the dirt (the mockup's at y 330)
    if ((c + 330 / 4) % 2) scCell(c * 4 - og, gy + 8, 0x5F9E3E);
  for (auto &b : V2_PEBBLES) {  // pebbles, coming round again every 468 px
    int x = scMod(b[0] - og, 468);
    Rgb c = b[2] ? 0x6E4428 : 0xA87048;
    scCell(x, b[1] + V2_RUN_DY, c);
    if (x > 462) scCell(x - 468, b[1] + V2_RUN_DY, c);
  }
  scGradeTod = 0;
}
static void v2RunScene(float dist) {
  uint8_t tod = v2HourTod();
  v2Cached(104 + tod, scRunSky, tod);
  scScreen();
  scRunLand(dist, tod);
}

// PikaSurf: open water from above, in deep and shallow bands with checker seams, stepped wave crests and
// specks (g_surf). It rushes up the screen: the bands at half the water's speed and the crests at its speed,
// as V1's swells and streaks did. Drawn every frame, graded at dusk and at night.
static const int16_t V2_CRESTS[26][2] = {  // the mockup's random.Random(4): 26 crests, then 30 specks
  {120,152},{52,368},{200,244},{76,44},{32,8},{204,280},{148,408},{388,28},{112,264},{272,184},{140,396},{88,420},{52,132},
  {108,12},{424,328},{412,132},{408,136},{96,84},{156,148},{320,444},{372,436},{432,448},{188,44},{432,308},{172,340},{196,256} };
static const int16_t V2_SPECKS[30][2] = {
  {124,88},{124,240},{140,44},{416,440},{280,428},{152,0},{464,148},{292,360},{448,156},{432,388},{260,96},{208,216},{304,144},{220,228},{80,116},
  {156,132},{416,408},{20,40},{20,236},{320,140},{264,272},{328,240},{356,172},{72,344},{100,32},{208,100},{324,320},{224,140},{92,180},{220,380} };
static void v2SurfWater(float dist, uint8_t tod) {
  scScreen();
  scGradeTod = tod;
  const Rgb band[2] = { 0x2F78C8, 0x3F8AD8 };  // deep, shallow: each 116 px
  int ob = SNAP2((int)(dist / 2)), oc = SNAP2((int)dist);
  for (int b = ob / 116; b * 116 - ob < V2_W; b++) scRect(0, b * 116 - ob, V2_W, b * 116 - ob + 115, band[b & 1]);
  for (int b = ob / 116; b * 116 - 8 - ob < V2_W; b++)  // the seams, the checker moving with the water
    for (int wy = b * 116 - 8; wy < b * 116 + 8; wy += 4)
      for (int x = 0; x < V2_W; x += 4)
        if ((x / 4 + scFl4(wy)) % 2 == 0) scCell(x, wy - ob, wy < b * 116 ? band[b & 1] : band[(b - 1) & 1]);
  static const int8_t crest[5][3] = { { 0, 4, 0 }, { 4, 0, 1 }, { 8, 0, 1 }, { 12, 0, 1 }, { 16, 4, 0 } };  // a stepped arc
  for (auto &c : V2_CRESTS)
    for (int y = scMod(c[1] - oc, 468), k = 0; k < 2; k++, y -= 468)  // coming round again every 468 px
      for (auto &d : crest) scCell(c[0] + d[0], y + d[1], d[2] ? 0xBFE6F5 : 0x8FCBEF);
  for (auto &s : V2_SPECKS)
    for (int y = scMod(s[1] - oc, 468), k = 0; k < 2; k++, y -= 468) scCell(s[0], y, 0x6FB2EC);
  scGradeTod = 0;
}

// Volley: a mown court from above in striped greens, chalk lines, a net with a checker mesh, packed clay
// either side with grit in it (g_volley). Moved onto the game's court: the side lines on its walls (VB_LEFT
// and VB_RIGHT), the net's tape on VB_TOP, where the ball crosses (44 px under the mockup's), the attack line
// where the game has it.
static const int16_t V2_GRIT[160][3] = {  // the mockup's random.Random(9); 1: a light one
  {236,312,1},{188,136,0},{68,92,0},{440,344,1},{0,172,0},{256,236,0},{456,308,1},{40,168,0},{280,312,0},{356,20,1},
  {372,192,0},{84,360,0},{228,368,1},{216,80,0},{84,120,0},{24,56,1},{64,256,0},{444,300,0},{32,396,1},{352,196,0},
  {404,380,0},{452,52,1},{148,104,0},{344,112,0},{368,404,1},{212,452,0},{44,392,0},{136,104,1},{200,140,0},{172,412,0},
  {20,100,1},{360,452,0},{0,448,0},{208,28,1},{456,192,0},{432,248,0},{68,12,1},{120,216,0},{376,464,0},{432,56,1},
  {304,0,0},{60,388,0},{296,100,1},{456,436,0},{100,168,0},{4,456,1},{40,68,0},{276,8,0},{256,40,1},{292,252,0},
  {272,100,0},{212,32,1},{200,96,0},{324,388,0},{44,356,1},{296,72,0},{88,308,0},{368,20,1},{24,136,0},{284,348,0},
  {308,436,1},{76,380,0},{136,376,0},{292,16,1},{60,444,0},{360,204,0},{460,120,1},{80,312,0},{256,20,0},{376,184,1},
  {432,344,0},{264,300,0},{288,396,1},{352,44,0},{444,176,0},{56,440,1},{448,296,0},{184,228,0},{104,204,1},{100,292,0},
  {380,8,0},{192,408,1},{308,168,0},{0,220,0},{56,108,1},{112,224,0},{136,164,0},{416,44,1},{156,320,0},{144,52,0},
  {264,400,1},{28,12,0},{192,396,0},{284,412,1},{216,252,0},{176,360,0},{396,124,1},{288,376,0},{32,216,0},{328,116,1},
  {48,388,0},{204,260,0},{188,440,1},{284,188,0},{68,340,0},{148,84,1},{352,428,0},{448,132,0},{12,24,1},{412,88,0},
  {132,84,0},{60,308,1},{72,4,0},{24,28,0},{228,104,1},{400,196,0},{148,312,0},{4,408,1},{180,144,0},{72,244,0},
  {284,140,1},{68,44,0},{380,284,0},{148,356,1},{60,32,0},{212,228,0},{72,360,1},{284,388,0},{404,196,0},{300,452,1},
  {408,84,0},{336,364,0},{140,392,1},{304,448,0},{308,252,0},{176,48,1},{24,140,0},{268,64,0},{88,408,1},{320,420,0},
  {40,80,0},{396,404,1},{112,436,0},{4,100,0},{88,240,1},{232,300,0},{284,276,0},{196,40,1},{88,280,0},{244,300,0},
  {132,272,1},{32,332,0},{12,296,0},{296,452,1},{220,276,0},{156,268,0},{268,272,1},{328,464,0},{404,32,0},{448,328,1} };
static void scCourt(int tod) {
  scGradeTod = tod;
  scRect(0, 0, V2_W, V2_W, 0xC8643C);
  for (auto &g : V2_GRIT) scCell(g[0], g[1], g[2] ? 0xD87A50 : 0xA84E30);
  const int L = VB_LEFT - 2, R = VB_RIGHT + 2, dy = 44;  // the court's outer edges; the mockup's net, moved down
  static const Rgb stripe[6] = { 0x3C8A4C, 0x4A9A58, 0x3C8A4C, 0x4A9A58, 0x3C8A4C, 0x4A9A58 };
  static const int16_t edge[7] = { 52 + 44, 120 + 44, 188 + 44, 256 + 44, 324 + 44, 392 + 44, 466 };
  scBands(stripe, edge, 6, L, R);
  scRect(L, edge[0], L + 4, V2_W, 0xFFFFFF);  // the side lines,
  scRect(R - 4, edge[0], R, V2_W, 0xFFFFFF);
  scRect(L, edge[0], R, edge[0] + 4, 0xFFFFFF);  // the line under the net
  scRect(L, 196, R, 200, 0xFFFFFF);              // and the attack line
  for (int cy = 28 + dy; cy < 52 + dy; cy += 4)  // the net
    for (int cx = L - 12; cx < R + 14; cx += 4) scCell(cx, cy, (cx / 4 + cy / 4) % 2 ? 0x1B1B25 : 0xE8E8F0);
  scRect(L - 12, 24 + dy, R + 14, 27 + dy, 0xFFFFFF);
  scRect(L - 16, 20 + dy, L - 9, 60 + dy, 0x8A8FA6);
  scRect(R + 10, 20 + dy, R + 17, 60 + dy, 0x8A8FA6);
  scGradeTod = 0;
}

// Who's That?: the classic burst of rays in two blues, stepped on the grid, with a lighter middle and a
// checker edge round it (g_quiz). Showdown has the same burst in pinks. It doesn't change with the hour.
static void scBurst(int pink) {  // 0 blue (Who's That?), 1 pink (Showdown), 2 gold (a catch)
  static const Rgb A[3] = { 0x3F8FD8, 0xC84874, 0xE8A23C }, B[3] = { 0x5AA8EC, 0xD8608A, 0xF0C04A }, G[3] = { 0x8CC8F4, 0xEE9AB4, 0xFFF0B0 };
  const Rgb a = A[pink], b = B[pink], glow = G[pink];
  for (int cy = 0; cy < V2_W; cy += 4)
    for (int cx = 0; cx < V2_W; cx += 4) {
      int dx = cx + 2 - 233, dy = cy + 2 - 200, r2 = dx * dx + dy * dy;
      double ang = atan2((double)dy, (double)dx) * 57.29577951308232;  // in degrees, as math.degrees
      if (ang < 0) ang += 360;
      Rgb c = (int)(ang / 15) % 2 ? a : b;
      if (r2 < 110 * 110 || (r2 < 126 * 126 && (cx / 4 + cy / 4) % 2)) c = glow;
      scCell(cx, cy, c);
    }
}

// The battle's backdrop: its zone's scene (a wild battle's is the meadow, as g_battle draws it), and two
// grassy bases where the game stands the two fighters, lit along the top with a dark underside under them
// (battle_hud, which has them in the Forest). The catch has the scene alone: there it runs about.
static int16_t v2BtlFoe[2], v2BtlMe[2];  // where the fighters' feet are: set by the battle
static void scMeadowBattle(uint8_t tod) {
  const ScPal &p = SC_DAY;
  const ScPal &s = tod == 2 ? SC_NIGHT : tod == 1 ? SC_DUSK_SKY : SC_DAY;
  scSky(s.top, s.bot);
  scSun(s, tod == 2, V2_BTL_SUN_X, V2_BTL_SUN_Y);  // up where the zones' battles have it (it was under the wild one's
  scCloud(s, 128, 146, 3);                       // name, at 110, 120; Fedor: "Move the sun up as well"), the cloud left
  scGradeTod = tod;
  static const ScEll nearB[1] = { { -400, 250, 866, 1100 } };  // the near hill comes up higher than at home
  ScLayer L[3] = { { p.far, SC_FAR, 2 }, { p.mid, SC_MID, 2 }, { p.near, nearB, 1 } };
  scHills(L, 3, p.lit, 1);
  static const int16_t trees[2][2] = { { 40, 196 }, { 76, 206 } };  // off to the left, clear of the foe's base
  for (auto &t : trees) scRole(SPR_V2_TREE, 10, t[0], t[1], 3, p, p.mid);
  scHills(L, 3, p.lit, 2);
  scGradeTod = 0;
}
// The earth a base stands on (Fedor: "For all the floating pads that the pokemon are on, can we add a chunk of earth
// under it. Would be nice to add a bit more "weight" to it"): a rocky lump hanging under the pad, from just under its
// top down to a blunt point depth px lower, on the 4 px grid. Lit from the upper left as the scene is: its left edge
// light, its right edge and bottom dark, a darker stratum now and then and a few pebbles, in the zone's earth (brown
// dirt under grass, packed sand on the Beach, rock in the Cave and the Mansion)
static void scEarthChunk(int8_t zone, int cx, int y0, int hw, int depth) {
  Rgb mid = 0x8A5A36, lit = 0xA8744A, dark = 0x5E3A24, deep = 0x3F2618, stone = 0xB8A890;  // dirt
  if (zone == Z_BEACH) mid = 0xC8A46A, lit = 0xDCBC84, dark = 0xA07A48, deep = 0x7A5A34, stone = 0xF2E6C8;
  else if (zone == Z_CAVE) mid = 0x5A5568, lit = 0x726C82, dark = 0x3E3A4A, deep = 0x2A2734, stone = 0x8C86A0;
  else if (zone == Z_MANSION) mid = 0x3A3048, lit = 0x4E4262, dark = 0x262034, deep = 0x181424, stone = 0x6A5E80;
  int top = y0 / 4 * 4, rows = depth / 4;
  for (int i = 0; i <= rows; i++) {
    float t = i / (float)rows;
    int w = (int)(hw * 0.8f * powf(1 - t, 1.15f)) + 6;
    int jl = ((i * 5 + cx / 4) % 3 - 1) * 4, jr = ((i * 7 + cx / 4) % 3 - 1) * 4;  // a rocky edge, the same each time
    int x0 = (cx - w + jl) / 4 * 4, x1 = (cx + w + jr) / 4 * 4, y = top + i * 4;
    bool stratum = i % 4 == 2;
    for (int x = x0; x <= x1; x += 4) {
      Rgb c = t > 0.55f ? scMix(mid, dark, (t - 0.55f) * 1.6f) : mid;
      if (stratum) c = scMix(c, dark, .45);
      if (x <= x0 + 4) c = lit;                  // the light from the upper left
      if (x >= x1 - 4) c = dark;                 // its shaded side
      if (x == x1 || i == rows) c = deep;        // and its outline, right and below
      else if (x > x0 + 4 && x < x1 - 8 && ((x / 4) * 13 + (y / 4) * 7) % 29 == 0) c = stone;  // a pebble
      scCell(x, y, c);
    }
  }
}
// a base under feet at (x, y): hw either side, up above them and down below (as battle_hud has them), in the
// zone's colours (the Forest's and the meadow's are the mockups'; the others have their ground's colour, lit
// and shaded the same way)
static void scBase(int8_t zone, uint8_t tod, int x, int y, int hw, int up, int down, bool mine) {
  Rgb fill = 0x74BF74, lit = 0x8CD08A, under = 0x3F7E52;  // the meadow's
  if (zone == Z_FOREST) fill = 0x4F9A55, lit = 0x74BF74, under = 0x234A30;
  else if (zone >= 0) {
    ScPal p = zone == Z_FIELD ? scFieldPal() : zone == Z_BEACH ? scBeachPal() : zone == Z_CAVE ? scCavePal() : scMansionPal();
    fill = p.near;
    lit = scMix(p.near, 0xFFFFFF, .25);
    under = scMix(p.near, p.dark, .85);
  }
  scGradeTod = zone == Z_CAVE || zone == Z_MANSION ? 0 : tod;
  ScEll e = scE(x - hw, y - up, x + hw, y + down);
  scEarthChunk(zone, x, y + down - 4, hw, mine ? 48 : 40);  // the earth under it, the pad on top
  scOval(scE(e.x0, e.y0 + 8, e.x1, e.y1 + 8), under);
  scOval(e, fill, lit);
  if (zone < 0) {  // the meadow's: a lighter middle and grass at its foot (where g_battle has them)
    scOval(scE(e.x0 + 18, e.y0 + 8, e.x1 - 18, e.y1 - 6), 0x86C98A);
    scTall(e.x0 + (mine ? 14 : 12), e.y1 - (mine ? 16 : 10), fill);
    scTall(e.x1 - (mine ? 22 : 20), e.y1 - (mine ? 22 : 14), fill);
  }
  scGradeTod = 0;
}
static void twPaintHall(int arg);  // Knomi Tower's halls (tower_v2.h)
#define V2_ZONE_TOWER 16           // a battle's zone from here up: Knomi Tower's hall of that floor
static void scBattle(int key) {  // key: (zone + 1) * 8 + tod * 2 + bases
  int8_t zone = key / 8 - 1;
  uint8_t tod = key / 2 % 4;
  if (zone >= V2_ZONE_TOWER) {  // Knomi Tower: the floor's hall, two stone daises
    twPaintHall(zone - V2_ZONE_TOWER);
    if (!(key & 1)) return;
    for (int k = 0; k < 2; k++) {
      int x = k ? v2BtlMe[0] : v2BtlFoe[0], y = k ? v2BtlMe[1] : v2BtlFoe[1], hw = k ? 100 : 80, up = k ? 28 : 24, down = k ? 22 : 16;
      ScEll e = scE(x - hw, y - up, x + hw, y + down);
      scOval(scE(e.x0, e.y0 + 8, e.x1, e.y1 + 8), 0x3A3046);
      scOval(e, 0x8A8098, 0xC8C0D4);
      scOval(scE(e.x0 + 18, e.y0 + 8, e.x1 - 18, e.y1 - 6), 0xA49AB4);
    }
    return;
  }
  scBattleSky = true;  // the sun or the moon up out of the wild Pokemon's way
  if (zone < 0) scMeadowBattle(tod);
  else scPaint(zone, zone == Z_CAVE || zone == Z_MANSION ? 0 : tod);
  scBattleSky = false;
  if (!(key & 1)) return;
  scBase(zone, tod, v2BtlFoe[0], v2BtlFoe[1], 80, 24, 16, false);
  scBase(zone, tod, v2BtlMe[0], v2BtlMe[1], 100, 28, 22, true);
}
// The bases hover, each bobbing gently on its own (a few pixels, every 2.6 s, the wild one's half a beat behind), and
// yours casts a shadow on the ground under it, smaller as it rises (Fedor: "Lets add a shadow under the one holding
// our pokemon to make it look like its hovering a bit off the ground. Maybe add a slight bob to it to give them both
// that hover effect"). The fighters ride with them (renderBattle). The scene and the scene with its bases are each
// painted once; every frame the scene goes down, then your base's shadow, then each base's pixels (where the two
// differ) at its height now, on the 2 px grid
#define V2_PAD_BOB_MS 2600
#define V2_PAD_SHADOW_Y 410  // your base's shadow, on the ground under the earth's point
static int v2BtlBobMe = 0, v2BtlBobFoe = 0;  // how far each base is from where it's painted now (renderBattle)
static uint16_t *v2BtlBases = nullptr;        // the battle's scene with its bases
static int v2BtlBasesKey = -1;
static int v2PadBob(uint32_t now, float phase) {
  if (G_SHARP) return SNAP4((int)lroundf(4.0f * sinf(now * (6.2831853f / V2_PAD_BOB_MS) + phase)) + 2);  // (whole cells)
  return SNAP2((int)lroundf(3.0f * sinf(now * (6.2831853f / V2_PAD_BOB_MS) + phase)));
}
static void v2PadBlit(uint16_t *fb, const uint16_t *s, const uint16_t *b, int cx, int cy, int hw, int up, int down, int dy) {
  int x0 = cx - hw - 8, x1 = cx + hw + 8, y0 = cy - up - 8, y1 = cy + down + 64;  // the base and the earth under it
  if (x0 < 0) x0 = 0;
  if (x1 > V2_W - 1) x1 = V2_W - 1;
  if (y0 < 0) y0 = 0;
  if (y1 > V2_W - 1) y1 = V2_W - 1;
  for (int y = y0; y <= y1; y++) {
    int ty = y + dy;
    if (ty < 0 || ty >= V2_W) continue;
    for (int x = x0; x <= x1; x++)
      if (b[y * V2_W + x] != s[y * V2_W + x]) fb[ty * V2_W + x] = b[y * V2_W + x];
  }
}
// zone: the battle's Travel zone, or -1 for a wild battle (the meadow); bases: false for the catch
static void v2BattleScene(int zone, bool bases, int foeX, int foeY, int meX, int meY) {
  v2BtlFoe[0] = foeX, v2BtlFoe[1] = foeY, v2BtlMe[0] = meX, v2BtlMe[1] = meY;
  int key = (zone + 1) * 8 + v2HourTod() * 2;
  v2BtlBobMe = v2BtlBobFoe = 0;
  if (!bases) {
    v2Cached(200 + key, scBattle, key);
    return;
  }
  uint16_t *fb = (uint16_t *)gfx->getFramebuffer();
  if (!v2BtlBases) v2BtlBases = (uint16_t *)ps_malloc(V2_W * V2_W * sizeof(uint16_t));
  if (v2BtlBases && v2BtlBasesKey != key) {  // the scene with its bases, once
    v2Cached(200 + key + 1, scBattle, key + 1);
    memcpy(v2BtlBases, fb, V2_W * V2_W * sizeof(uint16_t));
    v2BtlBasesKey = key;
  }
  v2Cached(200 + key, scBattle, key);  // the scene alone (and v2SceneBuf holds it)
  if (!v2BtlBases || !v2SceneBuf) {  // (no room for the pictures: the bases where they're painted)
    v2Cached(200 + key + 1, scBattle, key + 1);
    return;
  }
  uint32_t now = millis();
  v2BtlBobMe = v2PadBob(now, 0);
  v2BtlBobFoe = v2PadBob(now, 2.4f);
  v2PetShadow(meX, V2_PAD_SHADOW_Y, 58 + 3 * v2BtlBobMe);  // higher (bob < 0): a smaller shadow
  v2PadBlit(fb, v2SceneBuf, v2BtlBases, foeX, foeY, 80, 24, 16, v2BtlBobFoe);
  v2PadBlit(fb, v2SceneBuf, v2BtlBases, meX, meY, 100, 28, 22, v2BtlBobMe);
}

static void v2TiltScene() { uint8_t t = v2HourTod(); v2Cached(100 + t, scTilt, t); }
static void v2CourtScene() { uint8_t t = v2HourTod(); v2Cached(108 + t, scCourt, t); }
static void v2BurstScene(bool pink) { v2Cached(pink ? 113 : 112, scBurst, pink ? 1 : 0); }

// Dungeon Crawler's tiles (dn_tile in rooms_px.py): flagstones lit along the top and left and shaded on the
// bottom and right, now and then a crack or moss; walls dark on top with specks and, where floor lies under
// them, a face of bricks lit along its top, a few with a flickering torch; the stairs as a stairwell going down to
// the warm, flickering light of the floor below (Fedor: in the dungeon's look, and standing out).
static void v2DnTile(uint8_t t, bool face, int tx, int ty, int sx, int sy) {
  scScreen();
  auto rr = [](int x0, int y0, int x1, int y1, Rgb c) { scRect(x0, y0, x1 - 1, y1 - 1, c); };  // x1 and y1 outside it
  const int T = DN_TILE;
  if (t == DN_WALL) {
    rr(sx, sy, sx + T, sy + T, 0x24202C);
    for (int k = 0; k < 3; k++) {
      int x = sx + (tx * 17 + k * 23) % 56 / 4 * 4, y = sy + (ty * 13 + k * 19) % 40 / 4 * 4;
      rr(x, y, x + 4, y + 4, 0x2E2A38);
    }
    if (!face) return;
    rr(sx, sy + 40, sx + T, sy + T, 0x4A4252);
    rr(sx, sy + 40, sx + T, sy + 44, 0x5E5468);
    static const int8_t course[2][3] = { { 48, 0, 8 }, { 56, 12, 6 } };  // the mortar: y, where the joints start, their height
    for (auto &c : course) {
      rr(sx, sy + c[0], sx + T, sy + c[0] + 2, 0x3A3442);
      for (int bx = c[1]; bx < T; bx += 24) rr(sx + bx, sy + c[0] - c[2], sx + bx + 2, sy + c[0], 0x3A3442);
    }
    if ((tx * 3 + ty * 5) % 7 == 0) {  // a torch on this face, its flame a little shorter every other beat
      int x = sx + 28, y = sy + 44, low = ((millis() + (tx * 7 + ty) * 97) / 170) % 2 ? 4 : 0;
      rr(x, y, x + 8, y + 16, 0x6A4428);
      rr(x - 4, y - 12 + low, x + 12, y, 0xF5863D);
      rr(x, y - 16 + low, x + 8, y - 4, 0xFFD95E);
    }
    return;
  }
  rr(sx, sy, sx + T, sy + T, 0x62584C);
  rr(sx, sy, sx + T, sy + 4, 0x7A6E60);
  rr(sx, sy, sx + 4, sy + T, 0x7A6E60);
  rr(sx + T - 4, sy, sx + T, sy + T, 0x4E463C);
  rr(sx, sy + T - 4, sx + T, sy + T, 0x4E463C);
  int h = (tx * 7 + ty * 13) % 5;
  if (h == 0) {  // a crack
    rr(sx + 20, sy + 28, sx + 36, sy + 32, 0x4E463C);
    rr(sx + 32, sy + 32, sx + 36, sy + 40, 0x4E463C);
  }
  if (h == 2) {  // moss
    rr(sx + 40, sy + 16, sx + 48, sy + 20, 0x6E8A4A);
    rr(sx + 44, sy + 12, sx + 48, sy + 16, 0x8AA860);
  }
  if (t == DN_STAIRS) {  // the way down, in the dungeon's own look and standing out (Fedor): a stairwell with a lip
                         // of the walls' stone, four steps going down into it, narrower and warmer as they go, and
                         // the light of the floor below rising from it, flickering as the torches do
    bool hi = ((millis() + (tx * 7 + ty * 3) * 61) / 170) % 2;
    rr(sx + 4, sy + 4, sx + 60, sy + 60, 0x4A4252);   // the lip
    rr(sx + 4, sy + 4, sx + 60, sy + 8, 0x5E5468);    // lit along its top
    rr(sx + 56, sy + 8, sx + 60, sy + 60, 0x3A3442);  // its right side in shade
    rr(sx + 8, sy + 56, sx + 56, sy + 60, hi ? 0x8A5A38 : 0x6E4A34);  // its near edge, lit from the stairwell
    rr(sx + 8, sy + 8, sx + 56, sy + 56, 0x16121C);   // the stairwell
    rr(sx + 12, sy + 40, sx + 52, sy + 56, hi ? 0xF5863D : 0xD66F2E);  // the light from below
    rr(sx + 20, sy + 44, sx + 44, sy + 56, hi ? 0xFFD95E : 0xF5B04A);
    rr(sx + 28, sy + 48, sx + 36, sy + 56, hi ? 0xFFF1B0 : 0xFFD95E);
    static const Rgb TREAD[4] = { 0x9A8E7E, 0xA88C68, 0xBC8C52, 0xD49442 }, RISER[4] = { 0x5E5448, 0x6C5442, 0x80583A, 0x985E30 };
    for (int i = 0; i < 4; i++) {  // each a tread and its riser
      int x0 = sx + 8 + i * 4, x1 = sx + 56 - i * 4, y = sy + 8 + i * 8;
      rr(x0, y, x1, y + 4, TREAD[i]);
      rr(x0, y + 4, x1, y + 8, RISER[i]);
    }
  }
}

// the dungeon's floor and HP in one dark panel at the top (the approved mockup, with its numbers at size 2)
static void v2DnHud(uint8_t floor, int hp, int maxHp) {
  gFillRR(131, 15, 205, 59, 10, C565(0x0d, 0x0b, 0x20));
  gFillRR(134, 18, 199, 53, 8, C565(0x1e, 0x20, 0x34));
  gDrawRR(137, 21, 193, 47, 5, C565(0x5a, 0x5f, 0x7c));
  gDrawRR(138, 22, 191, 45, 4, C565(0x5a, 0x5f, 0x7c));
  char b[16];
  snprintf(b, sizeof(b), "B%uF", floor);
  setSize(2);
  gfx->setTextColor(C565(0xf0, 0xc0, 0x4a));
  setCur(148, 26);
  printT(b);
  int hx = 148 + textW(b, 2) + 12;
  if (hx < 200) hx = 200;
  gfx->setTextColor(UI_WHITE);
  setCur(hx, 26);
  printT("HP");
  int bx = hx + 28, bw = 318 - bx;  // the bar, to the panel's right
  gfx->fillRect(bx, 28, bw, 12, C565(0x0d, 0x0b, 0x20));
  float pct = maxHp ? (float)hp / maxHp : 0;
  int w = (int)((bw - 4) * pct);
  if (w > 0) gfx->fillRect(bx + 2, 30, w, 8, pct > 0.5f ? UI_BAR_OK : (pct > 0.2f ? UI_BAR_WARN : UI_BAR_BAD));
  snprintf(b, sizeof(b), "%d/%d", hp, maxHp);
  gfx->setTextColor(C565(0xd8, 0xdc, 0xf0));
  setCur(bx + bw / 2 - textW(b, 2) / 2, 48);
  printT(b);
}

// a V2 button: a dark rim, its colour, a lit stripe along the top (button() in the mockups)
static void v2Button(int x, int y, int w, int h, uint16_t col) {
  V2_HOVER(x, y, w, h);  // under the mouse: lifted, with what's drawn on it after (hover_v2.h)
  gFillRR(x - 3, y - 3, w + 6, h + 6, 10, V2_RIM);
  gFillRR(x, y, w, h, 8, col);
  gfx->fillRect(x + 6, y + 3, w - 12, 4, v2Blend(col, UI_WHITE, 90));  // 35% lighter
}

// Berry Drop's lives: a small heart on the 2 px grid (18 x 16, centred on cx, cy), red while the life is
// left, grey once it's gone (the card's bond has it in pink: fill and shade)
static const char *const V2_LIFE_HEART[8] = {
  "..kk.kk..", ".krrkrrk.", "krwrrrrrk", "krrrrrrRk", ".krrrrRk.", "..krrRk..", "...krk...", "....k....",
};
static void v2LifeHeart(int cx, int cy, bool full, uint16_t fill = UI_BAR_BAD, uint16_t shade = C565(0xb5, 0x32, 0x24)) {
  int x0 = SNAP2(cx - 9), y0 = SNAP2(cy - 8);
  for (int r = 0; r < 8; r++)
    for (int c = 0; V2_LIFE_HEART[r][c]; c++) {
      char ch = V2_LIFE_HEART[r][c];
      if (ch == '.') continue;
      uint16_t col = ch == 'k'   ? UI_INK
                     : !full     ? C565(0xa9, 0xb2, 0xbe)
                     : ch == 'w' ? UI_WHITE
                     : ch == 'R' ? shade
                                 : fill;
      gfx->fillRect(x0 + c * 2, y0 + r * 2, 2, 2, col);
    }
}

// a line of text over a scene (the battle has no band under it now): in its own text box
static bool gV2LineBox = false;  // battleCenterLine boxes its lines while this is on
static void v2LineBox(const char *s, int y) {
  int w = textW(s, 2) + 28;
  v2Panel(CX - w / 2, y - 7, CX + w / 2, y + 20, 8);
}

#ifdef BOARD_HOST
// For the screenshot tool: one background on its own at an hour (0 day, 1 dusk, 2 night), to set beside
// its mockup. 0 Berry Drop, 1 Rock Hopper, 2 PikaSurf, 3 Volley, 4 Who's That?, 5 Showdown, 6 the wild battle,
// 7 the Forest battle, 8 the Field's catch, 9 a dungeon room.
void v2HostBackdrop(int which, int tod) {
  scScreen();
  v2SceneKey = -1;
  scGradeTod = 0;
  switch (which) {
    case 0: scTilt(tod); break;
    case 1: scRunSky(tod); scRunLand(0, tod); break;
    case 2: v2SurfWater(0, tod); break;
    case 3: scCourt(tod); break;
    case 4: scBurst(0); break;
    case 5: scBurst(1); break;
    case 6: v2BtlFoe[0] = 330, v2BtlFoe[1] = 186, v2BtlMe[0] = 128, v2BtlMe[1] = 322; scBattle(0 * 8 + tod * 2 + 1); break;
    case 7: v2BtlFoe[0] = 330, v2BtlFoe[1] = 186, v2BtlMe[0] = 128, v2BtlMe[1] = 322; scBattle(1 * 8 + tod * 2 + 1); break;
    case 8: scBattle((Z_FIELD + 1) * 8 + tod * 2); break;
    case 9: {
      static const char *const ROOM[8] = { "#########", "#...#...#", "#.......#", "#..##...#", "#.....>.#", "##.#....#", "#...#...#", "#########" };
      scRect(0, 0, V2_W, V2_W, 0x24202C);
      int ox = 233 - 32 - 3 * 64, oy = 233 - 32 - 3 * 64 + 16;
      for (int ty = 0; ty < 8; ty++)
        for (int tx = 0; tx < 9; tx++) {
          char c = ROOM[ty][tx];
          bool face = c == '#' && ty + 1 < 8 && ROOM[ty + 1][tx] != '#';
          v2DnTile(c == '#' ? DN_WALL : c == '>' ? DN_STAIRS : DN_FLOOR, face, tx, ty, ox + tx * 64, oy + ty * 64);
        }
      break;
    }
  }
  scGradeTod = 0;
}
#endif

// The poops on the grass (Fedor: V2's own, not V1's; then "it doesnt match the art style"): drawn the way the
// scene draws its rocks, in 3 px cells, edged in a darker shade of its own brown rather than the icons' ink,
// lit from the upper left: three coils and a tip, on a soft shadow like your Pokemon's
static const char *const SPR_V2_POOP[11] = {  // 12x11
  ".....11.....",
  "....1231....",
  "....1341....",
  "...122331...",
  "...144441...",
  "..12233341..",
  "..13334441..",
  ".1444444441.",
  "122333333341",
  "133333344441",
  ".1111111111.",
};
static void v2PoopIcon(int x, int y) {  // in the 36 px square at (x, y), standing on its bottom
  const Rgb base = 0x8A5A30, dark = 0x4A2C18;
  const ScKey K[4] = { { '1', dark }, { '2', scMix(base, 0xFFFFFF, .38) }, { '3', base }, { '4', scMix(base, dark, .45) } };
  scScreen();
  uint8_t z = v2HomeZone();
  scGradeTod = z == Z_CAVE || z == Z_MANSION ? 0 : v2HomeTod();  // dusk and night dim it with the land, as the rocks
  v2PetShadow(x + 20, y + 33, 16);
  scSprite(SPR_V2_POOP, 11, x, y + 3, 3, K, 4);
  scGradeTod = 0;
}
// Where they land (Fedor: "Maybe is can appear randomly anywhere around the pokemon. No need to keep it in one spot"):
// each new one on a free spot picked at random round your Pokemon, a spot being where its bottom middle stands. The two
// beside it, level with its feet, only while it's alone (buddies and the visitor stand there); the rest in front, short
// of the icons' band, back to front. Not saved: after a restart they land anew
static const int16_t V2_POOP_SPOT[7][2] = { { 96, 266 }, { 370, 266 }, { 142, 292 }, { 324, 292 }, { 233, 300 }, { 182, 322 }, { 284, 322 } };
static int8_t v2PoopSpot[3] = { -1, -1, -1 };  // each poop's spot, or -1
static void v2DrawPoops(int n, bool party) {
  static uint32_t rng = 0;
  if (!rng) rng = millis() * 2654435761u | 1;
  unsigned used = 0;
  for (int i = 0; i < 3; i++) {  // gone, or beside it with company: it lands again
    int8_t &s = v2PoopSpot[i];
    if (i >= n || (party && s >= 0 && s < 2)) s = -1;
    if (s >= 0) used |= 1u << s;
  }
  for (int i = 0; i < n && i < 3; i++) {
    if (v2PoopSpot[i] >= 0) continue;
    int free = 0;
    for (int j = party ? 2 : 0; j < 7; j++) free += !(used >> j & 1);
    rng = rng * 1664525u + 1013904223u;
    int k = (int)((rng >> 16) % (unsigned)free);
    for (int j = party ? 2 : 0; j < 7; j++)
      if (!(used >> j & 1) && k-- == 0) {
        v2PoopSpot[i] = (int8_t)j;
        used |= 1u << j;
        break;
      }
  }
  for (int j = 0; j < 7; j++)
    if (used >> j & 1) v2PoopIcon(V2_POOP_SPOT[j][0] - 18, V2_POOP_SPOT[j][1] - 36);
}

#include "walk_v2.h"   // step 4: the walk
#include "menus_v2.h"  // step 5: the menus
#include "starter_v2.h"  // step 6: the starter screen
#include "master_v2.h"   // step 7: fights pay, the Master Ball
#include "repel_v2.h"    // the Repel
#include "radial_v2.h"   // the radial menu: a hold on the Pokemon
#include "about_v2.h"    // Settings' first page's rows, and the About page with the coin
#include "sound_v2.h"    // the Sound page (not the Knomi): the ring's speaker
#include "cloud_v2.h"    // save codes: the Save Code page, LOAD A GAME, its messages
#include "tower_v2.h"    // Knomi Tower: Travel's second page and the climb
#include "fishing_v2.h"  // Reel Fishing: MOCKUPS only (FISHMOCK n)
#include "champions_v2.h"  // the Lv 100 Club: every Pokemon you raise kept, the Pokedex's marks, SWAP and RAISE
#include "pinball_v2.h"  // Pinball, drawn
#include "berrymatch_v2.h"  // BerryMatch, drawn
#include "picsnap_v2.h"     // Pic Snap, drawn
#include "rushdefend_v2.h"  // Rush Defend, drawn
#include "leaderboard_v2.h"  // the leaderboard on the Game Boy: a page a game, left of the cartridges
#include "slide_v2.h"    // a menu's pages slide as they turn
#include "holiday_v2.h"  // the holidays: a hat on every Pokemon at home, the snow (and the music's carol)
#include "music_v2.h"    // the music each screen wants (a computer and the web)
#include "dungeon_v2.h"  // Dungeon Crawler's finds: on the floor, in the bag, what they do
