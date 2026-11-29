// V2: the Lv 100 Club (docs/CHAMPIONS.md): every Pokemon you raise is kept, one per form, at its level, and the
// Pokedex shows it. Fedor: "A way to keep all of your pokemon that you have raised to lvl 100 ... it should let you swap
// back without having to raise the pikachu again", and in the Pokedex "something to show a shiny, something to show 1,2
// or 3 starts, and then that its been leveled to 100". The rules are pet.cpp's (swapTo(), raiseNew(), sendToDex(),
// evolve()); this draws them: the Pokedex's marks (a level tag, the shiny sparkle, lit stars), its SWAP and RAISE under
// each form once a Pokemon of yours is 3 days old (and the message saying so), the Lv 100 Club on its pages after the
// 17, the catch into a Poke Ball and the new one out of one at home, the hold's SEND before the 3 days, and the warning
// before evolving into a form that waits. Drawn to the mockups Fedor approved (the lv100-mockup branch, rounds 1 to 13).
// scene_v2.h includes this after fishing_v2.h.

// ===================================================================== the marks
static const Rgb LV_INK = 0x1B1B25, LV_GOLD = 0xF0C04A, LV_GOLD_L = 0xFFE48A, LV_GOLD_D = 0xC08410;
static const Rgb LV_GREY = 0xC4C8D4, LV_GREY_L = 0xE4E6EE, LV_GREY_D = 0x8E92A2;
#define LV_GREEN C565(0x58, 0xb8, 0x68)
#define LV_BLUE C565(0x4f, 0x93, 0xc4)
#define LV_RED C565(0xe8, 0x50, 0x3a)
#define LV_GREYB C565(0x8e, 0x8c, 0x96)
#define LV_STAR_R 9          // an entry's stars (the sketch's DEX_STAR_R)
#define LV_CLOSE_Y 432       // the Pokedex grid's X (the sketch's GAL_CLOSE_Y)

// a 3 x 5 pixel letter (bits of each row, the left one high), for the tags
static const uint8_t *lvGlyph(char c) {
  static const uint8_t G[][5] = {
    { 7, 5, 5, 5, 7 }, { 2, 6, 2, 2, 7 }, { 7, 1, 7, 4, 7 }, { 7, 1, 3, 1, 7 }, { 5, 5, 7, 1, 1 },  // 0-4
    { 7, 4, 7, 1, 7 }, { 7, 4, 7, 5, 7 }, { 7, 1, 2, 2, 2 }, { 7, 5, 7, 5, 7 }, { 7, 5, 7, 1, 7 },  // 5-9
    { 4, 4, 4, 4, 7 }, { 5, 5, 5, 5, 2 },                                                            // L V
  };
  if (c >= '0' && c <= '9') return G[c - '0'];
  return c == 'L' ? G[10] : G[11];
}
static int lvTagW(const char *t, int s) { return ((int)strlen(t) * 4 + 3) * s; }
// A tag in the game's pixel style: a dark outline, lit along its top and shaded along its bottom, a glint, its letters
// in ink (3 x 5 each), s px a pixel (2: one Knomi pixel). 9 pixels tall; lvTagW() wide. Its top left at (x, y)
static void lvTag(int x, int y, int s, const char *t, Rgb fill, Rgb lite, Rgb shade) {
  x = SNAP2(x);
  y = SNAP2(y);
  int n = (int)strlen(t), w = n * 4 + 3, h = 9;
  auto px = [&](int c, int r, int cw, int ch, Rgb col) { gfx->fillRect(x + c * s, y + r * s, cw * s, ch * s, sc565(col)); };
  px(1, 0, w - 2, 1, LV_INK);
  px(1, h - 1, w - 2, 1, LV_INK);
  px(0, 1, 1, h - 2, LV_INK);
  px(w - 1, 1, 1, h - 2, LV_INK);
  px(1, 1, w - 2, 1, lite);
  px(1, 2, w - 2, 5, fill);
  px(1, 7, w - 2, 1, shade);
  px(1, 1, 1, 1, 0xFFFFFF);
  for (int i = 0; i < n; i++) {
    const uint8_t *g = lvGlyph(t[i]);
    for (int r = 0; r < 5; r++)
      for (int b = 0; b < 3; b++)
        if (g[r] >> (2 - b) & 1) px(2 + i * 4 + b, 2 + r, 1, 1, LV_INK);
  }
}
// a raised one's level: gold "100", or grey "LV23" under 100 (Fedor: "Pokemon under 100 should get a tag with their
// level but they dont reach the lv 100 club unless they have been leveled to 100")
static int lvLevelTagW(uint16_t level, int s) { return level >= LEVEL_MAX ? lvTagW("100", s) : lvTagW(level >= 10 ? "LV00" : "LV0", s); }
static void lvLevelTag(int x, int y, int s, uint16_t level) {
  if (level >= LEVEL_MAX) {
    lvTag(x, y, s, "100", LV_GOLD, LV_GOLD_L, LV_GOLD_D);
    return;
  }
  char t[8];
  snprintf(t, sizeof(t), "LV%u", (unsigned)level);
  lvTag(x, y, s, t, LV_GREY, LV_GREY_L, LV_GREY_D);
}
// only the stars it has, gold, the row centred on cx (Fedor: "Lets just do the ones lit only")
static void lvLitStars(int cx, int cy, int r, uint8_t n) {
  int gap = r * 5 / 2;
  for (int i = 0; i < n && i < 3; i++) {
    int x = cx - (n - 1) * gap / 2 + i * gap;
    fillStar(x, cy, r + 2, UI_INK);
    fillStar(x, cy, r, C565(0xf2, 0xb8, 0x2a));  // (MEDAL_GOLD)
  }
}
// one form's marks in a row centred on cx (its middle at cy): the sparkle if it's shiny, its stars, its level tag if
// you raised it. r: the stars' size (the sparkle and the gaps follow it); tagS: the tag's pixel
static void lvMarksRow(int cx, int cy, bool shiny, uint8_t stars, uint16_t level, int r, int tagS) {
  int sr = r + 1, gap = r < 6 ? 4 : 8;
  int starsW = stars ? (stars - 1) * (r * 5 / 2) + 2 * (r + 2) : 0, tagW = level ? lvLevelTagW(level, tagS) : 0;
  int w = 0, parts = 0;
  if (shiny) w += 2 * sr + 1, parts++;
  if (stars) w += starsW, parts++;
  if (level) w += tagW, parts++;
  w += gap * (parts > 1 ? parts - 1 : 0);
  int x = cx - w / 2;
  if (shiny) {
    drawSparkle(x + sr, cy, sr);
    x += 2 * sr + 1 + gap;
  }
  if (stars) {
    lvLitStars(x + starsW / 2, cy, r, stars);
    x += starsW + gap;
  }
  if (level) lvLevelTag(x, cy - 9 * tagS / 2, tagS, level);
}
// a form's stars as its marks show them: the one with you's or the one that waits' own (its genes), else the Pokedex's
static uint8_t lvFormStars(int16_t dex, bool shiny) {
  if (pet.withYou(dex, shiny)) return pet.petStars();
  if (const KeptMon *k = pet.keptAt(pet.keptFind(dex, shiny))) return k->stars();
  return pet.starsOf(dex, shiny);
}
// a raised form's name: its nick, or its species'
static const char *lvFormName(int16_t dex, bool shiny) {
  if (pet.withYou(dex, shiny)) return pet.nick[0] ? pet.nick : dexName(dex);
  if (const KeptMon *k = pet.keptAt(pet.keptFind(dex, shiny))) return k->nick[0] ? k->nick : dexName(dex);
  return dexName(dex);
}

