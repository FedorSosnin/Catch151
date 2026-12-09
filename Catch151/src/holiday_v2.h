#pragma once
// V2: the holidays (Fedor, 2026-12-03: "every single Pokemon on the home screen would have a Christmas hat, and there
// would be snowflakes slowly falling down", and a Christmas-style song for the home, music_v2.h). From 1 December to
// 6 January by the game's own clock (local time): before the clock is known, and the rest of the year, nothing changes.
// HOLIDAY 1 / 0 / AUTO on the console shows it, hides it, or goes back to the date.
//
// The hat: pixel art at the sprite's own scale, one of three sizes by how wide the Pokemon's head is. Where it goes is
// worked out from the sprite itself, so every one of the 151 gets one without a table: on an action's first frame,
// the highest row a head's width wide through the body's middle column (ears, horns, antennae and wings are narrower,
// or off to the side, and are passed over); then on each frame after, wherever that part of the first frame has moved
// to (the head turns, bobs, hops), so the hat stays on as it moves. Each frame's place is worked out once and kept.
// Drawn over the Pokemon in drawPmdActM() while v2HatOn is set: the home's Pokemon (yours, the buddies, the visitor).

static int8_t v2HolidayForce = -1;  // the console's HOLIDAY: -1 by the date, 0 off, 1 on, 2 on without the snow
static bool v2HatOn = false;        // drawPmdActM() puts the hat on (set round the home's Pokemon)
static void v2HolidaySet(int v) { v2HolidayForce = (int8_t)(v < 0 ? -1 : v > 2 ? 1 : v); }  // (2: no snow, testing)

// is it the holidays: December, or the first six days of January, by the game's clock
extern bool holidaysOn;  // the Holidays switch (Settings, the apps' menu, the web page's button): off, never
static bool v2Holiday() {
  if (v2HolidayForce >= 0) return v2HolidayForce > 0;
  if (!holidaysOn) return false;
  uint32_t e = v2ClockEpoch();
  if (!e) e = pet.lastSeenEpoch;
  if (e < CLOCK_SANE_UTC) return false;  // no real time yet
  // the date from the days since 1970 (Howard Hinnant's days_from_civil, backwards)
  int32_t z = (int32_t)(e / 86400) + 719468;
  int32_t era = z / 146097;
  uint32_t doe = (uint32_t)(z - era * 146097);
  uint32_t yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
  uint32_t doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
  uint32_t mp = (5 * doy + 2) / 153;
  uint32_t d = doy - (153 * mp + 2) / 5 + 1, m = mp < 10 ? mp + 3 : mp - 9;
  return m == 12 || (m == 1 && d <= 6);
}

