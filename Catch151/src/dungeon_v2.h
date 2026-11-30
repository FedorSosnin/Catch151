// V2: Dungeon Crawler's finds, drawn (Fedor, 2026-11-30: "give effects to different berries ... collect them and
// click to use them ... a repel that keeps pokemon from following you"; "when something is picked up, it should
// maybe say in small text the effect of it"). scene_v2.h includes this at its end; the rules are dungeon.h's.
//
// On the floor each find is its icon at 3x: the food menu's berries (Oran blue, Razz red, Pinap green) and candy, and
// the backpack's Repel can. Walked over, it goes in the bag, and a panel under the floor's says what it is and, in a
// softer colour under that, what it does. The bag is the backpack's bag, down on the right (where no walking tap
// goes: those go straight out from your Pokemon), with how many on its corner. A tap on it or on your Pokemon (or the
// Knomi's button, Space on a computer) opens it: a dark panel under your Pokemon, as the floor's panel at the top,
// with its DN_BAG slots; a tap on one uses it, anywhere else closes it. What's running shows under the floor's panel:
// the Repel's steps left, the Razz Berry's strong hits left, the Candy's speed (">>"); a Pinap Berry's way is a gold
// arrow, over the stairs once they're in sight.

// one find, its middle at (cx, cy), in cells of s px
static void v2DnFind(uint8_t kind, int cx, int cy, int s) {
  static const char *const *const BERRY[3] = { SPR_BERRY_ORAN, SPR_HOME_FOOD, SPR_BERRY_PINAP };  // DN_ORAN, DN_RAZZ, DN_PINAP
  if (kind <= DN_PINAP || kind == DN_CANDY) {
    drawMap(kind == DN_CANDY ? SPR_CANDY : BERRY[kind], HOME_ICON_N, cx - s * HOME_ICON_N / 2, cy - s * HOME_ICON_N / 2, s, false);
  } else {
    v2RepelIcon(cx - 15 * s / 2, cy - 8 * s, s);  // the Repel (the can sits left of its square's middle: repel_v2.h)
  }
}

// a find's name, as the food menu and the backpack say it
static const char *v2DnName(uint8_t kind, char *buf, int n) {
  switch (kind) {
    case DN_ORAN: return T(S_BERRY_BLUE);
    case DN_RAZZ: return T(S_BERRY_RED);
    case DN_PINAP: return T(S_BERRY_GREEN);
    case DN_CANDY: return T(S_CANDY);
    default: return v2Caps(T(S_REPEL), buf, n);
  }
}

// a find's colour, for the rings it sends out as it's used
static uint16_t v2DnColor(uint8_t kind) {
  static const uint16_t C[DN_KINDS] = { C565(0x5a, 0xa8, 0xe8), C565(0xe8, 0x50, 0x5a), C565(0x7c, 0xc8, 0x5a),
                                        C565(0xa8, 0x88, 0xe0), C565(0xf0, 0x8a, 0xa4) };
  return C[kind < DN_KINDS ? kind : DN_REPEL];
}

// ----- the bag, closed: the backpack's bag at 3x down on the right, how many on its corner -----
#define V2_DN_BAG_BTN_X (CX + 124)  // its middle
#define V2_DN_BAG_BTN_Y (CY + 124)
static bool v2DnOnBagBtn(int x, int y) {
  int dx = x - V2_DN_BAG_BTN_X, dy = y - V2_DN_BAG_BTN_Y;
  return dx * dx + dy * dy < 44 * 44;
}
static void v2DnBagBtn(uint8_t n) {
  V2_HOVER(V2_DN_BAG_BTN_X - 30, V2_DN_BAG_BTN_Y - 30, 60, 60);
  drawMap(SPR_HOME_BAG, HOME_ICON_N, V2_DN_BAG_BTN_X - 27, V2_DN_BAG_BTN_Y - 27, 3, false);
  if (n) drawCountBadge(V2_DN_BAG_BTN_X + 24, V2_DN_BAG_BTN_Y - 22, n);
}