// ===================================================================== the gold board
// Fedor: "I like Lv 100 Club. Maybe the label for it can be golden with a sheen to it": the wooden board's shape
// (v2SignIn()), in gold lit along its top and shaded along its bottom, two light stripes leaning across it, and every
// 2.5 s a bright one sweeping over it from left to right; the words in dark brown on a light line, as if pressed into
// it (not bold: Fedor, "The words bold looks worse"). Also on a 100's own Pokedex page ("his title on the pokedex card
// should have the same gold plaque")
static int lvGoldSign(const char *s, int y = V2_BOARD_Y) {
  setSize(2);
  int w = textW(s, 2) + 28, x0 = CX - w / 2;
  gfx->fillRect(x0 - 3, y - 3, w + 7, 31, sc565(0x5A3208));
  gfx->fillRect(x0, y, w + 1, 25, sc565(LV_GOLD));
  auto stripe = [&](int x, int wd, Rgb col) {  // a band 2 px a row, leaning right, inside the board
    for (int r = 4; r < 21; r += 2) {
      int a = x + (21 - r), b = a + wd;
      if (a < x0) a = x0;
      if (b > x0 + w + 1) b = x0 + w + 1;
      if (b > a) gfx->fillRect(a, y + r, b - a, 2, sc565(col));
    }
  };
  stripe(x0 + w / 5, 8, 0xFFE9A6);
  stripe(x0 + w / 5 + 12, 4, 0xFFE9A6);
  uint32_t t = millis() % 2500;
  if (t < 1000) {  // the sweep
    int sx = x0 - 40 + (int)((w + 70) * t / 1000);
    stripe(sx, 10, 0xFFFBEA);
    stripe(sx + 14, 4, 0xFFFBEA);
  }
  gfx->fillRect(x0, y, w + 1, 4, sc565(LV_GOLD_L));
  gfx->fillRect(x0, y + 21, w + 1, 4, sc565(LV_GOLD_D));
  gfx->fillRect(x0 + 2, y + 2, 2, 2, sc565(0xFFFFFF));  // a glint
  gfx->fillRect(x0 + 5, y + 10, 4, 4, sc565(LV_GOLD_D));  // its nails
  gfx->fillRect(x0 + w - 8, y + 10, 4, 4, sc565(LV_GOLD_D));
  gfx->setTextColor(sc565(0xFFF0B8));  // the light line under the words, then the words
  setCur(centerX(s, 2), y + 8);
  printT(s);
  gfx->setTextColor(sc565(0x5A3208));
  setCur(centerX(s, 2), y + 6);
  printT(s);
  return x0 + w + 3;
}
// a board's name and, under it, a line in white (the number, or the species and its level)
static void lvGoldBoard(const char *name, const char *sub) {
  lvGoldSign(name);
  gfx->setTextColor(UI_WHITE);
  setSize(2);
  setCur(centerX(sub, 2), V2_BOARD_Y + 35);
  printT(sub);
}

// lines of text centred, wrapped at w: the first in ink, then the rest muted. Returns the y under them
static int lvLines(const char *s, int y, uint16_t col, int w = 270, int lineH = 22) {
  gfx->setTextColor(col);
  int n = drawWrappedAt(s, 2, w, CX, y, lineH, true);
  return y + n * lineH;
}
static void lvBtn(int x0, int y0, int x1, int y1, StrId s, uint16_t col, int size = 2) {
  char b[40];
  v2LabelButton(x0, y0, x1, y1, v2Caps(T(s), b, sizeof(b)), col, UI_WHITE, size);
}
static bool lvIn(int16_t x, int16_t y, int x0, int y0, int x1, int y1) { return x >= x0 - 4 && x <= x1 + 4 && y >= y0 - 4 && y <= y1 + 4; }

// ===================================================================== the Pokedex, with the marks
// A square, its marks in the corners (Fedor: "A. Corners. Gives the starts space"): its level tag top left if you
// raised it (the higher of its two forms'), the shiny sparkle top right, its stars along the bottom (1, 2 or 3, only
// those it has: the higher of its two forms')
static void lvDexCellMarks(int16_t dex, int x, int y, int cell) {
  if (!pet.isRegistered(dex)) return;
  bool reg = pet.hasForm(dex, false), sh = pet.hasForm(dex, true);
  uint8_t st = max(reg ? lvFormStars(dex, false) : 0, sh ? lvFormStars(dex, true) : 0);
  uint16_t level = max(pet.formLevel(dex, false), pet.formLevel(dex, true));
  if (st) lvLitStars(x + cell / 2, y + cell - DEXG_STAR_R - 3, DEXG_STAR_R, st);
  if (sh) drawSparkle(x + cell - 12, y + 12, 8);
  if (level) lvLevelTag(x + 2, y + 2, 2, level);
}
// The Lv 100 Club is the Pokedex's last pages (Fedor: "Maybe the champions pages just show up after the pokedex. So
// page 18+"), 9 a page: with none at 100 yet, the Pokedex has its 17, as before
int lvClubPages() { return (pet.clubCount() + DEXG_PAGE - 1) / DEXG_PAGE; }
int lvDexPages() { return DEX_PAGES + lvClubPages(); }