// ----- the hat -----
// Four sizes, each a red cap leaning over to the right, its tip flopped down to a white bobble, a white fur brim; the
// game's dark outline round it, as the Pokemon have. The brim is the second row from the bottom's run: its middle goes
// over the middle of the head, its bottom two rows down into the head, so it sits on and not over it. The size is the
// biggest whose brim is narrower than the head and no wider than about half the Pokemon (Fedor: "Some hats look like
// they are too big for their pokemon"): a brim of 8, 10, 13 or 16 of its pixels
static const char *const V2_HAT_X[6] = {
  "...OOO...",
  "..OLRrOO.",
  "..ORRrOWO",
  ".OWWWWWOO",
  "OWwWWwWO.",
  ".OOOOOO..",
};
static const char *const V2_HAT_S[10] = {
  ".....OOO...",
  "....OLRRO..",
  "...OLRRRRO.",
  "...ORRRrROO",
  "..OLRRRrOWWO",
  "..ORRRRrOWwO",
  ".OWWWWWWOOO.",
  "OWWwWWWwWO..",
  "OwwwwwwwwO..",
  ".OOOOOOOO...",
};
static const char *const V2_HAT_M[12] = {
  "......OOOO....",
  ".....OLRRROO..",
  "....OLRRRRRRO.",
  "....ORRRRRrRRO",
  "...OLRRRRROOrO",
  "...ORRRRRrOOWWO",
  "..OLRRRRRrOWWWwO",
  "..ORRRRRRrOWwwwO",
  ".OWWWWWWWWWOOOO.",
  "OWWWwWWWWwWWO...",
  "OwwwwwwwwwwwO...",
  ".OOOOOOOOOOO....",
};
static const char *const V2_HAT_L[15] = {
  "........OOOOO.....",
  ".......OLRRRROO...",
  "......OLRRRRRRRO..",
  ".....OLRRRRRRRRRO.",
  ".....ORRRRRRRrRRRO",
  "....OLRRRRRRROOrRO",
  "....ORRRRRRRrO.ORO",
  "...OLRRRRRRRrO.OWWO",
  "...ORRRRRRRRrOOWWWWO",
  "..OLRRRRRRRRrOWWWwwO",
  "..ORRRRRRRRRrOWwwwwO",
  ".OWWWWWWWWWWWWOOOOO.",
  "OWWWwWWWWWwWWWWO....",
  "OwwwwwwwwwwwwwwO....",
  ".OOOOOOOOOOOOOO.....",
};
// a block of the frame in one colour, straight into the frame (clipped), as gRect() would but without its
// calls: the snow's flakes and the hats are many small blocks (the canvases are never turned, and draw nothing else
// on a fillRect)
static inline void v2FrameBlock(uint16_t *fb, int x, int y, int w, int h, uint16_t c) {
  int x0 = x < 0 ? 0 : x, x1 = x + w > V2_W ? V2_W : x + w, y0 = y < 0 ? 0 : y, y1 = y + h > V2_W ? V2_W : y + h;
  for (int yy = y0; yy < y1; yy++) {
    uint16_t *row = fb + yy * V2_W;
    for (int xx = x0; xx < x1; xx++) row[xx] = c;
  }
}
static uint16_t v2HatInk(char c) {
  switch (c) {
    case 'O': return C565(0x2a, 0x14, 0x1c);  // the outline
    case 'R': return C565(0xe0, 0x38, 0x3c);  // red
    case 'r': return C565(0xa8, 0x20, 0x2c);  // ...in shade
    case 'L': return C565(0xff, 0x7a, 0x6e);  // ...lit
    case 'W': return C565(0xf8, 0xf8, 0xf8);  // the fur
    case 'w': return C565(0xc4, 0xce, 0xde);  // ...in shade
  }
  return 0;
}

