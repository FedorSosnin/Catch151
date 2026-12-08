#pragma once
// The pixel grid (branch pixel-grid; a mockup for now). Every piece of art on one grid: cells of 4 canvas px, which
// are 2 Knomi px and 4 XL px, so nothing is drawn with bigger or smaller pixels than anything else (Fedor: "smaller
// things look sharper, larger things look pixelated. Nothing matches"). A thing's size comes from how many cells it
// has, never from drawing its cells bigger. "GRID 1" on the console turns it on, "GRID 0" back to the released look.
// Included at the top of scene_v2.h: gfx and the layout are known by then.

extern uint8_t gGrid;
extern uint32_t gAskAllUntil;  // 0 off, 1 the 4 px grid, 2 and 3 the 2 px one (Catch151.ino: the console sets it)
#define SNAP4(v) ((v) & ~3)  // (& ~3 floors negatives too)
#define G_CELL 4

// one cell, its top left at (x, y) (multiples of 4): painted (a 256) or blended
static inline void gCell(uint16_t *fb, int x, int y, uint16_t col, int a) {
  if (x < 0 || y < 0 || x > 462 || y > 462) return;
  for (int j = 0; j < 4; j++) {
    uint16_t *p = fb + (y + j) * 466 + x;
    if (a >= 256) p[0] = p[1] = p[2] = p[3] = col;
    else
      for (int i = 0; i < 4; i++) p[i] = v2Blend(p[i], col, a);
  }
}

// ---------- the grid's small font ----------
// Capitals 5 cells tall, most 3 wide (M and W 5, N, O and Q 4), a cell between letters: the Game Boy games' all-caps
// look. Lowercase comes out in capitals. On the Knomi a letter is 6 x 10 of its pixels (the old size 2 was 5 x 7, its
// strokes half as thick as everything else's).
struct GGlyph {
  char ch;
  uint8_t w;
  const char *r[5];
};
static const GGlyph G_FONT[] = {
  { 'A', 3, { "###", "#.#", "###", "#.#", "#.#" } },
  { 'B', 3, { "###", "#.#", "##.", "#.#", "###" } },
  { 'C', 3, { ".##", "#..", "#..", "#..", ".##" } },
  { 'D', 3, { "##.", "#.#", "#.#", "#.#", "###" } },
  { 'E', 3, { "###", "#..", "##.", "#..", "###" } },
  { 'F', 3, { "###", "#..", "##.", "#..", "#.." } },
  { 'G', 3, { ".##", "#..", "#.#", "#.#", ".##" } },
  { 'H', 3, { "#.#", "#.#", "###", "#.#", "#.#" } },
  { 'I', 3, { "###", ".#.", ".#.", ".#.", "###" } },
  { 'J', 3, { "..#", "..#", "..#", "#.#", ".#." } },
  { 'K', 3, { "#.#", "#.#", "##.", "#.#", "#.#" } },
  { 'L', 3, { "#..", "#..", "#..", "#..", "###" } },
  { 'M', 5, { "#...#", "##.##", "#.#.#", "#...#", "#...#" } },
  { 'N', 4, { "#..#", "##.#", "#.##", "#..#", "#..#" } },
  { 'O', 4, { ".##.", "#..#", "#..#", "#..#", ".##." } },
  { 'P', 3, { "###", "#.#", "###", "#..", "#.." } },
  { 'Q', 4, { ".##.", "#..#", "#..#", "#.#.", ".#.#" } },
  { 'R', 3, { "###", "#.#", "##.", "#.#", "#.#" } },
  { 'S', 3, { ".##", "#..", "###", "..#", "##." } },
  { 'T', 3, { "###", ".#.", ".#.", ".#.", ".#." } },
  { 'U', 3, { "#.#", "#.#", "#.#", "#.#", "###" } },
  { 'V', 3, { "#.#", "#.#", "#.#", "#.#", ".#." } },
  { 'W', 5, { "#...#", "#...#", "#.#.#", "##.##", "#...#" } },
  { 'X', 3, { "#.#", "#.#", ".#.", "#.#", "#.#" } },
  { 'Y', 3, { "#.#", "#.#", ".#.", ".#.", ".#." } },
  { 'Z', 3, { "###", "..#", ".#.", "#..", "###" } },
  { '0', 3, { "###", "#.#", "#.#", "#.#", "###" } },
  { '1', 3, { "##.", ".#.", ".#.", ".#.", "###" } },
  { '2', 3, { "##.", "..#", ".#.", "#..", "###" } },
  { '3', 3, { "###", "..#", ".##", "..#", "###" } },
  { '4', 3, { "#.#", "#.#", "###", "..#", "..#" } },
  { '5', 3, { "###", "#..", "##.", "..#", "##." } },
  { '6', 3, { ".##", "#..", "###", "#.#", "###" } },
  { '7', 3, { "###", "..#", "..#", ".#.", ".#." } },
  { '8', 3, { "###", "#.#", "###", "#.#", "###" } },
  { '9', 3, { "###", "#.#", "###", "..#", "##." } },
  { ':', 1, { ".", "#", ".", "#", "." } },
  { '.', 1, { ".", ".", ".", ".", "#" } },
  { ',', 1, { ".", ".", ".", "#", "#" } },
  { '\'', 1, { "#", "#", ".", ".", "." } },
  { '!', 1, { "#", "#", "#", ".", "#" } },
  { '?', 3, { "##.", "..#", ".#.", "...", ".#." } },
  { '-', 3, { "...", "...", "###", "...", "..." } },
  { '+', 3, { "...", ".#.", "###", ".#.", "..." } },
  { '%', 3, { "#.#", "..#", ".#.", "#..", "#.#" } },
  { '/', 3, { "..#", "..#", ".#.", "#..", "#.." } },
  { '(', 2, { ".#", "#.", "#.", "#.", ".#" } },
  { ')', 2, { "#.", ".#", ".#", ".#", "#." } },
  { ' ', 2, { "..", "..", "..", "..", ".." } },
};
static const GGlyph *gGlyph(char c) {
  if (c >= 'a' && c <= 'z') c -= 32;
  for (const GGlyph &g : G_FONT)
    if (g.ch == c) return &g;
  return &G_FONT[41];  // '?'
}
// how wide s is, in cells (UTF-8 past ASCII: a '?' each, for now)
static int gTextW(const char *s) {
  int w = 0, n = 0;
  for (const unsigned char *p = (const unsigned char *)s; *p; p++) {
    if (*p >= 0x80 && (*p & 0xC0) == 0x80) continue;  // (a character's later bytes)
    w += gGlyph(*p >= 0x80 ? '?' : (char)*p)->w;
    n++;
  }
  return n ? w + n - 1 : 0;
}
static void gText(const char *s, int x, int y, uint16_t col) {
  uint16_t *fb = (uint16_t *)gfx->getFramebuffer();
  x = SNAP4(x);
  y = SNAP4(y);
  for (const unsigned char *p = (const unsigned char *)s; *p; p++) {
    if (*p >= 0x80 && (*p & 0xC0) == 0x80) continue;
    const GGlyph *g = gGlyph(*p >= 0x80 ? '?' : (char)*p);
    for (int r = 0; r < 5; r++)
      for (int c = 0; c < g->w; c++)
        if (g->r[r][c] == '#') gCell(fb, x + c * 4, y + r * 4, col, 256);
    x += (g->w + 1) * 4;
  }
}
static void gTextC(const char *s, int y, uint16_t col) { gText(s, 233 - gTextW(s) * 2, y, col); }