// ----- an entry's buttons (round 9, Fedor: "open your Pokedex, choose any Pokemon you want there, and either hit
// raise or swap if they already have a level"): SWAP under a form you raised that waits; RAISE under a first form
// caught but never raised; none under the one with you, nor under an evolved form never raised. Only once a Pokemon of
// yours got to 3 days old (pet.lvOpen)
enum : uint8_t { LVB_NONE = 0, LVB_SWAP, LVB_RAISE };
static uint8_t lvFormBtn(int16_t dex, bool shiny) {
  if (!pet.lvOpen || !pet.hasForm(dex, shiny) || pet.withYou(dex, shiny)) return LVB_NONE;
  if (pet.canSwapTo(dex, shiny)) return LVB_SWAP;
  return pet.canRaise(dex, shiny) ? LVB_RAISE : LVB_NONE;
}
#define LV_BTN_H 30
#define LV_BTN_GAP 4
static int16_t lvBtnBox[2][4];  // where drawDexArt() put each form's button
static uint8_t lvBtnKind[2];
static bool lvBtnShiny[2];
static uint8_t lvAsk = 0;       // a button tapped: its question is up (1, 2: which), over the fact
static int16_t lvAskDex = 0;
// the room the buttons need under the forms (drawDexArt()): 0 with none
int lvEntryButtonsH(int16_t dex) {
  return lvFormBtn(dex, false) || lvFormBtn(dex, true) ? LV_BTN_GAP + LV_BTN_H : 0;
}
// a form's row of marks where its stars were, and its button under it (slot: which of the page's two)
void lvEntryMarks(int16_t dex, int slot, bool shiny, int cx, int rowY, int rowH, bool buttons) {
  lvMarksRow(cx, rowY, shiny, lvFormStars(dex, shiny), pet.formLevel(dex, shiny), LV_STAR_R, 2);
  lvBtnKind[slot] = buttons ? lvFormBtn(dex, shiny) : LVB_NONE;
  lvBtnShiny[slot] = shiny;
  if (!lvBtnKind[slot]) return;
  int by = rowY + rowH / 2 + LV_BTN_GAP;
  int16_t *b = lvBtnBox[slot];
  b[0] = cx - 56;
  b[1] = by;
  b[2] = cx + 56;
  b[3] = by + LV_BTN_H;
  lvBtn(b[0], b[1], b[2], b[3], lvBtnKind[slot] == LVB_SWAP ? S_LV_SWAP_BTN : S_LV_RAISE_BTN, LV_GREEN);
}
void lvEntryReset() {  // another entry (or none): no buttons yet, no question
  lvBtnKind[0] = lvBtnKind[1] = LVB_NONE;
  lvAsk = 0;
}
void lvEntryNoButtons() { lvBtnKind[0] = lvBtnKind[1] = LVB_NONE; }  // (drawDexArt(), before it draws them)
// an entry's board: gold when a form of it is at 100, its number under it
bool lvEntryBoard(int16_t dex) {
  if (pet.formLevel(dex, false) < LEVEL_MAX && pet.formLevel(dex, true) < LEVEL_MAX) return false;
  char num[8];
  snprintf(num, sizeof(num), "N.%03d", dex);
  lvGoldBoard(dexName(dex), num);
  return true;
}

// "Swap to SPARKY? Back at Lv.100. CHARMANDER goes to your Pokedex, Lv.23." / "Raise a BULBASAUR? It starts at Lv.1.
// ...", YES and BACK. When both have the same name (one Pokemon's two forms), by species: "Swap to PIKACHU?"
static void lvQuestion(int16_t dex, bool shiny, bool swap, int y0, int y1) {
  v2Panel(V2_CARD_X0 + 8, y0, V2_CARD_X1 - 8, y1, 12);
  const char *in = lvFormName(dex, shiny), *out = lvFormName(pet.speciesId, pet.shiny);
  bool same = !strcmp(in, out);
  char q[96], l1[64], g[128];
  if (swap) {
    snprintf(q, sizeof(q), T(S_LV_SWAP_Q_FMT), same ? dexName(dex) : in);
    snprintf(l1, sizeof(l1), T(S_LV_BACK_AT_FMT), (unsigned)pet.formLevel(dex, shiny));
  } else {
    snprintf(q, sizeof(q), T(S_LV_RAISE_Q_FMT), dexName(dex));
    snprintf(l1, sizeof(l1), "%s", T(S_LV_STARTS));
  }
  snprintf(g, sizeof(g), T(S_LV_GOES_FMT), same ? dexName(pet.speciesId) : out, (unsigned)pet.level());
  setSize(2);
  int y = lvLines(q, y0 + 14, UI_INK, 262);
  y = lvLines(l1, y + 4, V2_INK_MUTED, 262);
  lvLines(g, y, V2_INK_MUTED, 262);
  lvBtn(112, y1 - 50, 226, y1 - 14, S_YES, LV_GREEN);
  lvBtn(240, y1 - 50, 354, y1 - 14, S_BACK_BTN, LV_GREYB);
}
// an entry's question, while it's up (over the fact, under the form's own button)
bool lvEntryAsking() { return lvAsk != 0; }
void lvEntryQuestion(int16_t dex) {
  if (!lvAsk || lvAskDex != dex || !lvBtnKind[lvAsk - 1]) {
    lvAsk = 0;
    return;
  }
  lvQuestion(dex, lvBtnShiny[lvAsk - 1], lvBtnKind[lvAsk - 1] == LVB_SWAP, 248, 406);
}

// ===================================================================== the moments at home
// Fedor: "instead of the pokemon walking away, they should get hit with a pokeball as if we are catching them. Thats
// more appropriate to how it would work." The one going to the Pokedex: a Poke Ball flies in from you, spinning (the
// catch's own ball), it hits, and the Pokemon turns red and shrinks into it; the ball drops to where it stood, shakes
// (three times when you send it, once in a swap: it's yours), and clicks shut with the catch's shine. In a swap (and a
// raise) the ball shrinks away into the Pokedex, the other's ball is thrown out to where it stood, opens in a white
// flash, and it grows out of it, white at first, with a heart. The game already has the new one; this only shows it
enum : uint8_t { LVM_NONE = 0, LVM_SEND, LVM_SWAP, LVM_RAISE };
static uint8_t lvMoment = LVM_NONE;
static uint32_t lvMomentT = 0;
static int16_t lvOutDex = 0;
static bool lvOutShiny = false;
static uint16_t lvOutLevel = 0;
static char lvOutName[16] = "";
static PmdMon lvOutPmd;  // the one going to the Pokedex, while it's caught
#define LV_FLY_MS 650
#define LV_HIT_MS 600
#define LV_DROP_MS 400
#define LV_SHAKE_MS 400
#define LV_TIP_DEG 22
#define LV_SEND_MS 5200   // SEND's catch (three shakes) and its panel
// A swap's, and a raise's: the one with you caught (one shake: it clicks shut at 2050), the ball resting shut a second with
// its shine, then gone into the Pokedex; then the new one's ball, thrown in from the left side (Fedor: "give a second
// between the old pokeball closing ... before the new one gets thrown. Then have another ball bring out the new one
// from a different side"), and the new one out of it
#define LV_SWAP_MS 8050
#define LV_SWAP_GONE 3150  // (the shine over: the ball shrinks away into the Pokedex)
#define LV_SWAP_THROW 3450
#define LV_SWAP_LAND 4150
#define LV_SWAP_OPEN 4350
#define LV_SWAP_OUT 5050
bool lvMomentOn() { return lvMoment != LVM_NONE; }
static int32_t lvMomentHeld = -1;  // a computer's test copy: the moment held at this time (the console's LVMT), for stills
void lvMomentHold(int32_t t) { lvMomentHeld = t; }