// ----- the bag, open: under your Pokemon, as the floor's panel (v2DnHud) -----
#define V2_DN_BAG_X 89  // the panel
#define V2_DN_BAG_Y 282
#define V2_DN_BAG_W 288
#define V2_DN_BAG_H 92
#define V2_DN_SLOT_W 80
#define V2_DN_SLOT_H 72
#define V2_DN_SLOT_GAP 12
static int v2DnSlotX(int i) { return V2_DN_BAG_X + (V2_DN_BAG_W - DN_BAG * V2_DN_SLOT_W - (DN_BAG - 1) * V2_DN_SLOT_GAP) / 2 + i * (V2_DN_SLOT_W + V2_DN_SLOT_GAP); }
static int v2DnSlotY() { return V2_DN_BAG_Y + (V2_DN_BAG_H - V2_DN_SLOT_H) / 2; }
// the slot a tap is on (a little around each counts), -1 none; -2 the panel but no slot
static int v2DnSlotAt(int x, int y) {
  for (int i = 0; i < DN_BAG; i++) {
    int sx = v2DnSlotX(i), sy = v2DnSlotY();
    if (x >= sx - V2_DN_SLOT_GAP / 2 && x < sx + V2_DN_SLOT_W + V2_DN_SLOT_GAP / 2 && y >= sy - 10 && y < sy + V2_DN_SLOT_H + 10) return i;
  }
  if (x >= V2_DN_BAG_X && x < V2_DN_BAG_X + V2_DN_BAG_W && y >= V2_DN_BAG_Y && y < V2_DN_BAG_Y + V2_DN_BAG_H) return -2;
  return -1;
}
static void v2DnBag(const uint8_t *bag, uint8_t n, int sel) {
  const int x = V2_DN_BAG_X, y = V2_DN_BAG_Y, w = V2_DN_BAG_W, h = V2_DN_BAG_H;
  gfx->fillRoundRect(x, y, w, h, 10, C565(0x0d, 0x0b, 0x20));
  gfx->fillRoundRect(x + 3, y + 3, w - 6, h - 6, 8, C565(0x1e, 0x20, 0x34));
  gfx->drawRoundRect(x + 6, y + 6, w - 12, h - 12, 5, C565(0x5a, 0x5f, 0x7c));
  for (int i = 0; i < DN_BAG; i++) {
    int sx = v2DnSlotX(i), sy = v2DnSlotY();
    if (i < n) {
      V2_HOVER(sx, sy, V2_DN_SLOT_W, V2_DN_SLOT_H);  // under the mouse: lifted (hover_v2.h)
      gfx->fillRoundRect(sx, sy, V2_DN_SLOT_W, V2_DN_SLOT_H, 8, C565(0x34, 0x38, 0x56));
      gfx->fillRect(sx + 6, sy + 3, V2_DN_SLOT_W - 12, 3, C565(0x4a, 0x50, 0x74));  // lit along its top
      v2DnFind(bag[i], sx + V2_DN_SLOT_W / 2, sy + V2_DN_SLOT_H / 2, 3);
    } else {
      gfx->drawRoundRect(sx, sy, V2_DN_SLOT_W, V2_DN_SLOT_H, 8, C565(0x3a, 0x3f, 0x5c));
      gfx->drawRoundRect(sx + 1, sy + 1, V2_DN_SLOT_W - 2, V2_DN_SLOT_H - 2, 7, C565(0x3a, 0x3f, 0x5c));
    }
    if (i == sel) {  // picked with the keys
      gfx->drawRoundRect(sx - 3, sy - 3, V2_DN_SLOT_W + 6, V2_DN_SLOT_H + 6, 10, C565(0xf0, 0xc0, 0x4a));
      gfx->drawRoundRect(sx - 2, sy - 2, V2_DN_SLOT_W + 4, V2_DN_SLOT_H + 4, 9, C565(0xf0, 0xc0, 0x4a));
    }
  }
}

// ----- what's running: small dark pills under the floor's panel, each an icon and how much is left -----
static void v2DnEffects(uint8_t repel, uint8_t power, bool fast) {
  int n = (repel ? 1 : 0) + (power ? 1 : 0) + (fast ? 1 : 0);
  if (!n) return;
  const int W = 86, H = 40, GAP = 10;
  int x = CX - (n * W + (n - 1) * GAP) / 2, y = 80;
  for (int k = 0; k < 3; k++) {
    uint8_t v = k == 0 ? repel : k == 1 ? power : fast;
    if (!v) continue;
    gfx->fillRoundRect(x, y, W, H, 9, C565(0x0d, 0x0b, 0x20));
    gfx->fillRoundRect(x + 3, y + 3, W - 6, H - 6, 7, C565(0x1e, 0x20, 0x34));
    v2DnFind(k == 0 ? DN_REPEL : k == 1 ? DN_RAZZ : DN_CANDY, x + 24, y + H / 2, 2);
    char b[8];
    if (k == 2) strlcpy(b, ">>", sizeof(b));
    else snprintf(b, sizeof(b), k == 0 ? "%u" : "x%u", v);
    setSize(2);
    gfx->setTextColor(k == 0 ? C565(0xc8, 0xb0, 0xf0) : k == 1 ? C565(0xff, 0x9a, 0x8a) : C565(0xff, 0xb8, 0xc8));
    setCur(x + 46, y + 12);
    printT(b);
    x += W + GAP;
  }
}