// the tracking's two stretches (v2HatTrack), in PSRAM with the kept places (v2HatAt): at most 24x14 and 36x38
#define V2_HAT_SCRATCH 2048
static uint8_t *v2HatScratch = nullptr;
// what the hat goes on, from an action's first frame: the body's middle column (the middle of all its pixels, by
// column), how wide a row has to be to be its head, and how far off the middle that row's middle can be
struct V2HatLook { int16_t cx, need, slack, W; };
static bool v2HatLook(const uint8_t *fr, int w, int h, V2HatLook &k) {
  static uint16_t perCol[256];
  memset(perCol, 0, sizeof(perCol));
  int n = 0, l = w, r = -1;
  for (int y = 0; y < h; y++)
    for (int x = 0; x < w; x++)
      if (fr[y * w + x] != 0xFF) {
        perCol[x]++, n++;
        if (x < l) l = x;
        if (x > r) r = x;
      }
  if (!n) return false;
  int cx = 0;
  for (int acc = 0; cx < w; cx++)
    if ((acc += perCol[cx]) > n / 2) break;
  int W = r - l + 1;
  k.cx = cx, k.W = W;
  k.need = W / 3 < 5 ? 5 : W / 3 > 10 ? 10 : W / 3;
  k.slack = W / 4 < 2 ? 2 : W / 4;
  return true;
}
// the head on a frame: the highest run of pixels at least need wide, through the middle column, its middle near it,
// with the three rows under it solid through that column too (a tail's tip curled over the head, Mew's, a horn's,
// a crest's, a cloud of gas round it, Gastly's, is hollow or thin under its top); a run much wider than a head, wings
// or arms with it, keeps the middle column. mid2: twice its middle column
static bool v2HatSolidRow(const uint8_t *fr, int w, int h, const V2HatLook &k, int y) {
  if (y >= h) return false;
  const uint8_t *row = fr + y * w;
  if (row[k.cx] == 0xFF) return false;
  int s = k.cx, e = k.cx;
  while (s > 0 && row[s - 1] != 0xFF) s--;
  while (e < w - 1 && row[e + 1] != 0xFF) e++;
  return e - s + 1 >= k.need - 1;
}
static bool v2HatHead(const uint8_t *fr, int w, int h, const V2HatLook &k, int &mid2, int &top, int &wid) {
  for (int y = 0; y < h; y++) {
    const uint8_t *row = fr + y * w;
    for (int x = 0; x < w;) {
      if (row[x] == 0xFF) {
        x++;
        continue;
      }
      int s = x;
      while (x < w && row[x] != 0xFF) x++;
      int e = x - 1, wd = e - s + 1, m2 = s + e;
      if (wd < k.need || k.cx < s || k.cx > e || abs(m2 - 2 * k.cx) > 2 * k.slack) continue;
      if (!v2HatSolidRow(fr, w, h, k, y + 1) || !v2HatSolidRow(fr, w, h, k, y + 2) || !v2HatSolidRow(fr, w, h, k, y + 3))
        continue;
      if (wd > 2 * k.need + 4) m2 = 2 * k.cx;
      mid2 = m2, top = y, wid = wd;
      return true;
    }
  }
  return false;
}
// how far the head moved from the first frame f0 to frame f: the stretch of f0 round it (its top two rows above to a
// head's height below) found again on f, where the most of its pixels match and the fewest go missing. Looked for
// near a guess, so it's quick on the boards (Fedor: it mustn't slow the Knomi or the XL): how far the tops of the
// columns over the head moved up or down (a hop, a bob), then 4 rows either side of that and 6 columns either way
static int v2HatColTop(const uint8_t *fr, int w, int h, int x) {
  for (int y = 0; y < h; y++)
    if (fr[y * w + x] != 0xFF) return y;
  return h;
}
static void v2HatTrack(const uint8_t *f0, const uint8_t *f, int w, int h, int ax, int ay, int need, int &bdx, int &bdy) {
  int x0 = ax - need - 2, x1 = ax + need + 2, y0 = ay - 2, y1 = ay + need + 2, best = -1 << 30, bestPen = 0;
  int t0 = h, t1 = h;
  for (int x = ax - 1; x <= ax + 1; x++)
    if (x >= 0 && x < w) {
      int a = v2HatColTop(f0, w, h, x), b = v2HatColTop(f, w, h, x);
      if (a < t0) t0 = a;
      if (b < t1) t1 = b;
    }
  int gy = t0 < h && t1 < h ? t1 - t0 : 0, span = t0 < h && t1 < h ? 4 : 12;
  bdx = bdy = 0;
  // f0's stretch, copied out once, 0xFF past the sprite's edges: the search then reads it with no check a pixel (the
  // checks were most of the hats' time on the boards). The same scores, the same pick, as reading the frames themselves
  const int TW = x1 - x0, TH = y1 - y0, FW = TW + 12, FH = TH + 2 * span;
  if (!v2HatScratch || TW * TH + FW * FH > V2_HAT_SCRATCH) return;  // (need is at most 10: never)
  uint8_t *T = v2HatScratch, *F = v2HatScratch + TW * TH;
  for (int y = 0; y < TH; y++)
    for (int x = 0; x < TW; x++) {
      int sx = x0 + x, sy = y0 + y;
      T[y * TW + x] = sx >= 0 && sx < w && sy >= 0 && sy < h ? f0[sy * w + sx] : 0xFF;
    }
  // looked for round the guess, the guess held to 16 rows up or down; and if it's further (a big hop: Pikachu's head
  // goes 27 rows up, and its hat stopped over its eyes, Fedor: "When pikachu jumps, his hat covers his face"), round
  // where it says too, the better match of the two kept (a wing's flap can throw the guess off: then the near one wins)
  auto search = [&](int g) {
    const int fx0 = x0 - 6, fy0 = y0 + g - span;
    for (int y = 0; y < FH; y++)
      for (int x = 0; x < FW; x++) {
        int sx = fx0 + x, sy = fy0 + y;
        F[y * FW + x] = sx >= 0 && sx < w && sy >= 0 && sy < h ? f[sy * w + sx] : 0xFF;
      }
    for (int dy = g - span; dy <= g + span; dy++)
      for (int dx = -6; dx <= 6; dx++) {
        int sc = 0;
        for (int y = 0; y < TH; y++) {
          const uint8_t *tr = T + y * TW, *fr = F + (y + dy - (g - span)) * FW + dx + 6;
          for (int x = 0; x < TW; x++) {
            uint8_t a = tr[x], b = fr[x];
            if (a == b) sc += a != 0xFF ? 2 : 0;
            else if (a == 0xFF || b == 0xFF) sc--;
          }
        }
        int pen = abs(dx) + abs(dy);
        if (sc > best || (sc == best && pen < bestPen)) best = sc, bestPen = pen, bdx = dx, bdy = dy;
      }
  };
  int near = gy < -16 ? -16 : gy > 16 ? 16 : gy;
  search(near);
  if (gy != near) search(gy < -48 ? -48 : gy > 48 ? 48 : gy);
}

