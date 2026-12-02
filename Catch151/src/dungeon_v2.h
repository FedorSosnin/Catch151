// V2: Dungeon Crawler's finds, drawn (Fedor, 2026-11-30: "give effects to different berries ... collect them and
// click to use them ... a repel that keeps pokemon from following you"; "when something is picked up, it should
// maybe say in small text the effect of it"). scene_v2.h includes this at its end; the rules are dungeon.h's.
//
// On the floor each find is its icon at 3x: the food menu's berries (Oran blue, Razz red, Pinap green) and candy, and
// the backpack's Repel can. Walked over, it goes in the bag, and a panel under the floor's says what it is and, in a
// softer colour under that, what it does. A tap on your Pokemon (or the Knomi's button, Space on a computer) opens
// the bag: a dark panel under your Pokemon, as the floor's panel at the top, with its DN_BAG slots; a tap on one
// uses it, anywhere else closes it. A Pinap Berry's way is a gold arrow, over the stairs once they're in sight.
// Fedor, 2026-12-01: "too much HUD in this game" ... "I like the idea of the backpack just being a tap on your
// pokemon and no buttons. But the HP bar needs to go back". So besides the floor's panel (the floor and your HP)
// nothing sits on the screen: what's yours is drawn on you (v2DnOnYou(): how many in the bag on your shoulder, a
// Razz Berry's strong hits as red pips over your head, a Candy's speed as lines behind you; a Repel's steps a ring on
// the floor under you, v2DnUnder()), and a hit is its damage rising off whoever took it.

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

// ----- what's yours, on you: px, py your tile's middle on the screen -----
// a find's line or a hit's number: white (or col) with a dark outline, so it reads on the floor and on the dark
static void v2DnOutlined(const char *t, int x, int y, uint16_t col) {
  setSize(2);
  gfx->setTextColor(C565(0x1b, 0x1b, 0x25));
  for (int k = 0; k < 4; k++) {
    setCur(x + (k == 0 ? -2 : k == 1 ? 2 : 0), y + (k == 2 ? -2 : k == 3 ? 2 : 0));
    printT(t);
  }
  gfx->setTextColor(col);
  setCur(x, y);
  printT(t);
}
// under you, before you're drawn: a Repel's steps, a ring of dots on the floor that empties as they run out
static void v2DnUnder(int px, int py, uint8_t repel) {
  if (!repel) return;
  float frac = repel / (float)DN_REPEL_STEPS;
  if (frac > 1) frac = 1;
  const int n = 36, on = (int)(n * frac + 0.5f);
  for (int i = 0; i < n; i++) {
    const float a = -1.5708f + i * 6.2832f / n;
    gfx->fillRect(px + (int)(cosf(a) * 30) - 2, py + 18 + (int)(sinf(a) * 9) - 2, 4, 4,
                  i < on ? C565(0xc0, 0xa0, 0xff) : C565(0x4a, 0x42, 0x5c));
  }
}
// over you, after you're drawn: a Candy's speed lines behind you (faceX: the way you face), a Razz Berry's strong hits
// as red pips over your head, and how many are in the bag on your shoulder (a tap on you opens it)
static void v2DnOnYou(int px, int py, int faceX, uint8_t power, bool fast, uint8_t bagN) {
  if (fast) {
    const int x = faceX > 0 ? px - 52 : px + 34;
    for (int k = 0; k < 3; k++) gfx->fillRect(x, py - 12 + k * 12, 18, 4, C565(0xff, 0xb8, 0xc8));
  }
  for (int i = 0; i < power; i++) gfx->fillCircle(px - (power - 1) * 7 + i * 14, py - 46, 4, C565(0xe8, 0x50, 0x5a));
  if (bagN) drawCountBadge(px + 28, py - 30, bagN);
}
// a hit's damage, e ms after it, rising beside whoever took it (tx, ty its tile's middle): a rival's to its right in
// white, yours to your left in red (clear of the bag's count)
static void v2DnHitNumber(uint16_t dmg, bool mine, int tx, int ty, uint32_t e) {
  char b[8];
  snprintf(b, sizeof(b), "-%u", dmg);
  const int x = mine ? tx + 26 : tx - 26 - textW(b, 2);
  v2DnOutlined(b, x, ty - 14 - (int)(e / 30), mine ? UI_WHITE : C565(0xff, 0x8a, 0x7a));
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
// colour under it, what it does -----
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