// ---------- the need bars ----------
// Each bar is cells: an outline cell all round, three cells of track inside, the fill over the track from its lower
// end. Its letters can't turn along it (a letter turned is off the grid), so each has a little picture instead, upright
// in the middle of it: a berry for FOOD, a heart for JOY, a bolt for ENE, bubbles for HYG.
#define G_BAR_RM 218.0f  // the middle line, and how far either side of it the track reaches
#define G_BAR_H 6.0f
static const char *const G_BAR_ICON[4][7] = {
  { "...kk..", "..kgk..", ".krrrk.", "krwrrRk", "krrrrRk", "kRrrRRk", ".kkkkk." },     // FOOD: a berry
  { ".kk.kk.", "kppkppk", "kpwpppk", "kpppppk", ".kpppk.", "..kpk..", "...k..." },     // JOY: a heart
  { "..kkkk.", ".kyyyk.", ".kyyk..", "kyyyykk", "kkkyyk.", "..kyk..", "..kk..." },     // ENE: a bolt
  { ".kkk...", "kwcck..", "kccck..", "kccck..", ".kkk.k.", "....kwk", ".....k." },     // HYG: bubbles
};
static uint16_t gIconCol(char ch) {
  switch (ch) {
    case 'k': return C565(0x1b, 0x1b, 0x25);
    case 'r': return C565(0xe8, 0x50, 0x3a);
    case 'R': return C565(0xa8, 0x30, 0x28);
    case 'g': return C565(0x58, 0xb8, 0x68);
    case 'p': return C565(0xf0, 0x7a, 0x9a);
    case 'y': return C565(0xff, 0xd9, 0x4a);
    case 'c': return C565(0x9a, 0xdc, 0xf4);
    case 'C': return C565(0x4f, 0x93, 0xc4);
    case 'P': return C565(0xc8, 0x4a, 0x6e);
    case 'G': return C565(0x2f, 0x6a, 0x3a);
    case 'Y': return C565(0xe0, 0xa0, 0x20);
    default: return C565(0xff, 0xff, 0xff);  // 'w'
  }
}
// how far (fx, fy), from the screen's centre, is from the arc rm, a0..a1 degrees (its ends round)
static float gArcDist(float fx, float fy, float rm, float a0, float a1) {
  const float D = 0.01745329f;
  float t = atan2f(fy, fx) * 57.29578f;
  while (t < a0) t += 360;
  if (t <= a1) return fabsf(sqrtf(fx * fx + fy * fy) - rm);
  float d0 = hypotf(fx - rm * cosf(a0 * D), fy - rm * sinf(a0 * D)), d1 = hypotf(fx - rm * cosf(a1 * D), fy - rm * sinf(a1 * D));
  return d0 < d1 ? d0 : d1;
}
static void gBar(int bi, uint8_t val, bool dim) {
  const V2Bar &b = V2_BARS[bi];
  uint16_t *fb = (uint16_t *)gfx->getFramebuffer();
  float a0 = b.a0, a1 = b.a1, span = (a1 - a0) * val / 100;
  float f0 = b.leftSide ? a0 : a1 - span, f1 = b.leftSide ? a0 + span : a1;
  uint16_t fill = val >= 50 ? V2_BAR_OK : val >= 25 ? V2_BAR_WARN : V2_BAR_BAD;
  if (dim) fill = v2Blend(fill, C565(0x1e, 0x26, 0x46), 102);
  uint16_t lite = v2Blend(fill, 0xFFFF, 70);  // the fill's outer row, a little lighter: the light from above
  for (int y = 0; y < 466; y += 4)
    for (int x = 0; x < 466; x += 4) {
      float fx = x + 2 - 233.0f, fy = y + 2 - 233.0f, r = sqrtf(fx * fx + fy * fy);
      if (r < G_BAR_RM - G_BAR_H - 6 || r > G_BAR_RM + G_BAR_H + 6) continue;
      float d = gArcDist(fx, fy, G_BAR_RM, a0, a1);
      if (d > G_BAR_H + 4) continue;
      if (d > G_BAR_H) {  // the outline
        gCell(fb, x, y, V2_TRACK, 190);
        continue;
      }
      if (val && gArcDist(fx, fy, G_BAR_RM, f0, f1) <= G_BAR_H) gCell(fb, x, y, r > G_BAR_RM + 2 ? lite : fill, 256);
      else gCell(fb, x, y, V2_TRACK, 90);
    }
  // its picture, upright on the bar's middle
  const float D = 0.01745329f, mid = (a0 + a1) / 2 * D;
  int cx = (int)(233 + G_BAR_RM * cosf(mid)), cy = (int)(233 + G_BAR_RM * sinf(mid));
  const char *const *ic = G_BAR_ICON[bi];
  int w = (int)strlen(ic[0]), x0 = SNAP4(cx - w * 2 + 2), y0 = SNAP4(cy - 14 + 2);
  for (int r = 0; r < 7; r++)
    for (int c = 0; ic[r][c]; c++)
      if (ic[r][c] != '.') gCell(fb, x0 + c * 4, y0 + r * 4, dim ? v2Blend(gIconCol(ic[r][c]), C565(0x1e, 0x26, 0x46), 102) : gIconCol(ic[r][c]), 256);
}

