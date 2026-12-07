#pragma once
// The pixel grid (branch pixel-grid; a mockup for now). Every piece of art on one grid: cells of 4 canvas px, which
// are 2 Knomi px and 4 XL px, so nothing is drawn with bigger or smaller pixels than anything else (Fedor: "smaller
// things look sharper, larger things look pixelated. Nothing matches"). A thing's size comes from how many cells it
// has, never from drawing its cells bigger. "GRID 1" on the console turns it on, "GRID 0" back to the released look.
// Included at the top of scene_v2.h: gfx and the layout are known by then.

extern bool gGrid;  // (Catch151.ino: the console sets it)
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
static void gBand(uint16_t col, int ra, int ta) {
  uint16_t *fb = (uint16_t *)gfx->getFramebuffer();
  const float rm = (V2_BAND_RIN + V2_BAND_ROUT) / 2.0f, h = (V2_BAND_ROUT - V2_BAND_RIN) / 2.0f;
  for (int y = 200; y < 466; y += 4)
    for (int x = 0; x < 466; x += 4) {
      float fx = x + 2 - 233.0f, fy = y + 2 - 233.0f;
      float d = gArcDist(fx, fy, rm, V2_BAND_A0, V2_BAND_A1);
      if (d > h + 4) continue;
      gCell(fb, x, y, col, d > h ? ra : ra + ta);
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
