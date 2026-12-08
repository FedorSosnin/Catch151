// The pixel grid, sharp (GRID 6 and up; grid_v2.h): the rounded boxes and the discs that make the menus, panels and
// buttons are drawn in 2 px cells, the grid of the text over the world, so no edge or corner steps a single pixel.
// Every gfx->fillRoundRect, drawRoundRect, fillCircle and drawCircle goes through these; with the grid off they are
// those calls, unchanged. Included right after gGrid (Catch151.ino).
#pragma once
static inline bool gSnap2() { return gGrid >= 6; }

// a box's rows in cells, each a run: inset(j) cells in from either side
static void gRRRows(int x, int y, int w, int h, int r, uint16_t c, int ring) {
  int x0 = x & ~1, y0 = y & ~1, x1 = (x + w + 1) & ~1, y1 = (y + h + 1) & ~1;  // (x1, y1 just outside it)
  int cw = (x1 - x0) / 2, ch = (y1 - y0) / 2;
  if (cw <= 0 || ch <= 0) return;
  auto inset = [](int j, int n, int m, float rc) {  // row j of n, the box m cells wide, its corners rc cells round
    if (rc > m / 2.0f) rc = m / 2.0f;
    if (rc > n / 2.0f) rc = n / 2.0f;
    float dy = j < rc ? rc - (j + 0.5f) : j >= n - rc ? (j + 0.5f) - (n - rc) : 0;
    if (dy <= 0) return 0;
    float s = rc * rc - dy * dy;
    int k = (int)ceilf(rc - 0.5f - (s > 0 ? sqrtf(s) : 0) - 0.001f);
    return k < 0 ? 0 : k;
  };
  float rc = r / 2.0f;
  for (int j = 0; j < ch; j++) {
    int a = inset(j, ch, cw, rc);
    int yy = y0 + j * 2;
    if (!ring || j < ring || j >= ch - ring) {
      gfx->fillRect(x0 + a * 2, yy, (cw - 2 * a) * 2, 2, c);
      continue;
    }
    int b = ring + inset(j - ring, ch - 2 * ring, cw - 2 * ring, rc - ring);  // the inside's edge
    gfx->fillRect(x0 + a * 2, yy, (b - a) * 2, 2, c);
    gfx->fillRect(x0 + (cw - b) * 2, yy, (b - a) * 2, 2, c);
  }
}
static void gFillRR(int x, int y, int w, int h, int r, uint16_t c) {
  if (!gSnap2()) return gfx->fillRoundRect(x, y, w, h, r, c);
  gRRRows(x, y, w, h, r, c, 0);
}
static void gDrawRR(int x, int y, int w, int h, int r, uint16_t c) {
  if (!gSnap2()) return gfx->drawRoundRect(x, y, w, h, r, c);
  gRRRows(x, y, w, h, r, c, 1);  // (a line one cell wide)
}
// a disc: the cells whose middles lie within r (and a half) of its centre; ring: only those past r - 2
static void gDiscCells(int cx, int cy, int r, uint16_t c, bool ring) {
  float ro = (r + 0.5f) * (r + 0.5f), ri = ring ? (r - 1.5f) * (r - 1.5f) : -1;
  for (int y = (cy - r - 1) & ~1; y <= cy + r + 1; y += 2) {
    int run = -1;
    for (int x = (cx - r - 1) & ~1; x <= cx + r + 3; x += 2) {
      float fx = x + 1 - cx, fy = y + 1 - cy, d = fx * fx + fy * fy;
      bool in = d <= ro && d > ri;
      if (in && run < 0) run = x;
      if (!in && run >= 0) gfx->fillRect(run, y, x - run, 2, c), run = -1;
    }
    if (run >= 0) gfx->fillRect(run, y, ((cx + r + 3) & ~1) + 2 - run, 2, c);
  }
}
static void gFillCircle(int cx, int cy, int r, uint16_t c) {
  if (!gSnap2()) return gfx->fillCircle(cx, cy, r, c);
  gDiscCells(cx, cy, r, c, false);
}
static void gDrawCircle(int cx, int cy, int r, uint16_t c) {
  if (!gSnap2()) return gfx->drawCircle(cx, cy, r, c);
  gDiscCells(cx, cy, r, c, true);
}