// ---------- the band under the icons ----------
// The same see-through band, in whole cells: a lighter cell along its edge, then the band.
static void gBand(uint16_t col, int ra, int ta, int G) {  // G: the cell, 4 or 2 px
  uint16_t *fb = (uint16_t *)gfx->getFramebuffer();
  const float rm = (V2_BAND_RIN + V2_BAND_ROUT) / 2.0f, h = (V2_BAND_ROUT - V2_BAND_RIN) / 2.0f;
  for (int y = 200; y < 466; y += G)
    for (int x = 0; x < 466; x += G) {
      float fx = x + G / 2.0f - 233.0f, fy = y + G / 2.0f - 233.0f;
      float d = gArcDist(fx, fy, rm, V2_BAND_A0, V2_BAND_A1);
      if (d > h + G) continue;
      int a = d > h ? ra : ra + ta;
      for (int j = 0; j < G && y + j < 466; j++)
        for (int i = 0; i < G && x + i < 466; i++) fb[(y + j) * 466 + x + i] = v2Blend(fb[(y + j) * 466 + x + i], col, a);
    }
}

// ---------- scenery drawn at 3x until now ----------
// A tree, a tuft or a cloud the scenes drew at 3 px a pixel comes out a third bigger at 4. Where that matters (a far
// row of pines is a far row because they're smaller), it has a smaller drawing of its own: fewer pixels, the same
// cells. Its foot stays where the old one's was.
static const char *const G_PINE_SM[9] = {  // 8x9 (SPR_V2_PINE at 3x was 30 x 36 px; this is 32 x 36)
  "...11...",
  "..1231..",
  ".122331.",
  "..1231..",
  ".122331.",
  "12233341",
  "11111111",
  "...55...",
  "...55...",
};
static const char *const G_TREE_SM[8] = {  // 8x8 (SPR_V2_TREE at 3x was 30 x 30)
  "..1111..",
  ".122231.",
  "12223331",
  "12233341",
  "13333441",
  ".134441.",
  "..1441..",
  "...55...",
};
static const char *const G_GRASS_SM[4] = {  // 9x4 (SPR_V2_TALLGRASS at 3x was 36 x 15)
  ".G...G..G",
  "Gg.GgG.Gg",
  "gGGgGgGgG",
  "GgGgGgGgG",
};
static const char *const G_GRASS_XS[3] = {  // 6x3: the walk's farthest tufts (2x: 24 x 10)
  ".G..G.",
  "GgGGgG",
  "gGgGgG",
};
static const char *const G_CLOUD_SM[4] = {  // 10x4 (SPR_V2_CLOUD at 3x was 42 x 15)
  "...xxx....",
  ".xxxxxx.x.",
  "xxxxxxxxxx",
  ".ssssssss.",
};
// the smaller drawing for rows drawn at s (or the rows themselves), and how far to move it so its foot stays put
static const char *const *gSmallOf(const char *const *rows, int &nr, int s, int &x, int &y) {
  if (s >= 4) return rows;
  struct Sub { const char *const *from, *const *to; int toN; };
  static const Sub SUBS[] = { { SPR_V2_PINE, G_PINE_SM, 9 }, { SPR_V2_TREE, G_TREE_SM, 8 }, { SPR_V2_TALLGRASS, G_GRASS_SM, 4 },
                              { SPR_V2_CLOUD, G_CLOUD_SM, 4 } };
  if (s <= 2 && rows == SPR_V2_TALLGRASS) {
    x += (12 * s - 24) / 2;
    y += nr * s - 12;
    nr = 3;
    return G_GRASS_XS;
  }
  for (const Sub &u : SUBS)
    if (u.from == rows) {
      int w = (int)strlen(rows[0]), w2 = (int)strlen(u.to[0]);
      x += (w * s - w2 * 4) / 2;
      y += nr * s - u.toN * 4;
      nr = u.toN;
      return u.to;
    }
  return rows;
}

// ======================================================================================================
// The fine grid (GRID 2 and 3): cells of 2 canvas px, a Knomi pixel and 2 XL px, the finest the Knomi shows. More
// detail everywhere rather than bigger pixels (Fedor: "go in the opposite direction and go smaller pixels with more
// detail everywhere. I can imagine this mockup on larger screens like the mac/pc/XL is going to look way worse").
// What was drawn at 4 px a pixel keeps its size with twice the pixels each way: Scale2x makes them from the same
// drawing (the Pokemon from their SpriteCollab sprites, nothing drawn by hand). GRID 2 to 5 have the needs in four styles
// (gGauge), two each side (Fedor: "Maybe something like 2 circles on left and right each").
// GRID 6, sharp: Scale2x melts the art (Fedor: "Everything just kind of looks like its melted instead of looking like
// sharp pixel art"; it rounds every corner and runs small details together, as the Game Boy's buttons). So the world
// (Pokemon, scenery, icons, hills) on the 4 px grid, each pixel plainly doubled as GRID 1, and the things over it
// (the clock, level and mood, the needs) on the 2 px one: calmer rings, no disc, the picture plainly doubled.
#define G_FINE (gGrid >= 2 && gGrid <= 5)  // the world Scale2x'd into 2 px cells
#define G_SHARP (gGrid >= 6)  // 6 thin rings, 7 the pictures alone, 8 bars on the buttons, 9 a thought bubble when low,
                              // 10 up to four bubbles, 11 four upright bars over the bag, 12 today's bars on the rim
                              // sharp, 13 those and the bubbles, 14 as 12 with the 13 tallest Pokemon at 2, 15 as 12
                              // with a tall one standing lower (gPmdCeil)
#define G_W4 (gGrid == 1 || gGrid >= 6)  // the world on the 4 px grid, plainly doubled
#define G_HUD2 (gGrid >= 2)              // the header and the needs on the 2 px grid
static inline int gStep() { return G_FINE ? 2 : 4; }