// a Pokemon at (cx, feet), s times its pixels times g, its colours pulled amt/256 toward tint, blended in by a (as
// v2PmdAway(), which it follows)
static void lvPmdTint(PmdMon &m, uint8_t act, int cx, int feet, int s, float g, uint32_t t, Rgb tint, int amt, int a) {
  if (!m.has(act)) act = PMD_IDLE;
  const PmdAct &pa = m.acts[act];
  float sc = s * g;
  if (!pa.frames || sc <= 0.05f || a <= 0) return;
  uint8_t fi = pmdFrameAt(pa, t, true);
  const uint8_t *fr = pa.data + (uint32_t)fi * pa.w * pa.h;
  uint16_t *fb = (uint16_t *)gfx->getFramebuffer();
  const uint16_t tc = sc565(tint);
  int base = pa.base ? pa.base : pa.h;
  int x0 = SNAP2(cx - (int)(pa.w * sc / 2)), y0 = SNAP2(feet - (int)(base * sc));
  int w = (int)(pa.w * sc + 0.5f), h = (int)(pa.h * sc + 0.5f);
  for (int r = 0; r < h; r++) {
    int y = y0 + r, sr = (int)((r + 0.5f) / sc);
    if (y < 0 || y >= V2_W || sr >= pa.h) continue;
    const uint8_t *row = fr + sr * pa.w;
    for (int c = 0; c < w; c++) {
      int x = x0 + c, sx = (int)((c + 0.5f) / sc);
      if (x < 0 || x >= V2_W || sx >= pa.w || row[sx] == 0xFF) continue;
      uint16_t col = amt > 0 ? v2Blend(m.pal[row[sx]], tc, amt) : m.pal[row[sx]];
      uint16_t &px = fb[y * V2_W + x];
      px = a >= 256 ? col : v2Blend(px, col, a);
    }
  }
}
static int lvPmdH(PmdMon &m, int s) {  // its height on screen at scale s, feet to the top of what it draws
  const PmdAct &a = m.acts[PMD_IDLE];
  return ((a.base ? a.base : a.h) - a.top) * s;
}
static void lvBall(int s, float deg, float cx, float cy) {
  drawMapTurned(SPR_HOME_BALL, HOME_ICON_N, s, deg, cx, cy, HOME_ICON_N / 2.0f, HOME_ICON_N / 2.0f);
}
// a white flash where a ball opens: rings spreading out, then short rays
static void lvOpenFlash(int cx, int cy, uint32_t t) {
  if (t < 400) {
    int rr = 14 + (int)(t * 0.18f);
    for (int i = 0; i < 3; i++) gfx->drawCircle(cx, cy, rr + i, UI_WHITE);
    gfx->fillCircle(cx, cy, 16 - (int)(t / 40), UI_WHITE);
  }
  if (t < 700) {
    float k = t / 700.0f, len = 30 * sinf(k * 3.14159f), st = 20 + 30 * k;
    for (int i = 0; i < 8; i++) {
      float an = i * 6.28318f / 8;
      int x0 = cx + (int)(cosf(an) * st), y0 = cy + (int)(sinf(an) * st);
      int x1 = cx + (int)(cosf(an) * (st + len)), y1 = cy + (int)(sinf(an) * (st + len));
      gfx->drawLine(x0, y0, x1, y1, UI_WHITE);
      gfx->drawLine(x0 + 1, y0, x1 + 1, y1, UI_WHITE);
    }
  }
}
// the catch of m, standing at (cx, ground) at scale s0, t ms in; shakes: how many. It returns when it clicked shut, and
// where the ball sits after it lands (its middle)
static uint32_t lvCatchInto(PmdMon &m, int cx, int ground, int s0, uint32_t t, int shakes, int &ballY) {
  const uint32_t hit = LV_FLY_MS + LV_HIT_MS, land = hit + LV_DROP_MS, click = land + shakes * LV_SHAKE_MS;
  int h = m.loaded ? lvPmdH(m, s0) : 60, midY = ground - h / 2;
  ballY = ground - 27;  // (3 x its 18 pixels: its middle, standing on the ground)
  if (t < LV_FLY_MS) {  // it stands there; the ball flies in from you, up and over, spinning
    if (m.loaded) {
      v2PetShadow(cx, ground - 4, 6 + 9 * s0);
      gPmdForceScale = s0;
      drawPmdActM(m, PMD_IDLE, cx, ground, t, true, false, s0);
      gPmdForceScale = 0;
    }
    float k = t / (float)LV_FLY_MS;
    float bx = CX + 70 + (cx - CX - 70) * k, by = 470 + (midY - 470) * k - 110 * sinf(k * 3.14159f);
    lvBall(k < 0.5f ? 3 : 2, t * 0.9f, bx, by);
  } else if (t < hit) {  // the hit: it turns red and is pulled into the ball, which hangs where it hit
    float k = (t - LV_FLY_MS) / (float)LV_HIT_MS, g = 1 - k * 0.94f;
    int feet = (int)(ground + (midY + h * g / 2 - ground) * k);
    v2PetShadow(cx, ground - 4, (int)((6 + 9 * s0) * g));
    if (m.loaded)
      lvPmdTint(m, PMD_IDLE, cx, feet, s0, g, t, 0xF04848, k < 0.3f ? (int)(k / 0.3f * 230) : 230,
                k > 0.85f ? (int)((1 - k) / 0.15f * 256) : 256);
    if (k < 0.35f) {  // a flash as it hits
      int rr = 18 + (int)(k * 90);
      gfx->drawCircle(cx, midY, rr, UI_WHITE);
      gfx->drawCircle(cx, midY, rr + 1, UI_WHITE);
    }
    lvBall(2, 0, cx, midY - 4 * sinf(k * 3.14159f));
  } else if (t < land) {  // it drops to the ground, with a little bounce
    float k = (t - hit) / (float)LV_DROP_MS, y;
    if (k < 0.75f) y = midY + (ballY - midY) * (k / 0.75f) * (k / 0.75f);
    else y = ballY - 8 * sinf((k - 0.75f) * 4 * 3.14159f);
    v2PetShadow(cx, ground - 2, 8 + (int)(12 * k));
    lvBall(k < 0.5f ? 2 : 3, 0, cx, y);
  } else if (t < click) {  // it shakes: tipping over to one side on each count
    uint32_t u = t - land, in = u % LV_SHAKE_MS;
    float k = in < 300 ? sinf(in * 3.14159f / 300) : 0;
    int side = (u / LV_SHAKE_MS) % 2 ? 1 : -1;
    v2PetShadow(cx, ground - 2, 20);
    drawMapTurned(SPR_HOME_BALL, HOME_ICON_N, 3, side * LV_TIP_DEG * k, cx + side * 9 * k, ground - 3, HOME_ICON_N / 2.0f,
                  HOME_ICON_N - 1);
  } else {  // click: shut, with the catch's shine
    v2PetShadow(cx, ground - 2, 20);
    drawCatchShine(cx, ballY, t - click);
    lvBall(3, 0, cx, ballY);
  }
  return click;
}
// a panel over the bottom of the scene: its first line in ink, the rest muted, wrapped
static void lvMomentPanel(const char *a, const char *b) {
  setSize(2);
  int n = drawWrappedAt(b, 2, 270, CX, 0, 22, false);
  int y1 = 380, y0 = y1 - 40 - 22 * n - (n > 1 ? 0 : 4);
  v2Panel(84, y0, 382, y1, 12);
  lvLines(a, y0 + 14, UI_INK);
  lvLines(b, y0 + 38, V2_INK_MUTED);
}
// it starts: the one with you is out (its sprite kept for the catch), the game has the new one already
void lvMomentStart(uint8_t kind, int16_t outDex, bool outShiny, uint16_t outLevel, const char *outName) {
  lvMoment = kind;
  lvMomentT = millis();
  lvOutDex = outDex;
  lvOutShiny = outShiny;
  lvOutLevel = outLevel;
  strncpy(lvOutName, outName, sizeof(lvOutName) - 1);
  lvOutName[sizeof(lvOutName) - 1] = 0;
  lvOutPmd.load(outDex, outShiny);
}
static void lvMomentEnd() {
  lvMoment = LVM_NONE;
  lvOutPmd.unload();
}
// a tap, once its panel is up, skips the rest; before that it waits (true: the tap was the moment's)
bool lvMomentTap() {
  if (!lvMoment) return false;
  uint32_t t = millis() - lvMomentT;
  if (t > (lvMoment == LVM_SEND ? 3400u : (uint32_t)LV_SWAP_OUT + 300)) lvMomentEnd();
  return true;
}
void lvMomentRender() {
  uint32_t t = lvMomentHeld >= 0 ? (uint32_t)lvMomentHeld : millis() - lvMomentT;
  if (t >= (lvMoment == LVM_SEND ? (uint32_t)LV_SEND_MS : (uint32_t)LV_SWAP_MS)) {
    lvMomentEnd();
    return;
  }
  char lv[12], a[64], b[128];
  bool send = lvMoment == LVM_SEND, newOne = !send && t >= LV_SWAP_OPEN;
  int16_t zoneDex = send ? lvOutDex : pet.speciesId >= 1 ? pet.speciesId : lvOutDex;
  v2DrawScene(zoneOf(zoneDex), v2HourTod());
  scScreen();
  int ballY = PET_GROUND - 27, sOld = lvOutPmd.loaded ? pmdScale(lvOutPmd, 4) : 4;
  if (send) {  // SEND: caught, three shakes, and it waits
    uint32_t click = lvCatchInto(lvOutPmd, CX, PET_GROUND, sOld, t, 3, ballY);
    snprintf(lv, sizeof(lv), T(S_LVL_FMT), (unsigned)lvOutLevel);
    v2Header(lvOutName, inkColor(), "", lv);
    if (t > click + 500) {
      snprintf(b, sizeof(b), T(S_LV_WAITS_FMT), (unsigned)lvOutLevel);
      lvMomentPanel(T(S_LV_SENT), b);
    }
    return;
  }
  if (t < LV_SWAP_GONE) {
    lvCatchInto(lvOutPmd, CX, PET_GROUND, sOld, t, 1, ballY);
  } else if (t < LV_SWAP_THROW) {  // the ball shrinks away: into the Pokedex
    float k = (t - LV_SWAP_GONE) / (float)(LV_SWAP_THROW - LV_SWAP_GONE);
    if (k < 0.9f) lvBall(k < 0.5f ? 2 : 1, 0, CX, ballY - 30 * k);
  } else if (t < LV_SWAP_LAND) {  // the new one's ball: thrown in from the left side, up and over, to where yours stood
    float k = (t - LV_SWAP_THROW) / (float)(LV_SWAP_LAND - LV_SWAP_THROW);
    float bx = 14 + (CX - 14) * k, by = 250 + (ballY - 250) * k - 130 * sinf(k * 3.14159f);
    lvBall(k < 0.5f ? 2 : 3, -(float)t * 0.9f, bx, by);  // (spinning the other way: it comes from the left)
  } else if (t < LV_SWAP_OPEN) {  // on the ground, still for a moment
    v2PetShadow(CX, PET_GROUND - 2, 20);
    lvBall(3, 0, CX, ballY);
  }
  if (newOne) {  // it opens: a white flash, and the new one grows out of it, white at first
    uint32_t u = t - LV_SWAP_OPEN;
    if (pmd.loaded) {
      int sNew = pmdScale(pmd, 4);
      if (t < LV_SWAP_OUT) {
        float k = u / (float)(LV_SWAP_OUT - LV_SWAP_OPEN);
        int feet = (int)(ballY + (PET_GROUND - ballY) * k + lvPmdH(pmd, sNew) * (1 - k) * 0.1f);
        lvPmdTint(pmd, PMD_IDLE, CX, feet, sNew, 0.15f + 0.85f * k, t, 0xFFFFFF, (int)(256 * (1 - k)), 256);
      } else {
        v2PetShadow(CX, PET_GROUND - 4, 6 + 9 * sNew);
        gPmdForceScale = sNew;
        drawPmdActM(pmd, PMD_IDLE, CX, PET_GROUND, t, true, false, sNew);
        gPmdForceScale = 0;
        if (t < LV_SWAP_OUT + 1400) {  // glad to be back
          int head = PET_GROUND - lvPmdH(pmd, sNew);
          v2PixHeart(CX - 14, head - 30 - (int)((t - LV_SWAP_OUT) / 60), 4, 0xE85878);
        }
      }
    }
    lvOpenFlash(CX, ballY, u);
    snprintf(lv, sizeof(lv), T(S_LVL_FMT), (unsigned)pet.level());
    v2Header(pet.nick[0] ? pet.nick : dexName(pet.speciesId), inkColor(), "", lv);
  } else {
    snprintf(lv, sizeof(lv), T(S_LVL_FMT), (unsigned)lvOutLevel);
    v2Header(lvOutName, inkColor(), "", lv);
  }
  if (t > LV_SWAP_OUT + 300) {
    snprintf(a, sizeof(a), T(lvMoment == LVM_RAISE ? S_LV_MEET_FMT : S_LV_IS_BACK_FMT),
             lvMoment == LVM_RAISE ? dexName(pet.speciesId) : (pet.nick[0] ? pet.nick : dexName(pet.speciesId)));
    snprintf(b, sizeof(b), T(S_LV_IN_DEX_FMT), lvOutName, (unsigned)lvOutLevel);
    lvMomentPanel(a, b);
  }
}

