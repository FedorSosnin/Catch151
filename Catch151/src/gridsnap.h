// The pixel grid (grid_v2.h): the rounded boxes and the discs that make the menus, panels and buttons are drawn in 2 px
// cells, the grid of the text over the world, so no edge or corner steps a single pixel. Every fillRoundRect,
// drawRoundRect, fillCircle and drawCircle goes through these (Catch151.ino includes this right after gfx).
#pragma once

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
  gRRRows(x, y, w, h, r, c, 0);
}
static void gDrawRR(int x, int y, int w, int h, int r, uint16_t c) {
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
  gDiscCells(cx, cy, r, c, false);
}
static void gDrawCircle(int cx, int cy, int r, uint16_t c) {
  gDiscCells(cx, cy, r, c, true);
}

// Plain rectangles, lines and triangles, the same way: each covers the whole 2 px cells it touches. (Not in the canvas's
// top left corner, 80 x 44, outside the round screen: the cartridges' label pictures are painted there at 1 px and kept,
// menus_v2.h v2LblKeep.)
static inline bool gHidden(int x, int y, int w, int h) { return x >= 0 && y >= 0 && x + w <= 80 && y + h <= 44; }
static void gRect(int x, int y, int w, int h, uint16_t c) {
  if (w <= 0 || h <= 0) return;
  if (gHidden(x, y, w, h)) return gfx->fillRect(x, y, w, h, c);
  int x0 = x & ~1, y0 = y & ~1, x1 = (x + w + 1) & ~1, y1 = (y + h + 1) & ~1;
  gfx->fillRect(x0, y0, x1 - x0, y1 - y0, c);
}
// a line a cell thick: the cells along it, stepped as the line goes (Bresenham over the cells)
static void gLine(int xa, int ya, int xb, int yb, uint16_t c) {
  if (gHidden(xa < xb ? xa : xb, ya < yb ? ya : yb, abs(xb - xa) + 1, abs(yb - ya) + 1)) return gfx->drawLine(xa, ya, xb, yb, c);
  int x = xa >> 1, y = ya >> 1, x1 = xb >> 1, y1 = yb >> 1;
  int dx = abs(x1 - x), sx = x < x1 ? 1 : -1, dy = -abs(y1 - y), sy = y < y1 ? 1 : -1, e = dx + dy;
  for (;;) {
    gfx->fillRect(x * 2, y * 2, 2, 2, c);
    if (x == x1 && y == y1) break;
    int e2 = 2 * e;
    if (e2 >= dy) e += dy, x += sx;
    if (e2 <= dx) e += dx, y += sy;
  }
}
// a filled triangle: the cells whose middles are inside it
static void gTri(int x0, int y0, int x1, int y1, int x2, int y2, uint16_t c) {
  int lx = x0 < x1 ? (x0 < x2 ? x0 : x2) : (x1 < x2 ? x1 : x2), hx = x0 > x1 ? (x0 > x2 ? x0 : x2) : (x1 > x2 ? x1 : x2);
  int ly = y0 < y1 ? (y0 < y2 ? y0 : y2) : (y1 < y2 ? y1 : y2), hy = y0 > y1 ? (y0 > y2 ? y0 : y2) : (y1 > y2 ? y1 : y2);
  if (gHidden(lx, ly, hx - lx + 1, hy - ly + 1)) return gfx->fillTriangle(x0, y0, x1, y1, x2, y2, c);
  auto side = [](float ax, float ay, float bx, float by, float px, float py) { return (bx - ax) * (py - ay) - (by - ay) * (px - ax); };
  for (int y = ly & ~1; y <= hy; y += 2) {
    int run = -1;
    for (int x = lx & ~1; x <= hx + 2; x += 2) {
      float px = x + 1, py = y + 1, d0 = side(x0, y0, x1, y1, px, py), d1 = side(x1, y1, x2, y2, px, py), d2 = side(x2, y2, x0, y0, px, py);
      bool in = x <= hx && ((d0 >= 0 && d1 >= 0 && d2 >= 0) || (d0 <= 0 && d1 <= 0 && d2 <= 0));
      if (in && run < 0) run = x;
      if (!in && run >= 0) gfx->fillRect(run, y, x - run, 2, c), run = -1;
    }
  }
}

// A picture kept at 1 px (a cartridge's label, the leaderboard's, Pic Snap's print) shown on the 2 px grid: every other
// pixel each way, each a cell, its top left at (x, y) (made even). The same size on the screen, half the detail.
static void gBitmapCells(int x, int y, const uint16_t *src, int stride, int w, int h) {
  x &= ~1, y &= ~1;
  for (int j = 0; j + 1 < h + 1; j += 2)
    for (int i = 0; i + 1 < w + 1; i += 2) gfx->fillRect(x + i, y + j, 2, 2, src[j * stride + i]);
}
// the frame from row y0 to y1 made of 2 px cells, each the colour of its top left pixel (as Pic Snap's photo takes it)
static void gCellify(int y0, int y1) {
  uint16_t *fb = (uint16_t *)gfx->getFramebuffer();
  if (!fb) return;
  for (int y = y0 & ~1; y + 1 < y1 && y + 1 < 466; y += 2) {
    uint16_t *a = fb + y * 466, *b = a + 466;
    for (int x = 0; x + 1 < 466; x += 2) {
      const uint16_t v = a[x];
      a[x + 1] = v, b[x] = v, b[x + 1] = v;
    }
  }
}