// Scale2x (EPX): each pixel into four, a corner taking two neighbours' colour where they agree and the other two
// don't, so stair steps become diagonals and curves come out rounder, with no new colours. px(c, r) gives a pixel's
// key, -1 see-through (outside the drawing too); row(oy, keys, n) gets each of the 2h rows out, 2w keys long.
#define G_SX_MAX 160
template <class Px, class Row>
static void gScale2x(int w, int h, Px px, Row row) {
  if (w > G_SX_MAX) w = G_SX_MAX;
  int32_t o0[2 * G_SX_MAX], o1[2 * G_SX_MAX];
  for (int r = 0; r < h; r++) {
    for (int c = 0; c < w; c++) {
      int32_t P = px(c, r), A = px(c, r - 1), B = px(c + 1, r), C = px(c - 1, r), D = px(c, r + 1);
      o0[2 * c] = (C == A && C != D && A != B) ? A : P;
      o0[2 * c + 1] = (A == B && A != C && B != D) ? B : P;
      o1[2 * c] = (D == C && D != B && C != A) ? C : P;
      o1[2 * c + 1] = (B == D && B != A && D != C) ? D : P;
    }
    row(2 * r, o0, 2 * w);
    row(2 * r + 1, o1, 2 * w);
  }
}
// the opaque runs of a row of keys: emit(c0, len, key)
template <class Emit>
static void gRuns(const int32_t *k, int n, Emit emit) {
  int c = 0;
  while (c < n) {
    int c0 = c;
    int32_t key = k[c];
    while (++c < n && k[c] == key) {}
    if (key >= 0) emit(c0, c - c0, key);
  }
}
// a drawing of characters (keyed by fn), Scale2x'd into 2 px cells, its top left at (x, y)
template <class Col>
static void gDrawMap2x(const char *const *map, int w, int h, int x, int y, Col col) {
  gScale2x(w, h, [&](int c, int r) -> int32_t { return c < 0 || r < 0 || c >= w || r >= h || map[r][c] == '.' ? -1 : (int32_t)(uint8_t)map[r][c]; },
           [&](int oy, const int32_t *o, int n) {
             gRuns(o, n, [&](int c0, int len, int32_t k) { gfx->fillRect(x + c0 * 2, y + oy * 2, len * 2, 2, col((char)k)); });
           });
}

// the Pokemon's name: the classic 5x7 font Scale2x'd, so as big as size 4 with rounded strokes
static void gNameFine(const char *name, int y, uint16_t col, int w4) {
  int n = (int)strlen(name), step = w4 <= 240 ? 24 : 22;
  int x = (233 - (n * step - 4) / 2) & ~1;
  for (int i = 0; i < n; i++, x += step) {
    uint8_t ch = (uint8_t)name[i];
    gScale2x(5, 7, [&](int c, int r) -> int32_t { return c >= 0 && c < 5 && r >= 0 && r < 7 && (GLCD_FONT[ch * 5 + c] >> r & 1) ? 0 : -1; },
             [&](int oy, const int32_t *o, int m) {
               gRuns(o, m, [&](int c0, int len, int32_t) { gfx->fillRect(x + c0 * 2, y + oy * 2, len * 2, 2, col); });
             });
  }
}

// ---------- GRID 8: each need on the button that sees to it ----------
// The bag feeds, the Game Boy plays, the moon puts it to bed, the drop bathes it (the map has none): over each, a small
// bar as a Pokemon's HP bar has it, green, then amber under half, red under a quarter. On the 2 px grid.
static void gHpBar(int cx, int top, uint8_t val, bool dim) {
  const int W = 48, H = 10;
  int x = (cx - W / 2) & ~1, y = top & ~1;
  uint16_t fill = val >= 50 ? V2_BAR_OK : val >= 25 ? V2_BAR_WARN : V2_BAR_BAD;
  const uint16_t night = C565(0x1e, 0x26, 0x46), ink = C565(0x1b, 0x1b, 0x25);
  if (dim) fill = v2Blend(fill, night, 102);
  uint16_t lite = v2Blend(fill, 0xFFFF, 90);
  gfx->fillRect(x + 2, y, W - 4, 2, ink);  // the frame, its corners cut
  gfx->fillRect(x + 2, y + H - 2, W - 4, 2, ink);
  gfx->fillRect(x, y + 2, 2, H - 4, ink);
  gfx->fillRect(x + W - 2, y + 2, 2, H - 4, ink);
  uint16_t *fb = (uint16_t *)gfx->getFramebuffer();
  for (int yy = y + 2; yy < y + H - 2; yy++)  // the track: see-through dark
    for (int xx = x + 2; xx < x + W - 2; xx++) fb[yy * 466 + xx] = v2Blend(fb[yy * 466 + xx], V2_TRACK, 190);
  int fw = ((W - 4) * val / 100) & ~1;
  if (val && fw < 2) fw = 2;
  if (fw) {
    gfx->fillRect(x + 2, y + 2, fw, 2, lite);  // a lighter top row, as the HP bars
    gfx->fillRect(x + 2, y + 4, fw, H - 6, fill);
  }
}