// SWAP or RAISE, YES: to the home, for the catch and the new one out of its ball
static void lvChampClose();
static void galleryCloseAll() {
  lvChampClose();
  lvEntryReset();
  galleryOpen = false;
  galleryDetail = 0;
  galleryUnload();
  dexGridUnload();
}
static bool lvDoSwapOrRaise(int16_t dex, bool shiny, bool swap) {
  int16_t outDex = pet.speciesId;
  bool outShiny = pet.shiny;
  uint16_t outLevel = pet.level();
  char outName[16];
  snprintf(outName, sizeof(outName), "%s", pet.nick[0] ? pet.nick : dexName(outDex));
  if (!(swap ? pet.swapTo(dex, shiny) : pet.raiseNew(dex, shiny))) return false;
  galleryCloseAll();
  lvMomentStart(swap ? LVM_SWAP : LVM_RAISE, outDex, outShiny, outLevel, outName);
  return true;
}
// the hold's SEND (the first 3 days): caught into a ball, then the pick
bool lvSend() {
  int16_t outDex = pet.speciesId;
  bool outShiny = pet.shiny;
  uint16_t outLevel = pet.level();
  char outName[16];
  snprintf(outName, sizeof(outName), "%s", pet.nick[0] ? pet.nick : dexName(outDex));
  if (!pet.sendToDex()) return false;
  lvMomentStart(LVM_SEND, outDex, outShiny, outLevel, outName);
  return true;
}