// each frame's hat, worked out once: the frame (its species, action and number: another one loaded later may have a
// frame where this one's was), where the hat's brim goes on it (twice its middle column, the head's top row) and its
// size (from the Pokemon's standing frame, so it keeps one size whatever it does); on an action's first frame also
// the head the rule found (before the tweaks) and how wide a head is, which its other frames are tracked from
// A frame's hat is worked out once and kept, 256 of them in PSRAM (nothing from the internal RAM the Knomi's Wi-Fi and
// connections need), found again from a hash of the frame (no search through all 256 each time), and at most two new
// ones a frame (v2HatBudget, set as the home's Pokemon are drawn): past that, a frame borrows its action's first
// frame's place for once, so five Pokemon arriving together never hold a frame up
struct V2HatAt { const uint8_t *fr; uint8_t dex, act, fi, size; int16_t mid2, top, head2, headTop, need; bool ok; };
#define V2_HAT_KEPT 256  // (a power of 2)
static V2HatAt *v2HatAts = nullptr;
static uint8_t v2HatBudget = 2;
#if defined(BOARD_KNOMI_V2) && !defined(BOARD_HOST)  // (the console's FPS: the hats' time working out new frames)
#define V2_HAT_LEARN_FROM() const uint32_t learnT0 = micros()
#define V2_HAT_LEARN_TO() (gProfHatLearnUs += micros() - learnT0)
#else
#define V2_HAT_LEARN_FROM()
#define V2_HAT_LEARN_TO()
#endif
// a frame's kept place, or nullptr and where to keep it: one of 8 places from its hash (an empty one, else each in
// turn)
static V2HatAt *v2HatFind(const uint8_t *f, uint8_t dex, uint8_t act, uint8_t fi, V2HatAt *&slot) {
  static uint8_t turn = 0;
  const uint32_t h = ((uint32_t)(uintptr_t)f * 2654435761u) >> 24 ^ dex;
  slot = nullptr;
  for (uint32_t p = 0; p < 8; p++) {
    V2HatAt &e = v2HatAts[(h + p) & (V2_HAT_KEPT - 1)];
    if (e.fr == f && e.dex == dex && e.act == act && e.fi == fi) return &e;
    if (!e.fr && !slot) slot = &e;
  }
  if (!slot) slot = &v2HatAts[(h + (turn++ & 7)) & (V2_HAT_KEPT - 1)];
  return nullptr;
}
static int v2HatSizeOf(const PmdMon &m) {
  const PmdAct &i = m.acts[PMD_IDLE];
  V2HatLook k;
  int mid2, top, wid;
  if (!i.frames || !v2HatLook(i.data, i.w, i.h, k) || !v2HatHead(i.data, i.w, i.h, k, mid2, top, wid)) return 1;
  int head = 0;  // the head's widest row through the middle column, from its top down a head's height
  for (int y = top; y < top + k.need && y < i.h; y++) {
    const uint8_t *row = i.data + y * i.w;
    if (row[k.cx] == 0xFF) continue;
    int s = k.cx, e = k.cx;
    while (s > 0 && row[s - 1] != 0xFF) s--;
    while (e < i.w - 1 && row[e + 1] != 0xFF) e++;
    if (e - s + 1 > 2 * k.need + 4) {  // the body (wings, arms) already: a head's width
      if (2 * k.need > head) head = 2 * k.need;
      break;
    }
    if (e - s + 1 > head) head = e - s + 1;
  }
  static const uint8_t BRIM[4] = { 8, 10, 13, 16 };
  float fit = head - 1 < 0.55f * k.W ? head - 1 : 0.55f * k.W;
  int size = 0;
  for (int z = 1; z < 4; z++)
    if (BRIM[z] <= fit) size = z;
  return size;
}
// The ones the rule gets wrong, from Fedor's look at all 151 (2026-12-03): a hat a size up or down (whatever it does),
// and moved over or down (in the sprite's own pixels) for one action or all of them (act 0xFF): off a crest, a mane, a
// horn, a shell or leaves onto the head under it, onto one of several heads, to the middle
struct V2HatTweak { uint8_t dex, act; int8_t size, dx, dy; };
static const V2HatTweak V2_HAT_TWEAKS[] = {
  // too big: Butterfree, Fearow, Ninetales, Machamp, Kangaskhan, Aerodactyl, Moltres
  { 12, 0xFF, -1, 0, 0 }, { 22, 0xFF, -1, 0, 0 }, { 38, 0xFF, -1, 0, 0 }, { 68, 0xFF, -1, 0, 0 },
  { 115, 0xFF, -1, 0, 0 }, { 142, 0xFF, -1, 0, 0 }, { 146, 0xFF, -1, 0, 0 },
  // a bit too small: Bulbasaur, Jigglypuff, Growlithe, Farfetch'd, Kabuto
  { 1, 0xFF, 1, 0, 0 }, { 39, 0xFF, 1, 0, 0 }, { 58, 0xFF, 1, 0, 0 }, { 83, 0xFF, 1, 0, 0 }, { 140, 0xFF, 1, 0, 0 },
  // too small and off to the side: Oddish, Voltorb
  { 43, 0xFF, 1, -2, 0 }, { 100, 0xFF, 2, -1, 0 },
  // too small and on top of something (a tuft, a mane, the Shellder): Poliwag, Rapidash, Slowbro (Ponyta: V2_HEADS)
  { 60, 0xFF, 2, 0, 5 }, { 78, 0xFF, 1, 1, 4 }, { 80, 0xFF, 1, 0, 8 },
  // in the wrong spot. Down off a shell, a horn, gas, leaves, a crest onto the head: Golem, Onix, Dewgong, Gastly,
  // Exeggutor, Gyarados
  { 76, 0xFF, -1, 0, 9 }, { 95, 0xFF, 0, 0, 3 }, { 87, 0xFF, 0, 0, 2 }, { 92, 0xFF, 0, 0, 3 }, { 103, 0xFF, -1, 0, 6 },
  { 130, 0xFF, -1, 0, 5 },
  // ...onto its bigger head, or its middle: Weezing, Electabuzz (Doduo, Dodrio, Exeggcute: V2_HEADS)
  { 110, 0xFF, -1, -2, 0 }, { 125, 0xFF, 0, -3, 1 },
  { 132, PMD_IDLE, 0, 4, 0 }, { 132, PMD_HOP, 0, 4, 0 },  // Ditto: to its middle (walking, it's there already)
  { 53, PMD_WALKD, 0, 0, 7 }, { 53, PMD_HOP, 0, 0, 7 },   // Persian: off its tail, curled over its head as it walks, hops
  { 133, PMD_IDLE, 0, -3, 0 },  // Eevee standing: "a little bit off to the side" (on its right ear's root)
  { 25, PMD_BREATH, 0, -4, 0 },  // Pikachu, happy, its ears out sideways: "off to the side" (over its right ear)
};
// Heads placed by hand, pose by pose, where the rule can't find the one to use (Fedor: "duduo and dutrio need the hat
// on one of the heads, same with exeggute", "Ponyta is off center"; "worth doing it now for later if we ever add more
// hats"): on the pose's first frame, in the sprite's own pixels, twice the head's middle column and its top row, and
// the hat's size there (0-3: a brim of 8, 10, 13, 16). Every pose the home shows (standing, walking toward you or to
// the side, sleeping, eating, hurt, the gestures, a buddy's hop); one not listed falls back to the rule. Any other hat
// later goes where these say
struct V2HeadAt { uint8_t dex, act, size; int8_t mid2, top; };
static const V2HeadAt V2_HEADS[] = {
  // Doduo: its left head (from the side, the one in front)
  { 84, PMD_IDLE, 0, 23, 5 }, { 84, PMD_WALKD, 0, 15, 5 }, { 84, PMD_HOP, 0, 23, 25 }, { 84, PMD_SLEEP, 0, 9, 3 },
  { 84, PMD_HURT, 0, 25, 7 }, { 84, PMD_WALKL, 0, 26, 4 }, { 84, PMD_WALKR, 0, 35, 4 },
  // Dodrio: its left head, under its crest
  { 85, PMD_IDLE, 0, 20, 6 }, { 85, PMD_WALKD, 0, 12, 6 }, { 85, PMD_HOP, 0, 12, 26 }, { 85, PMD_SLEEP, 0, 18, 7 },
  { 85, PMD_HURT, 0, 26, 10 }, { 85, PMD_WALKL, 0, 30, 5 }, { 85, PMD_WALKR, 0, 33, 5 },
  // Exeggcute: its top left egg (the highest one, hurt; the top one, walking)
  { 102, PMD_IDLE, 0, 17, 8 }, { 102, PMD_WALKD, 0, 17, 4 }, { 102, PMD_HOP, 0, 17, 28 }, { 102, PMD_SLEEP, 0, 11, 1 },
  { 102, PMD_HURT, 0, 65, 5 }, { 102, PMD_WALKL, 0, 42, 7 }, { 102, PMD_WALKR, 0, 21, 6 },
  // Ponyta: its head, in the middle, under the flames of its mane
  { 77, PMD_IDLE, 1, 26, 10 }, { 77, PMD_NOD, 1, 26, 10 }, { 77, PMD_WALKD, 1, 26, 11 }, { 77, PMD_HOP, 1, 26, 34 },
  { 77, PMD_SLEEP, 1, 13, 7 }, { 77, PMD_EAT, 1, 19, 8 }, { 77, PMD_HURT, 1, 38, 18 }, { 77, PMD_POSE, 1, 20, 13 },
  { 77, PMD_BREATH, 1, 20, 12 }, { 77, PMD_WALKL, 1, 15, 8 }, { 77, PMD_WALKR, 1, 43, 8 },
};
static const V2HeadAt *v2HeadOf(uint8_t dex, uint8_t act) {
  for (const V2HeadAt &h : V2_HEADS)
    if (h.dex == dex && h.act == act) return &h;
  return nullptr;
}
static const V2HatAt *v2HatAt(const PmdMon &m, const PmdAct &a, uint8_t act, uint8_t fi) {
  if (!v2HatAts) {
    v2HatAts = (V2HatAt *)ps_malloc(V2_HAT_KEPT * sizeof(V2HatAt) + V2_HAT_SCRATCH);
    if (!v2HatAts) return nullptr;
    memset(v2HatAts, 0, V2_HAT_KEPT * sizeof(V2HatAt));
    v2HatScratch = (uint8_t *)(v2HatAts + V2_HAT_KEPT);
  }
  const uint8_t *f0 = a.data, *f = a.data + (uint32_t)fi * a.w * a.h;
  V2HatAt *slot;
  if (const V2HatAt *e = v2HatFind(f, m.dex, act, fi, slot)) return e->ok ? e : nullptr;
  if (fi) {
    // another frame: where the first frame's head went on it. Its size, tweaks and the head it's tracked from are the
    // first frame's (worked out once for the action, not again for each of its frames)
    if (!v2HatBudget) return v2HatAt(m, a, act, 0);  // (enough worked out this frame: the first frame's place)
    v2HatBudget--;
    const V2HatAt *z = v2HatAt(m, a, act, 0);
    if (!z) return nullptr;
    V2HatAt c = *z;
    int dx, dy;
    V2_HAT_LEARN_FROM();
    v2HatTrack(f0, f, a.w, a.h, c.head2 / 2, c.headTop, c.need, dx, dy);
    V2_HAT_LEARN_TO();
    c.fr = f, c.fi = fi, c.mid2 = (int16_t)(c.mid2 + 2 * dx), c.top = (int16_t)(c.top + dy);
    v2HatFind(f, m.dex, act, fi, slot);  // (where to keep it again: the first frame's may have just taken the place)
    *slot = c;
    return slot;
  }
  V2_HAT_LEARN_FROM();
  V2HatAt c = {};
  c.fr = f, c.dex = m.dex, c.act = act, c.fi = 0, c.ok = false;
  V2HatLook k;
  int mid2, top, wid;
  const V2HeadAt *byHand = v2HeadOf(m.dex, act);
  bool found = v2HatLook(f0, a.w, a.h, k);
  if (found && byHand) mid2 = byHand->mid2, top = byHand->top;
  else if (found) found = v2HatHead(f0, a.w, a.h, k, mid2, top, wid);
  if (found) {
    c.head2 = (int16_t)mid2, c.headTop = (int16_t)top, c.need = k.need;
    int size = byHand ? byHand->size : v2HatSizeOf(m);
    for (const V2HatTweak &t : V2_HAT_TWEAKS)
      if (t.dex == m.dex) {
        size += t.size;
        if (t.act == 0xFF || t.act == act) mid2 += 2 * t.dx, top += t.dy;
      }
    size = size < 0 ? 0 : size > 3 ? 3 : size;
    c.mid2 = (int16_t)mid2, c.top = (int16_t)top, c.size = (uint8_t)size, c.ok = true;
  }
  *slot = c;
  V2_HAT_LEARN_TO();
  return c.ok ? slot : nullptr;
}
#ifdef BOARD_HOST
// every Pokemon's hat on every frame of every pose, a line each: dex act frame mid2 top size, or "-" for none.
// Two runs (before and after a change to how the hats are worked out) must print the same
static void v2HatDump() {
  for (int dex = 1; dex <= 151; dex++) {
    PmdMon m;
    if (!m.load((uint8_t)dex)) {
      Serial.printf("%d no pack\n", dex);
      continue;
    }
    for (int act = 0; act < PMD_NACTS; act++) {
      const PmdAct &a = m.acts[act];
      for (int fi = 0; fi < a.frames; fi++) {
        v2HatBudget = 255;
        const V2HatAt *at = v2HatAt(m, a, (uint8_t)act, (uint8_t)fi);
        if (at) Serial.printf("%d %d %d %d %d %d\n", dex, act, fi, at->mid2, at->top, at->size);
        else Serial.printf("%d %d %d -\n", dex, act, fi);
      }
    }
  }
  v2HatBudget = 2;
}
#endif
// the hat on frame fi of action a, drawn at (x0, y0) s px a pixel as drawPmdActM() drew the frame
static void v2HatDraw(const PmdMon &m, const PmdAct &a, uint8_t act, uint8_t fi, int x0, int y0, int s) {
  const V2HatAt *at = v2HatAt(m, a, act, fi);
  uint16_t *fb = (uint16_t *)gfx->getFramebuffer();
  if (!at || !fb) return;
  static const char *const *const HATS[4] = { V2_HAT_X, V2_HAT_S, V2_HAT_M, V2_HAT_L };
  static const uint8_t ROWS[4] = { 6, 10, 12, 15 };
  const char *const *rows = HATS[at->size & 3];
  int n = ROWS[at->size & 3], brim = (int)strlen(rows[n - 2]);
  while (brim && rows[n - 2][brim - 1] == '.') brim--;
  int ox = (at->mid2 - brim + 1 + 64) / 2 - 32, oy = at->top + 2 - n + 1;  // (the brim's middle over the head's)
  for (int j = 0; j < n; j++)
    for (int i = 0; rows[j][i];) {
      char c = rows[j][i];
      if (c == '.') {
        i++;
        continue;
      }
      int i0 = i;
      while (rows[j][i] == c) i++;
      v2FrameBlock(fb, x0 + (ox + i0) * s, y0 + (oy + j) * s, (i - i0) * s, s, v2HatInk(c));
    }
}