// ---------- the needs as four circles ----------
static const char *const G_GAUGE_ICON[4][12] = {  // 12x12, drawn at the fine grid's own size (2 px cells)
  {  // FOOD
    "......kk....",
    ".....kGk.kk.",
    "..kk.kGkkggk",
    ".krrkkkkggk.",
    "krwrrrrrkk..",
    "krwrrrrrrRk.",
    "krrrrrrrrRk.",
    "krrrrrrrrRk.",
    "krrrrrrrRRk.",
    ".krrrrrRRk..",
    ".kRrkkkRRk..",
    "..kk...kk...",
  },
  {  // JOY
    "............",
    "..kkk..kkk..",
    ".kpppkkpppk.",
    "kpwwppppppPk",
    "kpwpppppppPk",
    "kppppppppPPk",
    ".kppppppPPk.",
    "..kppppPPk..",
    "...kppPPk...",
    "....kPPk....",
    ".....kk.....",
    "............",
  },
  {  // ENE
    "......kkkk..",
    ".....kyyyk..",
    "....kyyyk...",
    "...kyyyk....",
    "..kyyyykkkk.",
    ".kyyyyyyyYk.",
    ".kkkkyyyYk..",
    "....kyyYk...",
    "...kyyYk....",
    "...kyYk.....",
    "..kyYk......",
    "..kkk.......",
  },
  {  // HYG: three soap bubbles
    ".kk....kkkk.",
    "kwck..kwwcck",
    ".kk...kwccck",
    "......kccCck",
    "..kkkkkcCCck",
    ".kwwcckkkkk.",
    "kwwcccck....",
    "kwccccck....",
    "kcccccck....",
    "kcccccCk....",
    ".kccCCk.....",
    "..kkkk......",
  },
};
// GRID 9: nothing on screen while all is well; the lowest need under half in a thought bubble by its head: the
// home's see-through dark, a 2 px outline, its picture inside
static void gNeedBubble(int px, int topY, bool dim) {
  uint8_t v[4] = { pet.fullness, pet.joy, pet.energy, pet.hygiene };
  int lo = -1;
  for (int i = 0; i < 4; i++)
    if (v[i] < 50 && (lo < 0 || v[i] < v[lo])) lo = i;
  if (lo < 0 || dim) return;
  uint16_t *fb = (uint16_t *)gfx->getFramebuffer();
  const uint16_t ink = C565(0x1b, 0x1b, 0x25);
  int bx = SNAP4(px + 58), by = SNAP4(topY - 8);
  if (by < 128) by = 128;  // clear of the mood line
  auto disc = [&](int cx, int cy, float R, bool outline) {
    for (int y = cy - (int)R - 2; y <= cy + (int)R + 2; y += 2)
      for (int x = cx - (int)R - 2; x <= cx + (int)R + 2; x += 2) {
        float fx = x + 1 - cx, fy = y + 1 - cy, d = sqrtf(fx * fx + fy * fy);
        if (d > R || x < 0 || y < 0 || x > 464 || y > 464) continue;
        uint16_t c = outline && d > R - 2.5f ? ink : V2_TRACK;
        int a = outline && d > R - 2.5f ? 220 : 150;
        uint16_t *p = fb + y * 466 + x;
        p[0] = v2Blend(p[0], c, a), p[1] = v2Blend(p[1], c, a), p[466] = v2Blend(p[466], c, a), p[467] = v2Blend(p[467], c, a);
      }
  };
  disc(bx - 26, by + 22, 4, true);  // the little puffs toward its head
  disc(bx - 16, by + 14, 6, true);
  disc(bx, by, 22, true);
  const char *const *ic = G_GAUGE_ICON[lo];  // (12 x 12, at 2 px a pixel as the rest over the scene)
  uint16_t line = v[lo] >= 25 ? V2_BAR_WARN : V2_BAR_BAD;
  for (int r = 0; r < 12; r++)
    for (int c = 0; c < 12; c++)
      if (ic[r][c] != '.') gfx->fillRect(bx - 12 + c * 2, by - 12 + r * 2, 2, 2, ic[r][c] == 'k' ? line : gIconCol(ic[r][c]));
}

// GRID 12 (Fedor: "I think the original curves bars are still the best. Can we mock those up with the new sharp
// pixels"): today's four bars on the rim, as they are on the Knomi (2 px cells), the same arcs, rim, track and fill,
// with no soft edges anywhere. Their words can't turn with the bar and stay sharp, so each letter stands upright,
// placed along the bar's middle, white with a 2 px dark edge. GRID 13: the same, with the bubbles when it asks.
static void gRimBar(int bi, uint8_t val, const char *lab, bool dim) {
  const V2Bar &b = V2_BARS[bi];
  uint16_t *fb = (uint16_t *)gfx->getFramebuffer();
  const float rm = (V2_BAR_RIN + V2_BAR_ROUT) / 2.0f, h = (V2_BAR_ROUT - V2_BAR_RIN) / 2.0f;
  float a0 = b.a0, a1 = b.a1, span = (a1 - a0) * val / 100;
  float f0 = b.leftSide ? a0 : a1 - span, f1 = b.leftSide ? a0 + span : a1;
  uint16_t fill = val >= 50 ? V2_BAR_OK : val >= 25 ? V2_BAR_WARN : V2_BAR_BAD;
  if (dim) fill = v2Blend(fill, C565(0x1e, 0x26, 0x46), 102);
  const float D = 0.01745329f;
  // its box: the arc's ends and every quarter it passes, padded
  float xs[8], ys[8];
  int n = 0;
  xs[n] = rm * cosf(a0 * D), ys[n++] = rm * sinf(a0 * D);
  xs[n] = rm * cosf(a1 * D), ys[n++] = rm * sinf(a1 * D);
  for (int q = 0; q <= 720; q += 90)
    if (q > a0 && q < a1) xs[n] = rm * cosf(q * D), ys[n++] = rm * sinf(q * D);
  float bx0 = 1e9, by0 = 1e9, bx1 = -1e9, by1 = -1e9;
  for (int i = 0; i < n; i++) bx0 = fminf(bx0, xs[i]), bx1 = fmaxf(bx1, xs[i]), by0 = fminf(by0, ys[i]), by1 = fmaxf(by1, ys[i]);
  int x0 = ((int)(233 + bx0 - h - 4)) & ~1, x1 = (int)(233 + bx1 + h + 4), y0 = ((int)(233 + by0 - h - 4)) & ~1, y1 = (int)(233 + by1 + h + 4);
  if (x0 < 0) x0 = 0;
  if (y0 < 0) y0 = 0;
  for (int y = y0; y <= y1 && y < 465; y += 2)
    for (int x = x0; x <= x1 && x < 465; x += 2) {
      float fx = x + 1 - 233.0f, fy = y + 1 - 233.0f, d = gArcDist(fx, fy, rm, a0, a1);
      if (d > h + V2_BAR_RIM) continue;
      uint16_t *p = fb + y * 466 + x;
      uint16_t c;
      if (val && gArcDist(fx, fy, rm, f0, f1) <= h) c = fill;
      else {
        c = v2Blend(p[0], V2_TRACK, 46);  // (V2_RIM_A and V2_TRACK_A, as today: scene_v2.h)
        if (d <= h) c = v2Blend(c, V2_TRACK, 56);
        // (each cell one colour: the blend of its top left pixel, so the cell stays whole)
      }
      p[0] = p[1] = p[466] = p[467] = c;
    }
  // the word: upright letters along the middle, 16 px apart, read left to right (the top bars) or downward (the sides)
  int nl = strlen(lab);
  float mid = (a0 + a1) / 2, side = fabsf(sinf(mid * D)) < 0.7f, adv = 16.0f / rm / D;
  bool rev = side && cosf(mid * D) < 0;  // the left side's: the angle goes up the screen, the word goes down it
  int lx[16], ly[16];
  for (int i = 0; i < nl && i < 16; i++) {
    int k = rev ? nl - 1 - i : i;
    float a = (mid + (k - (nl - 1) / 2.0f) * adv) * D;
    lx[i] = ((int)lroundf(233 + rm * cosf(a)) - 5) & ~1;
    ly[i] = ((int)lroundf(233 + rm * sinf(a)) - 7) & ~1;
  }
  for (int pass = 0; pass < 2; pass++)
    for (int i = 0; i < nl && i < 16; i++) {
      uint8_t ch = (uint8_t)lab[i];
      for (int c = -1; c <= 5; c++)
        for (int r = -1; r <= 7; r++) {
          auto on = [&](int cc, int rr) { return cc >= 0 && cc < 5 && rr >= 0 && rr < 7 && (GLCD_FONT[ch * 5 + cc] >> rr & 1); };
          bool lit = on(c, r);
          if (pass == 1) {
            if (lit) gfx->fillRect(lx[i] + c * 2, ly[i] + r * 2, 2, 2, UI_WHITE);
            continue;
          }
          bool edge = false;
          for (int dc = -1; dc <= 1 && !edge; dc++)
            for (int dr = -1; dr <= 1 && !edge; dr++) edge = on(c + dc, r + dr);
          if (edge && !lit) gfx->fillRect(lx[i] + c * 2, ly[i] + r * 2, 2, 2, UI_INK);
        }
    }
}