// ----- a Pinap Berry's way: a gold arrow, pointing at the stairs from the ring round your Pokemon, or over them,
// pointing down, once they're in sight -----
static void v2DnArrow(float ax, float ay, float ux, float uy) {  // its head's back middle, the way it points
  float px = -uy, py = ux;
  auto P = [&](float a, float b, int &x, int &y) { x = (int)lroundf(ax + ux * a + px * b); y = (int)lroundf(ay + uy * a + py * b); };
  auto tri = [&](float a0, float b0, float a1, float b1, float a2, float b2, uint16_t c) {
    int x0, y0, x1, y1, x2, y2;
    P(a0, b0, x0, y0);
    P(a1, b1, x1, y1);
    P(a2, b2, x2, y2);
    gfx->fillTriangle(x0, y0, x1, y1, x2, y2, c);
  };
  auto arrow = [&](float g, uint16_t c) {  // the head and the shaft behind it, g px fatter all round
    tri(22 + g * 1.6f, 0, -g, 19 + g, -g, -19 - g, c);
    tri(1, 7 + g, 1, -7 - g, -24 - g, 7 + g, c);
    tri(1, -7 - g, -24 - g, -7 - g, -24 - g, 7 + g, c);
  };
  arrow(4, C565(0x1b, 0x1b, 0x25));  // the dark rim
  arrow(0, C565(0xf0, 0xc0, 0x4a));
  tri(18, 0, 3, 5, 3, -5, C565(0xff, 0xe7, 0x9f));  // lit down its middle
}
static void v2DnWay(int sx, int sy) {  // the stairs' middle on the screen
  float dx = sx - CX, dy = sy - CY, d = sqrtf(dx * dx + dy * dy);
  float bob = fabsf(sinf(millis() * 0.006f)) * 8;
  if (d < 170) {
    v2DnArrow(sx, sy - 60 - bob, 0, 1);
    return;
  }
  float ux = dx / d, uy = dy / d, r = 96 + bob;  // (close round your Pokemon: clear of the bag)
  v2DnArrow(CX + ux * r, CY + uy * r, ux, uy);
}

// ----- the rings a find sends out from your Pokemon as it's used -----
static void v2DnUseRings(uint8_t kind, uint32_t e) {
  const uint32_t MS = 450;
  if (e >= MS) return;
  float k = e / (float)MS;
  uint16_t c = v2DnColor(kind);
  for (int i = 0; i < 3; i++) {
    float t = k - i * 0.15f;
    if (t <= 0) continue;
    int r = 30 + (int)(t * 90);
    gfx->drawCircle(CX, CY, r, c);
    gfx->drawCircle(CX, CY, r + 1, c);
  }
}

// ----- one just picked up, for V2_DN_GOT_MS: under the floor's panel, its icon, "Got ...!" and, in a softer
// colour under it, what it does (over the pills of what's running, while it's up) -----
#define V2_DN_GOT_MS 2600
static void v2DnGot(uint8_t kind, uint32_t e) {
  if (e >= V2_DN_GOT_MS || kind >= DN_KINDS) return;
  static const StrId DOES[DN_KINDS] = { S_DN_DO_ORAN, S_DN_DO_RAZZ, S_DN_DO_PINAP, S_DN_DO_REPEL, S_DN_DO_CANDY };
  char nm[32], l1[48];
  snprintf(l1, sizeof(l1), T(S_DN_GOT_FMT), v2DnName(kind, nm, sizeof(nm)));
  const char *l2 = T(DOES[kind]);
  setSize(2);
  int w1 = textW(l1, 2), w2 = textW(l2, 2), tw = w1 > w2 ? w1 : w2;
  int w = 14 + 40 + 10 + tw + 16, h = 60;
  int x = CX - w / 2, y = 82;
  if (e < 120) y -= (int)((120 - e) / 6);  // dropping in under the floor's panel
  gfx->fillRoundRect(x, y, w, h, 10, C565(0x0d, 0x0b, 0x20));
  gfx->fillRoundRect(x + 3, y + 3, w - 6, h - 6, 8, C565(0x1e, 0x20, 0x34));
  gfx->drawRoundRect(x + 6, y + 6, w - 12, h - 12, 5, C565(0x5a, 0x5f, 0x7c));
  v2DnFind(kind, x + 14 + 20, y + h / 2, 2);
  int tx = x + 14 + 40 + 10;
  gfx->setTextColor(UI_WHITE);
  setCur(tx, y + 10);
  printT(l1);
  gfx->setTextColor(C565(0xa8, 0xb4, 0xd8));
  setCur(tx, y + 33);
  printT(l2);
}