// ----- the snow -----
// Flakes drifting down over the home, in front of the scene and the Pokemon and behind the words, the bars and the
// icons: a few big ones, more small ones, many specks, each falling at its own pace (the big ones nearer, faster) and
// swaying a little side to side. Everything from the time and each flake's number: nothing to keep. On the 2 px grid,
// sharp on the Knomi
#define V2_SNOW_N 60
static const char *const V2_FLAKE_BIG[9] = {  // (bigger, Fedor: "a little tiny bit larger ... so they're very, very
  "....#....",                                 // noticeable")
  ".#..#..#.",
  "..#.#.#..",
  "...###...",
  "#########",
  "...###...",
  "..#.#.#..",
  ".#..#..#.",
  "....#....",
};
static const char *const V2_FLAKE_MID[5] = { "..#..", ".###.", "#####", ".###.", "..#.." };
// Each flake's own, worked out once from its number (they were every frame): its kind, its column, where it starts,
// its pace (px a second), how far and how slowly it sways (the time of a sway, and where in it it starts). Its place
// then needs only 32-bit sums and a sine from a table: the sway's sinf() of an angle that grew with the time since the
// start was the slow part on the boards (Fedor: "Can we improve those FPS numbers with the snow? Especially on the
// knomi?")
struct V2Flake { int16_t x0, y0; uint8_t kind, speed, amp; uint16_t per, ph; };
static V2Flake *v2Flakes = nullptr;  // (in PSRAM: nothing from the Knomi's internal RAM)
static const int8_t V2_SIN64[64] = {  // a sine, 64 steps a turn, -127..127
  0, 12, 25, 37, 49, 60, 71, 81, 90, 98, 106, 112, 117, 122, 125, 126, 127, 126, 125, 122, 117, 112, 106, 98,
  90, 81, 71, 60, 49, 37, 25, 12, 0, -12, -25, -37, -49, -60, -71, -81, -90, -98, -106, -112, -117, -122, -125, -126,
  -127, -126, -125, -122, -117, -112, -106, -98, -90, -81, -71, -60, -49, -37, -25, -12,
};
#define V2_SNOW_SPAN (V2_W + 40)  // a flake falls this far, from 20 over the top to 20 under the bottom, then again
static bool v2FlakesMake() {
  v2Flakes = (V2Flake *)ps_malloc(V2_SNOW_N * sizeof(V2Flake));
  if (!v2Flakes) return false;
  for (int i = 0; i < V2_SNOW_N; i++) {
    uint32_t h = (uint32_t)(i + 1) * 2654435761u;
    h ^= h >> 15;
    V2Flake &f = v2Flakes[i];
    f.kind = i % 6 == 0 ? 2 : i % 3 == 0 ? 1 : 0;  // 10 big, 10 small, the rest specks
    f.speed = (uint8_t)((f.kind == 2 ? 30 : f.kind == 1 ? 22 : 15) + h % 9);  // the big ones nearer, faster
    f.x0 = (int16_t)((h >> 8) % V2_W);
    f.y0 = (int16_t)((h >> 4) % V2_SNOW_SPAN);
    f.per = (uint16_t)(2200 + (h >> 20) % 1800);  // a sway every 2.2 to 4 s
    f.ph = (uint16_t)((h >> 12) % 628 * f.per / 628);
    f.amp = f.kind == 2 ? 14 : 9;
  }
  return true;
}
// a flake's row of pixel art, each run of #s one stretch of the frame (2 px a pixel)
static inline void v2FlakeRow(uint16_t *fb, const char *row, int x, int y, uint16_t c) {
  for (int k = 0; row[k];) {
    if (row[k] != '#') {
      k++;
      continue;
    }
    int k0 = k;
    while (row[k] == '#') k++;
    v2FrameBlock(fb, x + k0 * 2, y, (k - k0) * 2, 2, c);
  }
}
static void v2SnowDraw(uint32_t now) {
  uint16_t *fb = (uint16_t *)gfx->getFramebuffer();
  if (!fb) return;
  if (!v2Flakes && !v2FlakesMake()) return;
  const uint16_t white = C565(0xff, 0xff, 0xff), pale = C565(0xdc, 0xea, 0xf8);
  const uint32_t sec = now / 1000, ms = now % 1000;  // (sec * speed stays in 32 bits for 49 days)
  for (int i = 0; i < V2_SNOW_N; i++) {
    const V2Flake &f = v2Flakes[i];
    int y = (int)((f.y0 + sec * f.speed + ms * f.speed / 1000) % V2_SNOW_SPAN) - 20;
    int sway = V2_SIN64[((now + f.ph) % f.per) * 64 / f.per] * f.amp / 127;
    int x = SNAP2(f.x0 + sway);
    y = SNAP2(y);
    if (x < -20 || x > V2_W + 20) continue;
    if (f.kind == 0) {
      v2FrameBlock(fb, x, y, 6, 6, (i & 1) ? white : pale);
    } else {
      const char *const *rows = f.kind == 2 ? V2_FLAKE_BIG : V2_FLAKE_MID;
      const int n = f.kind == 2 ? 9 : 5;
      for (int j = 0; j < n; j++) v2FlakeRow(fb, rows[j], x - (n / 2) * 2, y + (j - n / 2) * 2, white);
    }
  }
}