// GRID 10 (Fedor: "I like that the pokemon can ask for things in bubbles. Maybe there are 4 bubbles it can ask for that
// can appear all at once. I also like the clean look with nothing there. However, how would you know how much you are
// feeding it"): a bubble for each need under half, each in its own place round its head (FOOD and JOY above either
// side, ENE and HYG lower down), with puffs toward it. Its rim is the gauge: a ring that empties clockwise from the
// top. The food bubble stays up while the bag is open, so the ring fills as it eats; the energy one while it sleeps,
// the hygiene one in the bath; a tap on the Pokemon puts all four up for a few seconds.
#define G_ASK_R 26
static void gAskBubble(int bx, int by, int hx, int hy, int i, uint8_t val, bool dim) {
  uint16_t *fb = (uint16_t *)gfx->getFramebuffer();
  const uint16_t night = C565(0x1e, 0x26, 0x46), ink = C565(0x1b, 0x1b, 0x25);
  uint16_t fill = val >= 50 ? V2_BAR_OK : val >= 25 ? V2_BAR_WARN : V2_BAR_BAD;
  if (dim) fill = v2Blend(fill, night, 102);
  auto put = [&](int x, int y, uint16_t c, int a) {
    if (x < 0 || y < 0 || x > 464 || y > 464) return;
    uint16_t *p = fb + y * 466 + x;
    if (a >= 256) p[0] = p[1] = p[466] = p[467] = c;
    else p[0] = v2Blend(p[0], c, a), p[1] = v2Blend(p[1], c, a), p[466] = v2Blend(p[466], c, a), p[467] = v2Blend(p[467], c, a);
  };
  auto puff = [&](int cx, int cy, float R) {
    cx &= ~1, cy &= ~1;
    for (int y = cy - (int)R - 2; y <= cy + (int)R + 2; y += 2)
      for (int x = cx - (int)R - 2; x <= cx + (int)R + 2; x += 2) {
        float fx = x + 1 - cx, fy = y + 1 - cy, d = sqrtf(fx * fx + fy * fy);
        if (d <= R) put(x, y, d > R - 2.5f ? ink : V2_TRACK, d > R - 2.5f ? 220 : 130);
      }
  };
  float ux = hx - bx, uy = hy - by, ul = sqrtf(ux * ux + uy * uy);
  if (ul > 1) ux /= ul, uy /= ul;
  puff(bx + (int)(ux * (G_ASK_R + 9)), by + (int)(uy * (G_ASK_R + 9)), 5);
  puff(bx + (int)(ux * (G_ASK_R + 19)), by + (int)(uy * (G_ASK_R + 19)), 3);
  const int R = G_ASK_R;
  for (int y = by - R - 2; y <= by + R + 2; y += 2)
    for (int x = bx - R - 2; x <= bx + R + 2; x += 2) {
      float fx = x + 1 - bx, fy = y + 1 - by, d = sqrtf(fx * fx + fy * fy);
      if (d > R) continue;
      if (d > R - 2.5f) { put(x, y, ink, 230); continue; }
      if (d > R - 6.5f) {
        float t = atan2f(fx, -fy) * 57.29578f;
        if (t < 0) t += 360;
        if (val && t >= 360.0f * (100 - val) / 100) put(x, y, fill, 256);
        else put(x, y, V2_TRACK, 150);
        continue;
      }
      if (d > R - 8.5f) { put(x, y, ink, 200); continue; }
      put(x, y, V2_TRACK, 120);
    }
  const char *const *ic = G_GAUGE_ICON[i];
  for (int r = 0; r < 12; r++)
    for (int c = 0; c < 12; c++)
      if (ic[r][c] != '.') {
        uint16_t col = gIconCol(ic[r][c]);
        gfx->fillRect(bx - 12 + c * 2, by - 12 + r * 2, 2, 2, dim ? v2Blend(col, night, 102) : col);
      }
}
static void gAskBubbles(int px, int topY) {
  uint8_t v[4] = { pet.fullness, pet.joy, pet.energy, pet.hygiene };
  bool bars = gGrid == 13;  // (with the bars on the rim: only when it asks; the bars show the rest)
  bool all = !bars && gAskAllUntil && (int32_t)(millis() - gAskAllUntil) < 0;
  bool feeding = !bars && feedMenuUntil && timeLeft(feedMenuUntil), bath = !bars && bathUntil != 0;
  static const int8_t DX[4] = { -74, 74, -98, 98 }, DY[4] = { -2, -2, 50, 50 };  // FOOD, JOY, ENE, HYG
  int hx = px, hy = topY + 34;  // about its head
  for (int i = 0; i < 4; i++) {
    bool up = all || (!pet.sleeping && v[i] < 50) || (i == 0 && feeding) || (!bars && i == 2 && pet.sleeping) || (i == 3 && bath);
    if (!up) continue;
    int by = topY + DY[i];
    if (by < 136) by = 136;  // clear of the mood line
    gAskBubble((px + DX[i]) & ~1, by & ~1, hx, hy, i, v[i], pet.sleeping);
  }
}