// an entry's taps (true: taken): its question's YES and BACK (and anywhere off it: back), a form's button
bool lvEntryTap(int16_t dex, int16_t x, int16_t y) {
  if (lvAsk) {
    if (lvAskDex == dex && lvIn(x, y, 112, 356, 226, 392)) {
      sfxPlay(SFX_TAP);
      uint8_t i = lvAsk - 1;
      lvAsk = 0;
      lvDoSwapOrRaise(dex, lvBtnShiny[i], lvBtnKind[i] == LVB_SWAP);
      return true;
    }
    if (!lvIn(x, y, V2_CARD_X0 + 8, 248, V2_CARD_X1 - 8, 406) || lvIn(x, y, 240, 356, 354, 392)) {
      sfxPlay(SFX_TAP);
      lvAsk = 0;
    }
    return true;
  }
  for (int i = 0; i < 2; i++) {
    if (!lvBtnKind[i]) continue;
    const int16_t *b = lvBtnBox[i];
    if (lvIn(x, y, b[0], b[1], b[2], b[3])) {
      sfxPlay(SFX_TAP);
      lvAsk = i + 1;
      lvAskDex = dex;
      return true;
    }
  }
  return false;
}

// ===================================================================== the Lv 100 Club's pages
// The Pokedex's pages after its 17 (page 18 on): your Pokemon raised to 100 (one under 100 waits in the Pokedex with its
// level on a tag), as each was kept (its form, shiny, stars), under the club's gold board instead of the Pokedex's. The
// one with you has a pink heart in its corner. Tap one for its card
static int16_t lvChamp = 0;  // a champion's card open (its dex), and its form
static bool lvChampShiny = false;
static bool lvChampAsk = false;  // its SWAP's question up
bool lvChampOpen() { return lvChamp != 0; }
static void lvClubCell(int16_t dex, bool shiny, int x, int y, int cell) {
  int cx = x + cell / 2, cy = y + cell / 2;
  if (const uint8_t *t = thumbs.getForm(dex, shiny))
    drawThumbFit(t, cx, cy, cell - 6, cell - 4, DEXG_SPRITE_S, false, DEXG_STARS_H / 2, nullptr);
  lvLitStars(cx, y + cell - DEXG_STAR_R - 3, DEXG_STAR_R, lvFormStars(dex, shiny));
  if (shiny) drawSparkle(x + cell - 12, y + 12, 8);
  if (pet.withYou(dex, shiny)) v2LifeHeart(x + 14, y + 13, true, C565(0xf0, 0x8a, 0xa4), C565(0xc8, 0x5a, 0x78));
}
void lvClubGrid(int page) {
  v2MenuBackdrop();
  char t[48];
  char cap[32];
  snprintf(t, sizeof(t), "%s  %u", v2Caps(T(S_LV_CLUB), cap, sizeof(cap)), (unsigned)pet.clubCount());
  lvGoldSign(t);
  v2Panel(DEXG_X - 6, DEXG_Y - 6, DEXG_X + 3 * DEXG_CELL + 6, DEXG_Y + 3 * DEXG_CELL + 6, 10);
  int first = (page - DEX_PAGES) * DEXG_PAGE;
  for (int i = 0; i < DEXG_PAGE; i++) {
    bool sh;
    int16_t d = pet.clubAt(first + i, sh);
    if (!d) break;
    lvClubCell(d, sh, DEXG_X + (i % DEXG_COLS) * DEXG_CELL, DEXG_Y + (i / DEXG_COLS) * DEXG_CELL, DEXG_CELL);
  }
  drawDexGridPage(page, lvDexPages(), DEXG_PAGE_Y);
  drawPageArrows(page, lvDexPages(), PAGE_ARROW_Y);
  drawCloseButtonAt(LV_CLOSE_Y);  // (the Pokedex grid's own X)
}
// a square of the club's page tapped: its card (true: taken)
bool lvClubTap(int page, int16_t x, int16_t y) {
  int i = dexGridAt(x, y, DEXG_X, DEXG_Y, DEXG_CELL);
  if (i < 0) return false;
  bool sh;
  int16_t d = pet.clubAt((page - DEX_PAGES) * DEXG_PAGE + i, sh);
  if (!d) return false;
  sfxPlay(SFX_TAP);
  lvChamp = d;
  lvChampShiny = sh;
  lvChampAsk = false;
  galleryPmd.load(d, sh);
  galleryShinyPmd.unload();
  return true;
}
static void lvChampClose() {
  lvChamp = 0;
  lvChampAsk = false;
  galleryUnload();
}
// the Pokedex opened: its grid, no card or question left from before
void lvGalleryReset() {
  galleryPage = 0;
  lvChamp = 0;
  lvChampAsk = false;
  lvEntryReset();
}
// A champion's card: its name on the club's gold board, the species and Lv.100 under it, it on the rug with its marks,
// what it brings back (its training), and SWAP (not on the one with you). asking: its question instead
void lvChampCard() {
  const int16_t d = lvChamp;
  const bool sh = lvChampShiny;
  v2MenuBackdrop();
  char sub[40], lv[12];
  snprintf(lv, sizeof(lv), T(S_LVL_FMT), (unsigned)LEVEL_MAX);
  snprintf(sub, sizeof(sub), "%s %s", dexName(d), lv);
  lvGoldBoard(lvFormName(d, sh), sub);
  const int feet = 186;
  if (galleryPmd.loaded) {
    uint8_t s = pmdFitScaleAll(galleryPmd, PMD_IDLE, 200, feet - 96, 4);
    v2PetShadow(CX, feet - 4, 40);
    gPmdForceScale = s;
    drawPmdActM(galleryPmd, PMD_IDLE, CX, feet, millis(), true, false, s);
    gPmdForceScale = 0;
  }
  lvMarksRow(CX, 208, sh, lvFormStars(d, sh), LEVEL_MAX, LV_STAR_R, 2);
  bool with = pet.withYou(d, sh);
  const KeptMon *k = pet.keptAt(pet.keptFind(d, sh));
  uint8_t ta = with ? pet.trAtk : k ? k->trAtk : 0, td = with ? pet.trDef : k ? k->trDef : 0, tp = with ? pet.trSpe : k ? k->trSpe : 0;
  if (lvChampAsk && !with && k) {
    lvQuestion(d, sh, true, 226, 390);
    return;
  }
  lvChampAsk = false;
  v2Panel(V2_CARD_X0, 230, V2_CARD_X1, 318, 10);
  int labW = v2LabW(T(S_STAT_ATK), T(S_STAT_DEF), T(S_STAT_SPE), T(S_STAT_WGT));
  v2StatRow(244, T(S_STAT_ATK), ta, 100, V2_STAT_COL[0], labW, false, ta >= 100);
  v2StatRow(268, T(S_STAT_DEF), td, 100, V2_STAT_COL[1], labW, false, td >= 100);
  v2StatRow(292, T(S_STAT_SPE), tp, 100, V2_STAT_COL[2], labW, false, tp >= 100);
  if (!with && pet.canSwapTo(d, sh)) lvBtn(CX - 97, 334, CX + 97, 376, S_LV_SWAP_BTN, LV_GREEN, 3);
  v2CloseX();
}
// its taps: SWAP, its question (YES: to the home), the X or anywhere else: back to the club's page (true: taken)
bool lvChampTap(int16_t x, int16_t y) {
  if (!lvChamp) return false;
  if (lvChampAsk) {
    if (lvIn(x, y, 112, 340, 226, 376)) {
      sfxPlay(SFX_TAP);
      int16_t d = lvChamp;
      bool sh = lvChampShiny;
      lvChampAsk = false;
      lvDoSwapOrRaise(d, sh, true);
      return true;
    }
    if (!lvIn(x, y, V2_CARD_X0 + 8, 226, V2_CARD_X1 - 8, 390) || lvIn(x, y, 240, 340, 354, 376)) {
      sfxPlay(SFX_TAP);
      lvChampAsk = false;
    }
    return true;
  }
  if (!pet.withYou(lvChamp, lvChampShiny) && pet.canSwapTo(lvChamp, lvChampShiny) && lvIn(x, y, CX - 97, 334, CX + 97, 376)) {
    sfxPlay(SFX_TAP);
    lvChampAsk = true;
    return true;
  }
  sfxPlay(SFX_TAP);
  lvChampClose();
  return true;
}

// ===================================================================== the message, at 3 days old
// Fedor (round 9): "You would only be able to see those buttons once their original starter Pokemon reaches a certain
// level. Once they reach a certain level, they should get a whole message ... kind of like the rules to the game, and
// it should explain briefly." Round 10: at 72 hours, and "there can be a button that says next and it takes you to a
// second message that says you can keep raising to 100 to reach lv 100 club or switch now and give an option for keep
// or pick new". On the home, the game dimmed under it as under a game's how-to card, once a celebration is over:
// page 1, how it works (NEXT); page 2, the choice: KEEP (it stays with you) or PICK NEW (the Pokedex opens, where
// RAISE is). It waits, whole, for an answer (pet.lvMsg is saved: a restart shows it again)
static uint8_t lvCardPage = 0;  // 0: not up; 1 how it works; 2 keep or pick new
bool lvCardUp() { return lvCardPage != 0; }
// the home has room for it: nothing else being shown or asked
void lvCardCheck(bool homeFree) {
  if (!lvCardPage && pet.lvMsg && homeFree && !pet.isEgg() && !pet.ceremony && !pet.evolving() && !pet.showMedal() &&
      !pet.showMilestone() && !lvMoment)
    lvCardPage = 1;
}
#define LV_CARD_BTN_Y0 (CY + 79)
#define LV_CARD_BTN_Y1 (CY + 125)
void lvCardDraw() {
  if (!lvCardPage) return;
  v2DimFrame(V2_CARD_DIM);
  const int cy = CY;
  char b[160], cap[32];
  setSize(2);
  if (lvCardPage == 1) v2Sign(v2Caps(T(S_LV_HOW), cap, sizeof(cap)), cy - 170);
  else lvGoldSign(v2Caps(T(S_LV_CLUB), cap, sizeof(cap)), cy - 170);
  v2Panel(86, cy - 128, 380, cy + 140, 12);
  const char *name = pet.nick[0] ? pet.nick : dexName(pet.speciesId);
  if (lvCardPage == 1) {  // what's new, the two buttons as they look and what each does
    snprintf(b, sizeof(b), T(S_LV_DAYS_FMT), name);
    // (a long name puts "is 3 days old!" on a line of its own: the lines close up a little to keep clear of NEXT)
    int n = drawWrappedAt(b, 2, 276, CX, 0, 22, false) + drawWrappedAt(T(S_LV_NOW), 2, 276, CX, 0, 22, false) +
            drawWrappedAt(T(S_LV_KEEPS), 2, 270, CX, 0, 22, false);
    const int lh = n > 4 ? 20 : 22, step = n > 4 ? 34 : 38;
    int y = lvLines(b, cy - 112, UI_INK, 276, lh);
    y = lvLines(T(S_LV_NOW), y + (n > 4 ? 0 : 4), V2_INK_MUTED, 276, lh) + (n > 4 ? 4 : 8);
    char r1[24], r2[24];
    v2Caps(T(S_LV_RAISE_BTN), r1, sizeof(r1));
    v2Caps(T(S_LV_SWAP_BTN), r2, sizeof(r2));
    const char *btn[2] = { r1, r2 }, *what[2] = { T(S_LV_RAISE_WHAT), T(S_LV_SWAP_WHAT) };
    int bw = max(textW(r1, 2), textW(r2, 2)) + 22, gap = 8;
    int textMax = max(textW(what[0], 2), textW(what[1], 2));
    int x0 = CX - (bw + gap + textMax) / 2;
    if (x0 < 98) x0 = 98;
    for (int i = 0; i < 2; i++) {
      int ry = y + i * step;
      v2LabelButton(x0, ry, x0 + bw, ry + 28, btn[i], LV_GREEN);
      gfx->setTextColor(UI_INK);
      setSize(2);
      setCur(x0 + bw + gap, ry + 6);
      printT(what[i]);
    }
    lvLines(T(S_LV_KEEPS), y + 2 * step + (n > 4 ? 2 : 6), V2_INK_MUTED, 270, lh);
    lvBtn(CX - 117, LV_CARD_BTN_Y0, CX + 117, LV_CARD_BTN_Y1, S_LV_NEXT, LV_GREEN);
    return;
  }
  // the choice: it with its marks (its level on a grey tag), keep raising it for the club, or pick a new one now
  const int feet = cy - 62;
  if (pmd.loaded) {
    uint8_t k = pmdFitScaleAll(pmd, PMD_IDLE, 160, 70, 3);
    gPmdForceScale = k;
    drawPmdActM(pmd, PMD_IDLE, CX, feet, millis(), true, false, k);
    gPmdForceScale = 0;
  }
  lvMarksRow(CX, feet + 18, pet.shiny, pet.petStars(), pet.level(), LV_STAR_R, 2);
  snprintf(b, sizeof(b), T(S_LV_KEEP_FMT), name);
  int n = drawWrappedAt(b, 2, 276, CX, 0, 22, false) + drawWrappedAt(T(S_LV_KEEP_REST), 2, 270, CX, 0, 22, false);
  const int lh = n > 4 ? 20 : 22;
  int y = lvLines(b, n > 4 ? cy - 26 : cy - 20, UI_INK, 276, n > 4 ? lh : 24);
  lvLines(T(S_LV_KEEP_REST), y, V2_INK_MUTED, 270, lh);
  lvBtn(CX - 117, LV_CARD_BTN_Y0, CX - 5, LV_CARD_BTN_Y1, S_KEEP_BTN, LV_GREEN);
  lvBtn(CX + 5, LV_CARD_BTN_Y0, CX + 117, LV_CARD_BTN_Y1, S_LV_PICK_NEW, LV_BLUE);
}
// its taps: NEXT, then KEEP or PICK NEW; anywhere else does nothing (it waits for an answer)
void lvCardTap(int16_t x, int16_t y) {
  if (lvCardPage == 1) {
    if (lvIn(x, y, CX - 117, LV_CARD_BTN_Y0, CX + 117, LV_CARD_BTN_Y1)) {
      sfxPlay(SFX_TAP);
      lvCardPage = 2;
    }
    return;
  }
  bool keep = lvIn(x, y, CX - 117, LV_CARD_BTN_Y0, CX - 5, LV_CARD_BTN_Y1);
  bool pick = lvIn(x, y, CX + 5, LV_CARD_BTN_Y0, CX + 117, LV_CARD_BTN_Y1);
  if (!keep && !pick) return;
  sfxPlay(SFX_TAP);
  lvCardPage = 0;
  pet.lvMsgSeen();
  if (pick) {  // the Pokedex, where RAISE is
    galleryOpen = true;
    galleryPage = 0;
    galleryDetail = 0;
    galleryDirty = true;
    lvGalleryReset();
  }
}