// GRID 11 (Fedor: "4 vertical bars right above the backpack area"): in the grass between its feet and the bag, each
// need's picture over a bar that fills from the bottom, on the 2 px grid
static void gUprightBars() {
  uint8_t v[4] = { pet.fullness, pet.joy, pet.energy, pet.hygiene };
  const uint16_t night = C565(0x1e, 0x26, 0x46), ink = C565(0x1b, 0x1b, 0x25);
  uint16_t *fb = (uint16_t *)gfx->getFramebuffer();
  const int STEP = 30, BW = 14, BH = 56, PY = 264, BY = 292;
  int x0 = 233 - (4 * STEP - 4) / 2;
  for (int i = 0; i < 4; i++) {
    int cx = (x0 + i * STEP + 12) & ~1;
    bool dim = pet.sleeping;
    uint16_t fill = v[i] >= 50 ? V2_BAR_OK : v[i] >= 25 ? V2_BAR_WARN : V2_BAR_BAD;
    if (dim) fill = v2Blend(fill, night, 102);
    uint16_t lite = v2Blend(fill, 0xFFFF, 90);
    const char *const *ic = G_GAUGE_ICON[i];
    for (int r = 0; r < 12; r++)
      for (int c = 0; c < 12; c++)
        if (ic[r][c] != '.') {
          uint16_t col = gIconCol(ic[r][c]);
          gfx->fillRect(cx - 12 + c * 2, PY + r * 2, 2, 2, dim ? v2Blend(col, night, 102) : col);
        }
    int x = cx - BW / 2;
    gfx->fillRect(x + 2, BY, BW - 4, 2, ink);  // the frame, its corners cut
    gfx->fillRect(x + 2, BY + BH - 2, BW - 4, 2, ink);
    gfx->fillRect(x, BY + 2, 2, BH - 4, ink);
    gfx->fillRect(x + BW - 2, BY + 2, 2, BH - 4, ink);
    for (int yy = BY + 2; yy < BY + BH - 2; yy++)
      for (int xx = x + 2; xx < x + BW - 2; xx++) fb[yy * 466 + xx] = v2Blend(fb[yy * 466 + xx], V2_TRACK, 170);
    int fh = ((BH - 4) * v[i] / 100) & ~1;
    if (v[i] && fh < 2) fh = 2;
    if (fh) {
      gfx->fillRect(x + 2, BY + BH - 2 - fh, BW - 4, fh, fill);
      gfx->fillRect(x + 2, BY + BH - 2 - fh, 2, fh, lite);  // a lighter edge, as the HP bars' top row
    }
  }
}

// Two each side, inside the rim: FOOD over ENE on the left, JOY over HYG on the right, where the bars were. Centres on
// a circle of 194 round the screen's centre, at 200 and 170 degrees and their mirror images.
// Styles (GRID 2 to 5): 0 an orb that fills from the bottom; 1 a ring that empties clockwise from the top, like a
// kitchen timer (Fedor: the rings "would need to empty in reverse order"); 2 the same ring in five pieces; 3 no
// circle, the picture itself twice as big, emptying from the top.
#define G_GAUGE_R 32
static void gGaugeAt(int i, int &cx, int &cy, int dist = 194) {
  static const int16_t A[4] = { 200, 340, 170, 10 };  // FOOD, JOY, ENE, HYG
  const float D = 0.01745329f;
  cx = ((int)lroundf(233 + dist * cosf(A[i] * D))) & ~1;
  cy = ((int)lroundf(233 + dist * sinf(A[i] * D))) & ~1;
}
static void gGauge(int i, uint8_t val, bool dim, int style) {
  uint16_t *fb = (uint16_t *)gfx->getFramebuffer();
  int cx, cy;
  gGaugeAt(i, cx, cy, style == 1 || style == 2 ? 190 : style == 4 ? 192 : 194);  // (the rings, bigger, a little further in)
  uint16_t fill = val >= 50 ? V2_BAR_OK : val >= 25 ? V2_BAR_WARN : V2_BAR_BAD;
  const uint16_t night = C565(0x1e, 0x26, 0x46), ink = C565(0x1b, 0x1b, 0x25);
  if (dim) fill = v2Blend(fill, night, 102);
  uint16_t lite = v2Blend(fill, 0xFFFF, 90), deep = v2Blend(fill, ink, 60);
  auto put = [&](int x, int y, uint16_t c, int a) {  // one 2 px cell
    if (x < 0 || y < 0 || x > 464 || y > 464) return;
    uint16_t *p = fb + y * 466 + x;
    if (a >= 256) p[0] = p[1] = p[466] = p[467] = c;
    else p[0] = v2Blend(p[0], c, a), p[1] = v2Blend(p[1], c, a), p[466] = v2Blend(p[466], c, a), p[467] = v2Blend(p[467], c, a);
  };
  const char *const *ic = G_GAUGE_ICON[i];
  if (style == 4) {
    // calm: a thin ring (2 px of ink, 4 of colour, 2 of ink), nothing inside it but the picture, plainly doubled on
    // the 4 px grid; the empty part a light see-through dark, emptying clockwise from the top as style 1
    const int R = 34;
    for (int y = cy - R - 2; y <= cy + R + 2; y += 2)
      for (int x = cx - R - 2; x <= cx + R + 2; x += 2) {
        float fx = x + 1 - cx, fy = y + 1 - cy, d = sqrtf(fx * fx + fy * fy);
        if (d > R || d <= R - 8.5f) continue;
        if (d > R - 2.5f || d <= R - 6.5f) { put(x, y, ink, 200); continue; }
        float t = atan2f(fx, -fy) * 57.29578f;
        if (t < 0) t += 360;
        if (val && t >= 360.0f * (100 - val) / 100) put(x, y, fill, 256);
        else put(x, y, V2_TRACK, 110);
      }
    int x0 = SNAP4(cx - 24), y0 = SNAP4(cy - 24);
    for (int r = 0; r < 12; r++)
      for (int c = 0; c < 12; c++)
        if (ic[r][c] != '.') {
          uint16_t col = gIconCol(ic[r][c]);
          gfx->fillRect(x0 + c * 4, y0 + r * 4, 4, 4, dim ? v2Blend(col, night, 102) : col);
        }
    return;
  }
  if (style == 6) {
    // the picture alone at 4 px a pixel, on the world's grid: above the level (whole rows of it) the dark of an
    // empty one; the outline amber, then red, as it runs low
    int r0 = 12, r1 = -1;
    for (int r = 0; r < 12; r++)
      for (int c = 0; c < 12; c++)
        if (ic[r][c] != '.') r0 = r < r0 ? r : r0, r1 = r > r1 ? r : r1;
    int inside = r1 - r0 - 1, level = r1 - (inside * val + 50) / 100;  // rows above level: empty
    uint16_t line = val >= 50 ? ink : val >= 25 ? V2_BAR_WARN : V2_BAR_BAD;
    int x0 = SNAP4(cx - 24), y0 = SNAP4(cy - 24);
    for (int r = 0; r < 12; r++)
      for (int c = 0; c < 12; c++) {
        char k = ic[r][c];
        if (k == '.') continue;
        uint16_t col = k == 'k' ? line : r < level ? v2Blend(gIconCol(k), C565(0x2a, 0x2e, 0x40), 185) : gIconCol(k);
        if (dim) col = v2Blend(col, night, 102);
        gfx->fillRect(x0 + c * 4, y0 + r * 4, 4, 4, col);
      }
    return;
  }
  if (style == 3) {
    // the picture Scale2x'd to 24 x 24 cells (48 px); above the level its inside is the dark of an empty one. The
    // outline goes amber, then red, as it runs low.
    int r0 = 12, r1 = -1;
    for (int r = 0; r < 12; r++)
      for (int c = 0; c < 12; c++)
        if (ic[r][c] != '.') r0 = r < r0 ? r : r0, r1 = r > r1 ? r : r1;
    int top = 2 * r0 + 1, bot = 2 * r1 + 1;  // the inside's rows, in output cells (the outline's row left out)
    int level = bot + 1 - ((bot + 1 - top) * val + 50) / 100;
    uint16_t line = val >= 50 ? ink : val >= 25 ? V2_BAR_WARN : V2_BAR_BAD;
    int x0 = cx - 24, y0 = cy - 24;
    gScale2x(12, 12, [&](int c, int r) -> int32_t { return c < 0 || r < 0 || c >= 12 || r >= 12 || ic[r][c] == '.' ? -1 : (int32_t)(uint8_t)ic[r][c]; },
             [&](int oy, const int32_t *o, int n) {
               for (int c = 0; c < n; c++) {
                 if (o[c] < 0) continue;
                 char k = (char)o[c];
                 uint16_t col = k == 'k' ? line : oy < level ? v2Blend(gIconCol(k), C565(0x2a, 0x2e, 0x40), 185) : gIconCol(k);
                 if (dim) col = v2Blend(col, night, 102);
                 put(x0 + c * 2, y0 + oy * 2, col, 256);
               }
             });
    return;
  }
  const int R = style ? G_GAUGE_R + 4 : G_GAUGE_R;  // (style 3 has returned above)  // the rings: bigger, round a picture twice the size
  int inner = R - 2, level = (cy + inner - (2 * inner * val + 50) / 100) & ~1;  // the orb's liquid: its top row
  int lit = (val + 19) / 20;                                                     // the pieces still lit (style 2)
  for (int y = cy - R - 2; y <= cy + R + 2; y += 2)
    for (int x = cx - R - 2; x <= cx + R + 2; x += 2) {
      float fx = x + 1 - cx, fy = y + 1 - cy, d = sqrtf(fx * fx + fy * fy);
      if (d > R) continue;
      if (d > R - 2.5f) { put(x, y, ink, 256); continue; }  // the outline
      if (style == 0) {
        if (val && y >= level) {
          bool edge = fx > inner - 6;  // the far side a shade deeper: it's round
          put(x, y, y < level + 2 ? lite : edge ? deep : fill, 256);
        } else {
          put(x, y, V2_TRACK, 175);
        }
        float hx = fx + 11, hy = fy + 11;  // the glass's shine, top left
        if (hx * hx + hy * hy < 18 && fx < 0) put(x, y, 0xFFFF, 150);
        continue;
      }
      // the ring: a band 6 px wide round a see-through dark disc for the picture
      if (d > R - 8.5f) {
        float t = atan2f(fx, -fy) * 57.29578f;  // 0 at the top, clockwise
        if (t < 0) t += 360;
        bool on;
        if (style == 1) {
          on = val && t >= 360.0f * (100 - val) / 100;  // the empty part grows clockwise from the top
        } else {
          int k = (int)(t / 72);
          float u = t - 72 * k;
          if (u < 6 || u > 66) { put(x, y, ink, 256); continue; }  // the gaps between the pieces
          on = k >= 5 - lit;  // the first piece clockwise from the top goes out first
        }
        if (on) put(x, y, d > R - 5 ? fill : lite, 256);
        else put(x, y, V2_TRACK, 160);
      } else if (d > R - 10.5f) {
        put(x, y, ink, 256);
      } else {
        put(x, y, V2_TRACK, 120);
      }
    }
  if (style) {  // its picture Scale2x'd, 24 x 24 cells, in the middle
    gDrawMap2x(ic, 12, 12, cx - 24, cy - 24, [&](char k) { return dim ? v2Blend(gIconCol(k), night, 102) : gIconCol(k); });
    return;
  }
  // its picture, 12 x 12 cells, in the middle
  for (int r = 0; r < 12; r++)
    for (int c = 0; c < 12; c++)
      if (ic[r][c] != '.') {
        uint16_t col = gIconCol(ic[r][c]);
        gfx->fillRect(cx - 12 + c * 2, cy - 12 + r * 2, 2, 2, dim ? v2Blend(col, night, 102) : col);
      }
}