// ===================================================================== the hold
// Before the 3 days, holding your Pokemon asks to send it to the Pokedex (Fedor: "they would go to the pokedex and youd
// pick another starter"): "Send CHARMANDER to your Pokedex? It keeps its level. Then pick a new one." SEND in the
// Pokedex's blue, KEEP. After them holding asks nothing: the Pokedex's SWAP and RAISE do it (only EVOLVE's box, while
// it can). Drawn over the home in place of the release question it was
void lvSendDialog() {
  const int dy = V2_REL_DY;  // (lower while EVOLVE's box is over it)
  dimFrame();
  if (!pet.canSend()) return;
  v2Panel(84, 140 + dy, 382, 330 + dy, 12);
  char q[96];
  snprintf(q, sizeof(q), T(S_LV_SEND_Q_FMT), dexName(pet.speciesId));
  setSize(2);
  lvLines(q, 156 + dy, UI_INK, 270);
  lvLines(T(S_LV_SEND_WARN), 208 + dy, V2_INK_MUTED, 270);
  lvBtn(V2_REL_X0, V2_REL_Y0, V2_REL_X1, V2_REL_Y1, S_LV_SEND_BTN, LV_BLUE);
  lvBtn(V2_KEEP_X0, V2_REL_Y0, V2_KEEP_X1, V2_REL_Y1, S_KEEP_BTN, LV_GREEN);
}

// Round 13 (Fedor: "I would hide it, if a player chooses to evolve it, then lets have a warning that it would overwrite
// their current Raichu in their pokedex"): evolving into a form that waits. The home's EVOLVE button doesn't come by
// itself (pet.wantEvolveButton()); the hold's EVOLVE asks first: "Evolve SPARKY?", the one that waits as a square of
// the Pokedex (its tag and stars), "Your Lv.100 RAICHU will be replaced." EVOLVE in red, BACK
static bool lvEvoWarn = false;
bool lvEvoWarnUp() { return lvEvoWarn; }
void lvEvoWarnOpen() { lvEvoWarn = true; }
void lvEvoWarnDraw() {
  if (!lvEvoWarn) return;
  if (!pet.canEvolveNow() || !pet.evolveReplaces()) {  // (it fell asleep, got hungry...)
    lvEvoWarn = false;
    return;
  }
  dimFrame();
  v2Panel(84, 96, 382, 344, 12);
  char q[64];
  snprintf(q, sizeof(q), T(S_LV_EVOLVE_Q_FMT), pet.nick[0] ? pet.nick : dexName(pet.speciesId));
  setSize(2);
  lvLines(q, 112, UI_INK, 270);
  const int16_t next = pet.evolveTarget();
  const int cell = DEXG_CELL, x = CX - cell / 2, y = 134;
  const KeptMon *k = pet.keptAt(pet.keptFind(next, pet.shiny));
  if (const uint8_t *t = thumbs.getForm(next, pet.shiny))
    drawThumbFit(t, CX, y + cell / 2, cell - 6, cell - 4, DEXG_SPRITE_S, false, DEXG_STARS_H / 2, nullptr);
  if (k) {
    lvLitStars(CX, y + cell - DEXG_STAR_R - 3, DEXG_STAR_R, k->stars());
    lvLevelTag(x + 2, y + 2, 2, k->level());
  }
  if (pet.shiny) drawSparkle(x + cell - 12, y + 12, 8);
  char a[64];
  snprintf(a, sizeof(a), T(S_LV_REPLACED_FMT), (unsigned)(k ? k->level() : 1), dexName(next));
  int yy = lvLines(a, y + cell + 8, C565(0xd0, 0x3a, 0x2a), 280);
  lvLines(T(S_LV_REPLACED), yy, V2_INK_MUTED, 280);
  lvBtn(V2_REL_X0, 284, V2_REL_X1, 326, S_LV_EVOLVE_BTN, LV_RED);
  lvBtn(V2_KEEP_X0, 284, V2_KEEP_X1, 326, S_BACK_BTN, LV_GREYB);
}
// EVOLVE: evolves, replacing the one that waits (true: it did); BACK or anywhere else: no
bool lvEvoWarnTap(int16_t x, int16_t y) {
  lvEvoWarn = false;
  if (!lvIn(x, y, V2_REL_X0, 284, V2_REL_X1, 326)) return false;
  return true;
}

// ===================================================================== the pick
// After SEND (and a runaway), "Choose your Pokemon": the ones that wait first, each with its level tag (gold 100, grey
// under it) and its stars; then the four starters (until one of yours is 3 days old) or the first forms caught, as
// before. Choosing one that waits brings it back at its level ("Back at Lv.23.")
void lvPickTag(int16_t dex, bool shiny, int x, int y) {
  if (const KeptMon *k = pet.keptAt(pet.keptFind(dex, shiny))) lvLevelTag(x + 2, y + 2, 2, k->level());
}
uint8_t lvPickStars(int16_t dex, bool shiny) {
  if (const KeptMon *k = pet.keptAt(pet.keptFind(dex, shiny))) return k->stars();
  return pet.starsOf(dex, shiny);
}
// the pick's question's line under "Choose SPARKY?": back at its level, or a new one from Lv 1
const char *lvPickLine(int16_t dex, bool shiny, char *buf, size_t n) {
  if (const KeptMon *k = pet.keptAt(pet.keptFind(dex, shiny))) snprintf(buf, n, T(S_LV_BACK_AT_FMT), (unsigned)k->level());
  else snprintf(buf, n, "%s", T(S_LV_STARTS));
  return buf;
}
const char *lvPickName(int16_t dex, bool shiny) {
  if (const KeptMon *k = pet.keptAt(pet.keptFind(dex, shiny))) return k->nick[0] ? k->nick : dexName(dex);
  return dexName(dex);
}
// one that waits at 100: its page's board is gold, its species and level under it (true: drawn)
bool lvPickBoard(int16_t dex, bool shiny) {
  const KeptMon *k = pet.keptAt(pet.keptFind(dex, shiny));
  if (!k || k->level() < LEVEL_MAX) return false;
  char sub[40], lv[12];
  snprintf(lv, sizeof(lv), T(S_LVL_FMT), (unsigned)LEVEL_MAX);
  snprintf(sub, sizeof(sub), "%s %s", dexName(dex), lv);
  lvGoldBoard(lvPickName(dex, shiny), sub);
  return true;
}
