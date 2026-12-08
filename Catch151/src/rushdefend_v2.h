// V2: Rush Defend, drawn: the game from rushdefend.h's state (rdDraw()). Seen from higher up: the tall grass along the
// top where the wild ones come out, a sandstone hill down the left, a lake down the right, a low lip of land near the
// bottom that they mustn't cross, and yours walking along the bottom with its back to you. Each piece is the one Fedor
// picked from the mockups (the shared notes' wave-defend/: round 2's take 2, round 3's wider field, round 6's lip).
// scene_v2.h includes this after picsnap_v2.h; it paints with scene_v2.h's painters (scRect, scSprite, scOval...)
// and fishing_v2.h's (fsSay, fsBlend, fsSq, fsCircle, fsRimGlow).
//
// What never changes (the field, the hill, the lake, the lip, the dashed reach line) is painted once into a picture of
// the screen (rdPic, 434 KB of PSRAM, kept like Pinball's); each frame starts from it. Every Pokemon is drawn at one
// scale, 2 (Fedor: "the actual size it is compared to the rest"), but yours no taller than RD_ME_TALL (Fedor: "half
// size" for an Onix or a Gyarados, so it doesn't hide the field).

static void fxPiece(uint8_t ty, int x, int y, int i, float k);  // (the battle's, further on in the sketch)
static void fxBurst(uint8_t ty, int cx, int cy, float k);

#define RD_SC 2              // every Pokemon's scale
#define RD_ME_TALL 64        // yours no taller than this (px)
#define RD_INK 0x1B1B25
#define RD_WATER 72          // how far in the lake's bank comes from the right edge
#define RD_ROCK 100          // ...and the hill's foot from the left

// ===================================================================== the scene, painted once
static uint16_t *rdPic = nullptr;
static bool rdPicDone = false;
// how far in from its side a side's edge comes at y, on the 4 px grid: about base, wandering
static int rdEdge(int y, int base, float ph) {
  return (base + (int)(9 * sinf(y * 0.026f + ph) + 5 * sinf(y * 0.067f + 1.3f + ph))) / 4 * 4;
}
static int rdLakeX(int y) { return 464 - rdEdge(y, RD_WATER, 2.2f); }  // the lake's bank at y
static int rdLipY(int x) { return (RD_LINE_Y + 4 + (int)(4 * sinf(x * 0.027f + 0.5f) + 2 * sinf(x * 0.09f))) / 4 * 4; }

// the lake down the right: deep, shallow, a sandy bank with a lit lip, the grass darker under it; wave crests, specks,
// lily pads with a pink flower on some
static void rdLake() {
  const Rgb deep = 0x3A86CC, shal = 0x58A8E4, sand = 0xE2C88A, sandLit = 0xF2DCA4, lip = 0x5F9E3E;
  for (int y = 0; y < V2_W; y += 4) {
    int e = rdEdge(y, RD_WATER, 2.2f);
    for (int m = 0; m <= e + 4; m += 4) {
      int d = e - m;
      Rgb c = d < 0 ? lip : d < 4 ? sandLit : d < 12 ? sand : d < 28 ? shal : d < 36 ? (((m / 4 + y / 4) % 2) ? shal : deep) : deep;
      scCell(464 - m, y, c);
    }
  }
  static const int16_t crest[5][3] = { { 0, 4, 0 }, { 4, 0, 1 }, { 8, 0, 1 }, { 12, 0, 1 }, { 16, 4, 0 } };
  static const int16_t CR[9][2] = { { 12, 92 }, { 40, 140 }, { 8, 200 }, { 36, 252 }, { 16, 304 }, { 44, 352 },
                                    { 8, 404 }, { 28, 60 }, { 52, 196 } };
  for (auto &c : CR) {
    if (c[0] + 20 > rdEdge(c[1], RD_WATER, 2.2f) - 14) continue;
    for (auto &d : crest) scCell(464 - c[0] - (16 - d[0]), c[1] + d[1], d[2] ? 0xBFE6F5 : 0x8FCBEF);
  }
  static const int16_t SP[8][2] = { { 24, 120 }, { 60, 168 }, { 20, 228 }, { 56, 284 }, { 32, 332 }, { 64, 388 },
                                    { 28, 440 }, { 48, 72 } };
  for (auto &s : SP)
    if (s[0] < rdEdge(s[1], RD_WATER, 2.2f) - 16) scCell(464 - s[0], s[1], 0x8FCBEF);
  static const int16_t LP[4][3] = { { 36, 176, 1 }, { 20, 268, 0 }, { 44, 336, 1 }, { 28, 116, 0 } };
  for (auto &l : LP) {
    int x = 464 - l[0] - 20;
    scOval(scE(x, l[1], x + 22, l[1] + 14), 0x58B868, 0x7CCB6A, 0x3C8A4C);
    scCell(x + 8, l[1] + 4, 0x3F8A4C);
    if (l[2]) {
      scCell(x + 12, l[1] + 2, 0xF08AA4);
      scCell(x + 8, l[1] + 2, 0xFFFFFF);
    }
  }
}

// one rock mass of the hill: a lit top over a cliff face toward you with seams down it, its shadow under it
struct RdMass { int16_t m, y, rx, ry, face; };
static void rdRock(const RdMass &k, const Rgb *c) {  // c: top, lit, face, seam, edge, pebble
  const int cx = k.m;
  for (int y = (k.y - k.ry - 4) / 4 * 4; y < k.y + k.ry + k.face + 12; y += 4)
    for (int x = (cx - k.rx - 4) / 4 * 4; x < cx + k.rx + 4; x += 4) {
      if (y < 0 || y >= V2_W || x < 0 || x >= V2_W) continue;
      float dx = (x + 2 - cx) / (float)k.rx;
      if (dx * dx >= 1) continue;
      float h = k.ry * sqrtf(1 - dx * dx);
      int yt = k.y - (int)h, yb = k.y + (int)h, py = y + 2;
      if (py >= yt && py <= yb) {
        Rgb col = py < yt + 6 || (dx < -0.7f && py < k.y) ? c[1] : c[0];
        if (((x / 4) * 13 + (y / 4) * 7) % 23 == 0) col = c[5];
        scCell(x, y, col);
      } else if (py > yb && py <= yb + k.face) {
        Rgb col = c[2];
        if ((x / 4 + (k.m / 4)) % 4 == 0) col = c[3];
        if (dx < -0.78f) col = scMix(c[2], c[1], .35);
        else if (dx > 0.78f) col = c[3];
        if (py > yb + k.face - 5) col = c[4];
        else if (py < yb + 5) col = scMix(c[2], c[0], .4);
        scCell(x, y, col);
      } else if (py > yb + k.face && py <= yb + k.face + 8) {
        fsBlend(x, y, x + 3, y + 3, RD_INK, 70);
      }
    }
}
// the sandstone hill down the left: rock masses piled tall by the screen's edge and lower by the field, drawn back to
// front; a few pines on the tall ones, boulders at its foot
static void rdHill() {
  static const Rgb C[6] = { 0xC89A62, 0xE4BC86, 0x9A6E40, 0x7A5230, 0x4E3420, 0xEED2A0 };
  RdMass M[24];
  int n = 0;
  for (int y = -40; y < 500; y += 76) M[n++] = { 10, (int16_t)y, 48, 30, 52 };
  for (int y = -8; y < 500; y += 76) M[n++] = { (int16_t)(48 + (y / 76) % 2 * 6), (int16_t)y, 34, 20, 30 };
  for (int y = 24; y < 500; y += 76) M[n++] = { (int16_t)(76 + (y / 76) % 2 * 4), (int16_t)y, 20, 12, 16 };
  for (int i = 0; i < n; i++)
    for (int j = i + 1; j < n; j++)
      if (M[j].y + M[j].ry + M[j].face < M[i].y + M[i].ry + M[i].face) {
        RdMass t = M[i];
        M[i] = M[j];
        M[j] = t;
      }
  ScKey pine[5];
  scTreeKeys(pine, SC_DAY, 0x5F9E68, SC_DAY.dark);
  for (int i = 0; i < n; i++) {
    rdRock(M[i], C);
    if (M[i].m == 10 && (M[i].y / 76) % 2 == 0 && M[i].y > 60) scSprite(SPR_V2_PINE, 12, 14 - 15, M[i].y - 34, 3, pine, 5);
  }
  ScKey rock[5];
  scTreeKeys(rock, SC_DAY, C[2], C[4]);
  static const int16_t BO[4][3] = { { 108, 170, 3 }, { 106, 290, 4 }, { 112, 336, 3 }, { 104, 452, 3 } };
  for (auto &b : BO) scSprite(SPR_V2_ROCK, 5, b[0] - 12, b[1] - 5 * b[2], b[2], rock, 5);
}
// the lip: a low rise right across, a lit crest, the short slope toward you a shade darker, tufts and pebbles on top
static void rdLip() {
  const Rgb field = 0x79BD4F, crest = 0xA8DC8C, top = 0x8FCB6A, slope = 0x62A646, slopeD = 0x58993E;
  for (int x = (RD_ROCK - 4) / 4 * 4; x < V2_W; x += 4) {
    int t = rdLipY(x), lx = rdLakeX(t + 8);
    if (x > lx - 4) break;
    scCell(x, t - 8, (x / 4) % 2 ? top : field);
    scCell(x, t - 4, top);
    scCell(x, t, crest);
    scCell(x, t + 4, slope);
    scCell(x, t + 8, slopeD);
    scCell(x, t + 12, slope);
    if ((x / 4) % 2) scCell(x, t + 16, slope);
  }
  const ScKey k[2] = { { 'G', 0x3C7A3A }, { 'g', 0x58B868 } };
  static const int16_t TU[5] = { 132, 196, 262, 318, 356 };
  for (int x : TU) scSprite(SPR_V2_TALLGRASS, 5, x - 18, rdLipY(x) - 12, 3, k, 2);
  static const int16_t PB[6] = { 150, 176, 228, 284, 300, 340 };
  for (int i = 0; i < 6; i++) scCell(PB[i] / 4 * 4, rdLipY(PB[i]) - 4, i % 2 ? 0xB8A890 : 0x9A8A74);
}
static void rdPaintScene() {
  scGradeTod = 0;
  static const Rgb band[8] = { 0x79BD4F, 0x6DB673, 0x79BD4F, 0x6DB673, 0x79BD4F, 0x6DB673, 0x79BD4F, 0x6DB673 };
  static const int16_t bE[9] = { 96, 140, 186, 232, 278, 324, 370, 416, 466 };
  scBands(band, bE, 8, 0, V2_W);
  scRect(0, 0, V2_W, 100, 0x3F8A4C);  // the tall grass along the top, where they come out
  const ScKey k[2] = { { 'G', 0x2F6A3A }, { 'g', 0x58B868 } };
  for (int row = 0; row < 7; row++)
    for (int x = -20 + (row % 2) * 18; x < V2_W; x += 36) scSprite(SPR_V2_TALLGRASS, 5, x, 2 + row * 14, 3, k, 2);
  static const int16_t fl[8][2] = { { 150, 140 }, { 300, 162 }, { 190, 250 }, { 330, 300 }, { 140, 330 },
                                    { 250, 292 }, { 214, 186 }, { 352, 214 } };
  scFlowers(fl, 8, SC_DAY.fl, 3);
  rdHill();
  rdLake();
  const int worn = (RD_ME_Y - 20) / 4 * 4;
  for (int y = worn; y < V2_W; y += 4)  // yours' patch along the bottom, worn lighter
    for (int x = 0; x < V2_W; x += 4) {
      int l = RD_ROCK + 4, r = 464 - rdEdge(y, RD_WATER, 2.2f);
      if (x > l + 4 && x < r - 4 && (y > worn || (x / 4) % 2)) scCell(x, y, 0x8FCB6A);
    }
  rdLip();
}
static bool rdPicsReady() { return rdPic && rdPicDone; }
// the scene into its picture (and onto the screen), or the picture onto the screen
static void rdScene() {
  uint16_t *fb = (uint16_t *)gfx->getFramebuffer();
#ifdef BOARD_WS21
  if (!rdPic) rdPic = ws21FrameAlloc();  // (on whole 64-byte lines: it comes back by DMA, restoreFrom())
#else
  if (!rdPic) rdPic = (uint16_t *)ps_malloc(V2_W * V2_W * sizeof(uint16_t));
#endif
  if (rdPic && rdPicDone) {
#ifdef BOARD_WS21
    gfx->restoreFrom(rdPic);
#else
    memcpy(fb, rdPic, V2_W * V2_W * sizeof(uint16_t));
#endif
    scScreen();
    return;
  }
  scScreen();
  rdPaintScene();
  if (rdPic) {
    memcpy(rdPic, fb, V2_W * V2_W * sizeof(uint16_t));
#ifdef BOARD_WS21
    ws21Writeback();
#endif
    rdPicDone = true;
  }
}
// under the how-to card, before the scene's been painted: the field's colour (painting it held the card's first frame)
static void rdWaiting() {
  scScreen();
  scRect(0, 0, V2_W - 1, V2_W - 1, 0x79BD4F);
}

// ===================================================================== the sprites: the lines in play, the big ones
#define RD_MONS 10
static PmdMon rdMons[RD_MONS];
static int16_t rdMonDex[RD_MONS];
static uint32_t rdMonUsed[RD_MONS];
static uint32_t rdMonTick = 0;
static void rdSpritesFree() {
  for (int i = 0; i < RD_MONS; i++) rdMons[i].unload(), rdMonDex[i] = 0;
}
bool rdNoSprites = false;  // a test copy's RDNOSPRITES: none loads, as when there's no room (each drawn from its thumbnail)
// something in play needs dex's sprite: a line in play, this wave's big one, one on the field
static bool rdSpriteNeeded(const RdState &s, int16_t dex) {
  if (s.waveBigDex == dex) return true;
  for (const RdFoe &e : s.f)
    if (e.on && e.dex == dex) return true;
  for (uint8_t l : s.lines)
    if (RD_LINES[l].basic == dex || RD_LINES[l].evo == dex) return true;
  return false;
}
// let go of every sprite nothing in play needs
static void rdSpritesTrim(const RdState &s) {
  for (int i = 0; i < RD_MONS; i++)
    if (rdMons[i].loaded && !rdSpriteNeeded(s, rdMonDex[i])) rdMons[i].unload(), rdMonDex[i] = 0;
}
// dex's sprite, loaded if it isn't (into an empty slot, or the one used longest ago that nothing in play needs). With no
// room for it (a big one's sheet is up to 970 KB, and the PSRAM's in pieces), every one nothing in play needs goes and
// it's tried again; still not, nullptr, and it's drawn from its thumbnail (rdDraw()). Before, one that didn't load was
// drawn as nothing and never tried again with more room: Fedor's XL (2026-12-06), "a bunch of invisible pokemon I
// couldn't see. They got past in the end. Sometimes my attack was hitting random places"
static uint32_t rdLoadFailT = 0;  // when rdLoadFailDex's last didn't load: not tried again for half a second
static int16_t rdLoadFailDex = 0;
static bool rdLoadWaits(int16_t dex) { return dex == rdLoadFailDex && rdLoadFailT && millis() - rdLoadFailT < 500; }
// one sprite unpacked a frame at most: each is 40 to 150 ms on the XL, and a wave's start unpacked a new line's two and
// its big one in one frame, a stutter of 0.1 to 0.15 s every other wave (measured 2026-12-06; Fedor: "Yes, smooth them
// out"). The rest wait a frame or two, drawn from their thumbnails meanwhile
static uint8_t rdLoadsLeft = 1, rdLoadsNow = 0;
uint8_t rdLoadsMost = 0;  // the most unpacked in one frame (the host test)
static void rdSpritesFrame() { rdLoadsLeft = 1, rdLoadsNow = 0; }
static PmdMon *rdSprite(const RdState &s, int16_t dex) {
  for (int i = 0; i < RD_MONS; i++)
    if (rdMonDex[i] == dex && rdMons[i].loaded) {
      rdMonUsed[i] = ++rdMonTick;
      return &rdMons[i];
    }
  if (rdNoSprites || !rdLoadsLeft || rdLoadWaits(dex)) return nullptr;  // (one that didn't load: not again every frame)
  rdLoadsLeft--;
  if (++rdLoadsNow > rdLoadsMost) rdLoadsMost = rdLoadsNow;
  for (int round = 0; round < 2; round++) {
    int slot = -1;
    for (int i = 0; i < RD_MONS; i++) {
      if (!rdMons[i].loaded) { slot = i; break; }
      if (!rdSpriteNeeded(s, rdMonDex[i]) && (slot < 0 || rdMonUsed[i] < rdMonUsed[slot])) slot = i;
    }
    if (slot >= 0) {
      rdMons[slot].unload();
      rdMonDex[slot] = 0;
      if (rdMons[slot].load((uint8_t)dex)) {
        rdMonDex[slot] = dex;
        rdMonUsed[slot] = ++rdMonTick;
        rdLoadFailT = 0;
        return &rdMons[slot];
      }
    }
    if (round == 0) rdSpritesTrim(s);
  }
  rdLoadFailT = millis() | 1;
  rdLoadFailDex = dex;
#if defined(ARDUINO) && !defined(BOARD_HOST)
  Serial.printf("rushdefend: #%d's sprite didn't load (PSRAM free %u, largest %u): its thumbnail\n", (int)dex,
                (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM), (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_SPIRAM));
#endif
  return nullptr;
}
// the lines in play and the wave's big one, loaded before they come out: the first of them not loaded yet, one a frame
// (rdSprite()), under the how-to card and in play (at a wave's start, the ones nothing needs now go first: rdSpritesTrim())
static void rdSpritesWarmOne(const RdState &s) {
  int16_t want[2 * RD_LINES_ON + 1];
  int n = 0;
  for (uint8_t l : s.lines) want[n++] = RD_LINES[l].basic, want[n++] = RD_LINES[l].evo;
  if (s.waveBigDex) want[n++] = s.waveBigDex;
  for (int i = 0; i < n; i++) {
    bool have = false;
    for (int k = 0; k < RD_MONS; k++) have = have || (rdMonDex[k] == want[i] && rdMons[k].loaded);
    if (!have && !rdLoadWaits(want[i])) {  // (one that didn't load waits: the next one meanwhile)
      rdSprite(s, want[i]);
      return;
    }
  }
}

// a Pokemon at a whole scale, its feet at (cx, feet): a hit's white flash (fl 0..256), blended in by a (256 solid)
static void rdPmd(const PmdMon &m, uint8_t act, int cx, int feet, int sc, uint32_t t, int fl = 0, int a = 256) {
  if (!m.has(act)) act = PMD_IDLE;
  const PmdAct &pa = m.acts[act];
  if (!pa.frames) return;
  uint8_t fi = pmdFrameAt(pa, t, true);
  const uint8_t *fr = pa.data + (uint32_t)fi * pa.w * pa.h;
  int x0 = SNAP2(cx - pa.w * sc / 2), y0 = SNAP2(feet - pmdFrameRise(pa, fi, sc));
  // straight into the screen's pixels: a fillRect a pixel was most of a frame with twenty out (Fedor, waves 9 and 10:
  // "The game seems to start to lag")
  uint16_t *fb = (uint16_t *)gfx->getFramebuffer();
  const uint16_t white = 0xFFFF;
  const bool solid = a >= 256;
  for (int r = 0; r < pa.h; r++) {
    const uint8_t *row = fr + r * pa.w;
    int yy = y0 + r * sc;
    if (yy + sc <= 0 || yy >= V2_W) continue;
    for (int c = 0; c < pa.w; c++) {
      uint8_t k = row[c];
      if (k == 0xFF) continue;
      uint16_t col = m.pal[k];
      if (fl) col = v2Blend(col, white, fl);
      int xx = x0 + c * sc;
      for (int dy = 0; dy < sc; dy++) {
        int py = yy + dy;
        if (py < 0 || py >= V2_W) continue;
        uint16_t *line = fb + py * V2_W;
        for (int dx = 0; dx < sc; dx++) {
          int px = xx + dx;
          if (px >= 0 && px < V2_W) line[px] = solid ? col : v2Blend(line[px], col, a);
        }
      }
    }
  }
}
static int rdTall(const PmdMon &m, uint8_t act, int sc) {
  if (!m.has(act)) act = PMD_IDLE;
  const PmdAct &pa = m.acts[act];
  int base = pa.base ? pa.base : pa.h;
  return (base - pa.top) * sc;
}

// ===================================================================== the berries yours guards
// A stockpile of berries at the bottom, behind yours: what they're rushing for (Fedor, 2026-12-06: "We need to give the
// pokemon a reason why they are rushing over to us. Lets put a stock pile of berries on the bottom of the screen behind
// where your pokemon is. We can call this Berry Defend."). The game's own Razz, Oran and Pinap Berries (Berry Match's
// pieces, its 18 x 18 icons in 2 px cells: 36 px), heaped in the bottom of the round screen; each heart gone, one of them
// got to it and a third of it's gone, from the top down. All of it under yours' feet (RD_ME_Y): its walk along the
// bottom stays clear (Fedor, the first pile reaching up behind it: "That berry pile is under your pokemon. It needs to not
// be in the way. The pokemon should have a clear path to walk left and right."). Centres, the back first (drawn first:
// the front ones over them); the front ones run off the round screen's edge
static const int16_t RD_PILE[][2] = {
  { 135, 424 }, { 163, 424 }, { 191, 424 }, { 219, 424 }, { 247, 424 }, { 275, 424 }, { 303, 424 }, { 331, 424 },  // back
  { 149, 442 }, { 177, 442 }, { 205, 442 }, { 233, 442 }, { 261, 442 }, { 289, 442 }, { 317, 442 },
  { 191, 460 }, { 219, 460 }, { 247, 460 }, { 275, 460 },                                                          // front
};
#define RD_PILE_N (int)(sizeof(RD_PILE) / sizeof(RD_PILE[0]))
// a berry, its middle at (cx, cy): its 18 x 18 icon in 2 px cells, straight into the screen's pixels (each frame: Berry
// Match's turned pieces' sums for every cell were too slow for nineteen)
static void rdBerry(uint8_t kind, int cx, int cy) {
  static const char *const *const SPR[3] = { SPR_HOME_FOOD, SPR_BERRY_ORAN, SPR_BERRY_PINAP };
  const char *const *spr = SPR[kind % 3];
  uint16_t *fb = (uint16_t *)gfx->getFramebuffer();
  const int x0 = SNAP2(cx - HOME_ICON_N), y0 = SNAP2(cy - HOME_ICON_N);
  for (int j = 0; j < HOME_ICON_N; j++) {
    int y = y0 + 2 * j;
    if (y < 0 || y + 1 >= V2_W) continue;
    uint16_t *a = fb + y * V2_W, *b = a + V2_W;
    for (int i = 0; i < HOME_ICON_N; i++) {
      int k = charKey(spr[j][i], false), x = x0 + 2 * i;
      if (k < 0 || x < 0 || x + 1 >= V2_W) continue;
      uint16_t c = spriteColor((char)k);
      a[x] = a[x + 1] = b[x] = b[x + 1] = c;
    }
  }
}
static void rdBerryPile(uint8_t hearts) {
  int keep = hearts >= RD_HEARTS ? RD_PILE_N : RD_PILE_N * hearts / RD_HEARTS;
  for (int i = RD_PILE_N - keep; i < RD_PILE_N; i++) rdBerry((uint8_t)((i * 2 + i / 5) % 3), RD_PILE[i][0], RD_PILE[i][1]);
}

// ===================================================================== the bits on top
// a dotted line: squares with a dark edge every gap px from (x0, y0) toward (x1, y1), stopping short by stop
static void rdDots(int x0, int y0, int x1, int y1, Rgb col, int gap = 18, int stop = 26) {
  float dx = x1 - x0, dy = y1 - y0, len = sqrtf(dx * dx + dy * dy);
  if (len < 1) return;
  for (float d = 0; d <= len - stop; d += gap) {
    int x = x0 + (int)(dx * d / len), y = y0 + (int)(dy * d / len);
    fsSq(x, y, 10, RD_INK);
    fsSq(x, y, 6, col);
  }
}
// the crosshair: a ring with four ticks and a dot, a dark edge round it
static void rdCross(int cx, int cy, int r, Rgb col) {
  fsCircle(cx, cy, r, RD_INK, 6);
  for (int k = 0; k < 4; k++) {
    int dx = k == 0 ? 1 : k == 1 ? -1 : 0, dy = k == 2 ? 1 : k == 3 ? -1 : 0;
    for (int i = r - 6; i <= r + 8; i += 2) fsSq(cx + dx * i, cy + dy * i, 6, RD_INK);
  }
  fsCircle(cx, cy, r, col, 2);
  for (int k = 0; k < 4; k++) {
    int dx = k == 0 ? 1 : k == 1 ? -1 : 0, dy = k == 2 ? 1 : k == 3 ? -1 : 0;
    for (int i = r - 4; i <= r + 6; i += 2) fsSq(cx + dx * i, cy + dy * i, 2, col);
  }
  fsSq(cx, cy, 6, RD_INK);
  fsSq(cx, cy, 2, col);
}
// a big one's HP bar (Pinball's), and the pips over a two-hit one
static void rdHpBar(int cx, int y, int w, float pct) {
  int bx = cx - w / 2;
  gFillRR(bx - 2, y - 2, w + 4, 10, 4, sc565(RD_INK));
  gFillRR(bx, y, w, 6, 3, sc565(0x4A4660));
  int f = (int)(w * pct);
  if (f > 1) gFillRR(bx, y, f, 6, 3, sc565(pct > 0.5f ? 0x58B868 : pct > 0.2f ? 0xF2C230 : 0xE8503A));
}
static void rdPips(int cx, int y, int left, int of) {
  for (int k = 0; k < of; k++) {
    int px = cx - (of - 1) * 7 + k * 14;
    fsSq(px, y, 12, RD_INK);
    fsSq(px, y, 8, k < left ? 0xFFFFFF : 0x4A4660);
  }
}
// a colour of yours: its type's, a little lighter
static Rgb rdTypeCol(uint8_t ty) {
  uint16_t a = TYPE_ACCENT[ty < TY_COUNT ? ty : 0];
  return scMix(scRgb((a >> 11) << 3, ((a >> 5) & 63) << 2, (a & 31) << 3), 0xFFFFFF, 0.15);
}
// ===================================================================== the special's bar, then its button
// Knock-outs fill a bar with yours' move's name on it; full, it's that move's button, as in a battle (Fedor, after
// playing it on the Knomi: "Maybe the bar is horizontal and once it fills, there is a button just like the move button
// when you battle under your pokemon. So its easy to press? ... We also have the left and right areas to try."). Under
// yours (the default), on the hill, or over the lake: RDBTN n on a test copy's console.
enum : uint8_t { RD_BTN_UNDER = 0, RD_BTN_LEFT, RD_BTN_RIGHT };
struct RdBox { int16_t x, y, w, h; };
static RdBox rdBtnBox(uint8_t at) {
  if (at == RD_BTN_LEFT) return { 6, 204, 100, 56 };     // on the hill, where the round screen is widest
  if (at == RD_BTN_RIGHT) return { 360, 204, 100, 56 };  // over the lake
  return { 151, 410, 164, 34 };                          // under yours, inside the round screen
}
// a finger on it (a little past its edges)
static bool rdBtnHit(uint8_t at, int x, int y) {
  RdBox b = rdBtnBox(at);
  return x >= b.x - 12 && x <= b.x + b.w + 12 && y >= b.y - 12 && y <= b.y + b.h + 14;
}
// the move's name on it: on one line; too wide, on two at its space or dash; else smaller
static void rdBtnName(const char *name, const RdBox &b, uint16_t col) {
  const int cx = b.x + b.w / 2, cy = b.y + b.h / 2, room = b.w - 8;
  gfx->setTextColor(col);
  setSize(2);
  if ((int)textW(name, 2) <= room) {
    setCur(cx - textW(name, 2) / 2, cy - 7);
    printT(name);
    return;
  }
  const char *cut = strchr(name, ' ');
  if (!cut) cut = strchr(name, '-');
  if (cut && b.h >= 48) {
    char a[16], c[16];
    snprintf(a, sizeof(a), "%.*s", (int)(cut - name) + (*cut == '-' ? 1 : 0), name);
    snprintf(c, sizeof(c), "%s", cut + 1);
    if ((int)textW(a, 2) <= room && (int)textW(c, 2) <= room) {
      setCur(cx - textW(a, 2) / 2, cy - 17);
      printT(a);
      setCur(cx - textW(c, 2) / 2, cy + 3);
      printT(c);
      return;
    }
  }
  if (b.h >= 48) {  // (the pixel grid: no 1 px letters; the word on two lines, where it parts)
    static const struct { const char *w; uint8_t at; bool dash; } SPLIT[] = {
      { "BONEMERANG", 4, false }, { "CRABHAMMER", 4, false }, { "DOUBLESLAP", 6, false }, { "EARTHQUAKE", 5, false },
      { "FLAMETHROWER", 5, false }, { "SOLARBEAM", 5, false }, { "THUNDERPUNCH", 7, false }, { "THUNDERSHOCK", 7, false },
      { "WATERFALL", 5, false }, { "TWINEEDLE", 4, true }, { "CONFUSION", 3, true }, { "CONSTRICT", 3, true },
      { "SUBMISSION", 3, true }, { "BLIZZARD", 4, true }, { "STRUGGLE", 5, true }, { "HEADBUTT", 4, false }, { "VICEGRIP", 4, false },
    };
    int n = (int)strlen(name), at = n / 2;
    bool dash = true;
    for (auto &sp : SPLIT)
      if (!strcmp(name, sp.w)) at = sp.at, dash = sp.dash;
    char a[20], c[20];
    snprintf(a, sizeof(a), "%.*s%s", at, name, dash ? "-" : "");
    snprintf(c, sizeof(c), "%s", name + at);
    setCur(cx - textW(a, 2) / 2, cy - 17);
    printT(a);
    setCur(cx - textW(c, 2) / 2, cy + 3);
    printT(c);
    return;
  }
  setSize(1);
  setCur(cx - textW(name, 1) / 2, cy - 4);
  printT(name);
  setSize(2);
}
// a ring going out from b, out px past it: white, turning its type's colour and thinner as it goes (k 0..1)
static void rdRing(const RdBox &b, int out, uint16_t col, float k) {
  uint16_t c = v2Blend(UI_WHITE, col, (int)(255 * k));
  for (int i = 0; i < 3 - (int)(k * 2.5f); i++) {
    int w = b.w + 2 * (out + i), h = b.h + 2 * (out + i), r = 12 + out;
    if (r > h / 2 - 1) r = h / 2 - 1;
    gDrawRR(b.x - out - i, b.y - out - i, w, h, r, c);
  }
}
// filling: the button greyed, its type's colour coming in from the left, the name dim; one kept: the move's button, a
// glow beating round it, with how many are kept (x2, x3) and a strip filling toward the next along its foot; pop: how much
// bigger it is now (its landing, a nudge), ring: a ring going out from it (0..1; <0 none)
static void rdSpecialBtn(uint8_t at, float fill, uint8_t ty, const char *name, bool ready, uint32_t now, float pop = 0,
                         float ring = -1, uint8_t kept = 1) {
  RdBox b = rdBtnBox(at);
  const uint16_t col = TYPE_ACCENT[ty < TY_COUNT ? ty : 0];
  if (ready) {
    if (ring >= 0) rdRing(b, 8 + (int)(44 * ring), col, ring);
    if (pop > 0) {
      int gw = (int)(b.w * pop / 2), gh = (int)(b.h * pop / 2);
      b = { (int16_t)(b.x - gw), (int16_t)(b.y - gh), (int16_t)(b.w + 2 * gw), (int16_t)(b.h + 2 * gh) };
    }
    int p = (int)(now / 160) % 2 * 2;
    uint16_t g = v2Blend(col, UI_WHITE, 150);
    for (int k = 0; k < 2; k++)
      gDrawRR(b.x - 7 - p - k, b.y - 7 - p - k, b.w + 14 + 2 * (p + k), b.h + 14 + 2 * (p + k), 13, g);
    v2Button(b.x, b.y, b.w, b.h, col);
    rdBtnName(name, b, UI_WHITE);
    if (kept < RD_CHARGES && fill > 0) {  // toward the next one
      int w = (int)((b.w - 16) * (fill > 1 ? 1 : fill));
      gfx->fillRect(b.x + 8, b.y + b.h - 7, b.w - 16, 3, v2Blend(col, V2_RIM, 110));
      if (w > 0) gfx->fillRect(b.x + 8, b.y + b.h - 7, w, 3, v2Blend(col, UI_WHITE, 170));
    }
    if (kept >= 2) {  // how many kept: a gold tag on its top edge
      char t[4];
      snprintf(t, sizeof(t), "x%u", (unsigned)kept);
      int tw = textW(t, 2) + 10, tx = b.x + b.w / 2 - tw / 2, ty = b.y - 14;
      gFillRR(tx - 2, ty - 2, tw + 4, 24, 8, V2_RIM);
      gFillRR(tx, ty, tw, 20, 6, C565(0xf2, 0xc2, 0x30));
      gfx->setTextColor(C565(0x1b, 0x1b, 0x25));
      setSize(2);
      setCur(tx + 5, ty + 3);
      printT(t);
    }
    return;
  }
  gFillRR(b.x - 3, b.y - 3, b.w + 6, b.h + 6, 10, V2_RIM);
  gFillRR(b.x, b.y, b.w, b.h, 8, v2Blend(col, V2_RIM, 175));
  int w = (int)(b.w * (fill < 0 ? 0 : fill > 1 ? 1 : fill));
  if (w >= 2) gFillRR(b.x, b.y, w, b.h, 8, col);
  rdBtnName(name, b, C565(0xc8, 0xcc, 0xd8));
}
// the score, the wave and the hearts along the top
static void rdHud(const RdState &s) {
  char b[24];
  snprintf(b, sizeof(b), "%lu", (unsigned long)s.score);
  fsSay(b, CX, 12, 0xFFFFFF, 3);
  snprintf(b, sizeof(b), T(S_RD_WAVE_FMT), (unsigned)(s.wave ? s.wave : 1));
  setSize(2);
  int tw = textW(b, 2), x = CX - (tw + 14 + 66) / 2;
  fsSay(b, x + tw / 2, 46, 0xFFE27A, 2);
  for (int k = 0; k < RD_HEARTS; k++) v2LifeHeart(x + tw + 14 + 11 + k * 22, 53, k < s.hearts);
}

// ===================================================================== the special ready
// The bar's just filled: its move's name drops in from the top on a big move button and lands with a thump, the
// screen's edge glowing gold, the words under it (SPECIAL READY!, or the first time how to let it go); then it flies
// down into its button, which lands with a ring. Not let go, every RD_NUDGE_S the button jumps with a ring again
// (rdDraw()). Fedor, after playing it on the XL: "something needs to happen so that you're fully aware that you have
// it ... Maybe the button slams down, or there's an additional sound, or a message comes up ... it should be pretty
// exciting that you earned it, because it's really intense and you need to press it quickly in most cases." It's its
// button from the start: a tap on it lets it go while the banner's still up.
#define RD_RB_W 320                // the banner: under the score and the hearts, inside the round screen
#define RD_RB_H 78
#define RD_RB_Y 74
// (half as long as first: "The special available message blocks the screen just a bit too long. lets half it")
#define RD_RB_DROP 0.12f           // falling in, faster and faster...
#define RD_RB_THUMP 0.08f          // ...landing: squashed a little, then back
#define RD_RB_FLY 0.56f            // ...held till then, then flying down into its button...
#define RD_RB_LAND 0.71f           // ...landing in it
#define RD_RB_POP 0.32f            // the button's jump as it lands (and at a nudge)
static void rdBanner(int x, int y, int w, int h, uint16_t col) {  // a move button's look (v2Button's), big
  gFillRR(x - 3, y - 3, w + 6, h + 6, 12, V2_RIM);
  gFillRR(x, y, w, h, 10, col);
  gfx->fillRect(x + 8, y + 4, w - 16, 5, v2Blend(col, UI_WHITE, 90));
  gfx->fillRect(x + 8, y + h - 7, w - 16, 3, v2Blend(col, V2_RIM, 60));
}
static void rdReadyFx(const RdState &s, const char *spName, const char *sub, uint8_t btnAt) {
  const float t = s.readyT;
  char name[24];  // a second or third kept: HYDRO PUMP x2
  if (s.charges >= 2) snprintf(name, sizeof(name), "%s x%u", spName, (unsigned)s.charges);
  else snprintf(name, sizeof(name), "%s", spName);
  if (t <= 0 || t >= RD_RB_LAND || s.phase != RDP_PLAY) return;
  const uint16_t col = TYPE_ACCENT[s.spType < TY_COUNT ? s.spType : 0];
  if (t < 0.4f) fsRimGlow(0xFFD24A, (int)(210 * (1 - t / 0.4f)), 40);  // (gold: a red edge is one getting past)
  float x = CX - RD_RB_W / 2, y = RD_RB_Y, w = RD_RB_W, h = RD_RB_H;
  if (t < RD_RB_DROP) {
    float k = t / RD_RB_DROP;
    y = -RD_RB_H - 6 + (RD_RB_Y + RD_RB_H + 6) * k * k;
  } else if (t < RD_RB_DROP + RD_RB_THUMP) {
    float q = sinf((t - RD_RB_DROP) / RD_RB_THUMP * 3.14159f);
    x -= 12 * q, w += 24 * q, y += 10 * q, h -= 10 * q;
  } else if (t >= RD_RB_FLY) {
    float k = (t - RD_RB_FLY) / (RD_RB_LAND - RD_RB_FLY);
    k = k * k;
    const RdBox b = rdBtnBox(btnAt);
    x += (b.x - x) * k, y += (b.y - y) * k, w += (b.w - w) * k, h += (b.h - h) * k;
  }
  // the thump: the banner flashes white (the whole screen flashing held a frame 0.12 to 0.15 s on the XL, measured
  // 2026-12-06: the stutter left once the sprites were unpacked one a frame)
  uint16_t face = col;
  if (t >= RD_RB_DROP && t < RD_RB_DROP + 0.1f) face = v2Blend(col, UI_WHITE, (int)(200 * (1 - (t - RD_RB_DROP) / 0.1f)));
  rdBanner((int)x, (int)y, (int)w, (int)h, face);
  if (t >= 0.22f && t < 0.5f) {  // a shine sweeping across it, leaning
    int sx = (int)(x - 40 + (w + 80) * (t - 0.22f) / 0.28f);
    for (int yy = (int)y + 2; yy < (int)(y + h) - 2; yy += 2) {
      int ox = sx + ((int)(y + h) - yy) / 2, x0 = ox < (int)x + 4 ? (int)x + 4 : ox, x1 = ox + 14 > (int)(x + w) - 5 ? (int)(x + w) - 5 : ox + 14;
      if (x1 > x0) fsBlend(x0, yy, x1, yy + 1, 0xFFFFFF, 110);
    }
  }
  if (t >= RD_RB_FLY) {
    RdBox b = { (int16_t)x, (int16_t)y, (int16_t)w, (int16_t)h };
    rdBtnName(name, b, UI_WHITE);
    return;
  }
  const int cx = (int)(x + w / 2), sz = (int)textW(name, 4) <= (int)w - 28 ? 4 : 3;
  fsSay(name, cx, (int)y + (sz == 4 ? 9 : 13), 0xFFFFFF, sz);
  fsSay(sub, cx, (int)(y + h) - 27, 0xFFE27A, 2);
  if (t >= RD_RB_DROP) {  // sparkles out from its corners as it lands, then twinkling on it
    float k = (t - RD_RB_DROP) / (RD_RB_FLY - RD_RB_DROP);
    int out = (int)(26 * (k < 0.3f ? k / 0.3f : 1));
    static const int8_t CXS[4] = { -1, 1, -1, 1 }, CYS[4] = { -1, -1, 1, 1 };
    for (int i = 0; i < 4; i++) {
      float beat = fmodf(k * 3 + i * 0.25f, 1);
      int r = (int)(8 * (beat < 0.5f ? beat * 2 : 2 - beat * 2));
      drawSparkle(cx + CXS[i] * (int)(w / 2 + out * 0.6f), (int)(y + h / 2) + CYS[i] * (int)(h / 2 + out * 0.3f), r);
    }
  }
}

// ===================================================================== the special going off
static void rdSpecialFx(const RdState &s, uint32_t now) {
  float k = s.specialT / RD_SPECIAL_S;
  if (k <= 0 || k >= 1) return;
  const uint8_t ty = s.spType;
  const int x0 = RD_ROCK + 8, x1 = 372;
  if (ty == TY_FIRE || ty == TY_DRAGON) {  // a wall of flame rolling up the field, the ground behind it glowing
    int y = RD_LINE_Y - (int)((RD_LINE_Y - RD_OUT_Y) * k);
    fsBlend(x0, y, x1, RD_LINE_Y, 0xFF8A3A, (int)(46 * (1 - k)));
    for (int x = x0 + 6; x < x1; x += 26) fxPiece(ty, x, y + (x / 26) % 2 * 6, x / 26, 0.2f);
  } else if (ty == TY_WATER || ty == TY_ICE) {  // a wave rolling up the field, a white crest on it
    int y = RD_LINE_Y - (int)((RD_LINE_Y - RD_OUT_Y) * k);
    for (int yy = y; yy < y + 44 && yy < V2_W; yy += 4)
      for (int x = x0 / 4 * 4; x < x1; x += 4) fsBlend(x, yy, x + 3, yy + 3, yy < y + 8 ? 0xFFFFFF : (ty == TY_ICE ? 0xBFE6F5 : 0x58A8E4), yy < y + 8 ? 200 : 150);
  } else if (ty == TY_ELECTRIC) {  // the screen flashes, a bolt from the sky onto each one
    if (k < 0.5f) fsBlend(0, 0, V2_W - 1, V2_W - 1, 0xFFFFFF, (int)(80 * (1 - 2 * k)));
  } else {  // its pieces storming across the field
    for (int i = 0; i < 40; i++) {
      int x = x0 + (i * 53 + (int)(k * 160)) % (x1 - x0), y = RD_OUT_Y + (i * 89) % (RD_LINE_Y - RD_OUT_Y);
      fxPiece(ty, x, y, i, 0.2f);
    }
  }
  for (const RdFoe &e : s.f) {  // each one it hit
    if (!e.on || (e.koT <= 0 && e.hitT <= 0) || (e.koT > 0 && !e.special)) continue;
    int mid = (int)e.y - 24;
    if (ty == TY_ELECTRIC && k < 0.45f) {
      int x = (int)e.x, y = 70;
      while (y < mid - 10) {
        int nx = (int)e.x + ((y / 22) % 2 ? 10 : -10), ny = y + 22;
        for (int o = -2; o <= 2; o++) gfx->drawLine(x + o, y, nx + o, ny, sc565(o == 2 || o == -2 ? 0xF4A030 : 0xFFE27A));
        gfx->drawLine(x, y, nx, ny, UI_WHITE);
        x = nx, y = ny;
      }
    }
    if (k < 0.6f) fxBurst(ty, (int)e.x, mid, k / 0.6f);
  }
}

// ===================================================================== the game, drawn from rushdefend.h's state
// say: the word over the field now (nullptr: none), and how far through it (0..1); spName: the special's move, on its
// button; spSub: the words under its name as it drops in, ready (rdReadyFx()); btnAt: where the button is (RD_BTN_UNDER...)
static void rdDraw(const RdState &s, const PmdMon &me, uint32_t now, const char *say, float sayK, uint8_t sayCol,
                   const char *spName, const char *spSub, uint8_t btnAt) {
  rdScene();
  rdBerryPile(s.hearts);
  // the wild ones, the far first; feet still in the grass are hidden in it; the KO'd fading white
  int order[RD_MAX], n = 0;
  for (int i = 0; i < RD_MAX; i++)
    if (s.f[i].on) order[n++] = i;
  for (int i = 1; i < n; i++)
    for (int j = i; j > 0 && s.f[order[j]].y < s.f[order[j - 1]].y; j--) {
      int t = order[j];
      order[j] = order[j - 1];
      order[j - 1] = t;
    }
  for (int k = 0; k < n; k++) {
    const RdFoe &e = s.f[order[k]];
    const PmdMon *m = rdSprite(s, e.dex);
    int x = (int)e.x, y = (int)e.y;
    if (!m) {  // its sprite isn't loaded (no room for it): its thumbnail, so none is ever unseen
      if (e.koT > 0) continue;
      if (y > RD_GRASS_Y + 10) v2PetShadow(x, y - 2, e.cls == RD_BIG ? 30 : 17);
      fsThumb(thumbs.getForm(e.dex, false), x, y, RD_SC, false, e.hitT > 0 ? 0xFFFFFF : SC_NONE, e.hitT > 0 ? 150 : 256);
      if (e.cls == RD_BIG) rdHpBar(x, y + 8, 90, e.hp / (float)RD_HP[RD_BIG]);
      else if (e.cls == RD_EVO && y - 60 > RD_GRASS_Y) rdPips(x, y - 60, (e.hp + 1) / 2, 2);
      continue;
    }
    uint32_t t = now + e.seed;
    if (e.koT > 0) {
      int a = (int)(220 * (1 - e.koT / RD_KO_S));
      if (a > 0) rdPmd(*m, PMD_HURT, x, y, RD_SC, t, 220, a);
      continue;
    }
    if (y > RD_GRASS_Y + 10) v2PetShadow(x, y - 2, e.cls == RD_BIG ? 30 : 17);
    rdPmd(*m, e.hitT > 0 ? PMD_HURT : PMD_WALKD, x, y, RD_SC, t, e.hitT > 0 ? 150 : 0);
    if (y < RD_GRASS_Y + 16 && rdPic) {  // coming out of the grass: its feet still in it
      uint16_t *fb = (uint16_t *)gfx->getFramebuffer();
      int half = e.cls == RD_BIG ? 40 : 24;
      for (int yy = RD_GRASS_Y - 8; yy < y + 2 && yy < V2_W; yy++)
        for (int xx = x - half; xx < x + half; xx++)
          if (xx >= 0 && xx < V2_W && yy >= 0) fb[yy * V2_W + xx] = rdPic[yy * V2_W + xx];
    }
    int top = y - rdTall(*m, PMD_WALKD, RD_SC);
    if (e.cls == RD_BIG) rdHpBar(x, y + 8, 90, e.hp / (float)RD_HP[RD_BIG]);  // (under its feet: over it, it'd be in the score)
    else if (e.cls == RD_EVO && top > RD_GRASS_Y) rdPips(x, top - 10, (e.hp + 1) / 2, 2);
  }
  // one that got past: over the lip and away, the screen's edge red (not under the game's end: it's over)
  if (s.pastT > 0 && s.phase == RDP_PLAY) {
    float k = s.pastT / 1.2f;
    if (s.pastT < 0.6f) {
      const PmdMon *m = rdSprite(s, s.pastDex);
      if (m) rdPmd(*m, PMD_WALKD, (int)s.pastX, RD_LINE_Y + (int)(70 * s.pastT / 0.6f), RD_SC, now, 0, (int)(256 * (1 - s.pastT / 0.6f)));
    }
    fsRimGlow(0xE8503A, (int)(190 * (1 - k)), 34);
  }
  // yours, its back to you, turned a little toward where it's going; no taller than RD_ME_TALL
  const int mx = (int)s.meX;
  uint8_t act = s.meTilt < -0.3f ? PMD_WALKUL : s.meTilt > 0.3f ? PMD_WALKUR : PMD_WALKU;
  if (!me.has(act)) act = me.has(PMD_WALKU) ? PMD_WALKU : PMD_IDLE;
  int tall = rdTall(me, act, RD_SC), head;
  v2PetShadow(mx, RD_ME_Y - 2, 18);
  if (tall > RD_ME_TALL) {
    float g = RD_ME_TALL / (float)tall;
    v2PmdAway(const_cast<PmdMon &>(me), act, mx, RD_ME_Y, RD_SC, g, now, 256);
    head = RD_ME_Y - RD_ME_TALL;
  } else {
    rdPmd(me, act, mx, RD_ME_Y, RD_SC, now);
    head = RD_ME_Y - tall;
  }
  if (s.charges) {  // one kept: it sparkles
    for (int i = 0; i < 3; i++) {
      uint32_t beat = (now + i * 400) % 1200;
      int r = beat < 300 ? 6 * beat / 300 : beat < 600 ? 6 : beat < 900 ? 6 * (900 - beat) / 300 : 0;
      static const int8_t SX[3] = { -26, 24, 30 }, SY[3] = { 6, -4, 30 };
      drawSparkle(mx + SX[i], head + SY[i], r);
    }
  }
  // the attack: the dotted line up to the crosshair, on the one in its way (white up to the grass when none: its reach)
  if (s.phase == RDP_PLAY) {
    Rgb col = rdTypeCol(s.meType);
    int ty;
    if (s.target >= 0) {
      const RdFoe &e = s.f[s.target];
      const PmdMon *m = rdSprite(s, e.dex);
      ty = (int)e.y - (m ? rdTall(*m, PMD_WALKD, RD_SC) / 2 : 24);
      rdDots(mx, head + 6, mx, ty, col);
      rdCross(mx, ty, 18, col);
    } else {
      ty = RD_REACH_Y;
      rdDots(mx, head + 6, mx, ty, 0xE8ECF4);
      rdCross(mx, ty, 14, 0xE8ECF4);
    }
    for (const RdShot &sh : s.shots)  // its move's pieces on their way
      if (sh.on) fxPiece(s.meType, (int)sh.x, (int)(sh.y0 + (sh.y1 - sh.y0) * sh.k), (int)(sh.k * 4), 0.3f);
  }
  // the hits, the knocked out with their points rising
  for (const RdFoe &e : s.f) {
    if (!e.on) continue;
    int mid = (int)e.y - 24;
    if (e.hitT > 0 && s.specialT <= 0) fxBurst(s.meType, (int)e.x, mid, 1 - e.hitT / RD_HIT_S);
    if (e.koT > 0) {
      char b[8];
      snprintf(b, sizeof(b), "+%u", (unsigned)RD_PTS[e.cls]);
      fsSay(b, (int)e.x, (int)e.y - 60 - (int)(e.koT * 50), 0xFFE27A, 2);
    }
  }
  rdSpecialFx(s, now);
  if (say) {  // a word for a moment (WAVE 3, A BIG ONE!, GOT PAST!, its move's name)
    static const Rgb SAYC[4] = { 0xFFE27A, 0xFFFFFF, 0xF58C78, 0x8FE08A };
    int y = 168 - (sayK < 0.15f ? (int)(24 * (0.15f - sayK) / 0.15f) : 0);
    fsSay(say, CX, y, SAYC[sayCol & 3], (int)textW(say, 4) <= 400 ? 4 : 2);  // (a long name: smaller; whole Knomi pixels)
  }
  rdHud(s);
  // the button: landing from the banner with a jump and a ring; then the same at each nudge (rdStep()'s RDE_NUDGE: one
  // kept, and one near the ridge)
  float pop = 0, ring = -1, since = -1, big = 0.28f;
  if (s.readyT >= RD_RB_LAND && s.readyT < RD_RB_LAND + RD_RB_POP) since = s.readyT - RD_RB_LAND;
  else if (s.nudgeT > 0 && s.nudgeT < RD_RB_POP) since = s.nudgeT, big = 0.2f;
  if (since >= 0) {
    float k = since / RD_RB_POP;
    pop = big * sinf(k * 3.14159f);
    ring = k;
  }
  const bool ready = s.charges && s.phase == RDP_PLAY;
  rdSpecialBtn(btnAt, s.meter / (float)RD_METER, s.spType, spName, ready, now, pop, ring, s.charges);
  if (ready) rdReadyFx(s, spName, spSub, btnAt);
}

// ----- the cartridge's label (menus_v2.h v2PaintGameLabels(), at the canvas's top left, its own size): the tall grass,
// the hill, the lake and the lip, two coming down, yours' attack's dots up to one -----
static void rdPaintLabel() {
  auto R = [](int x, int y, int w, int h, Rgb c) { gfx->fillRect(x, y, w, h, sc565(c)); };
  R(0, 0, V2_LBL_W + 1, V2_LBL_H, 0x79BD4F);
  R(0, 0, V2_LBL_W + 1, 9, 0x3F8A4C);
  for (int x = 1; x < V2_LBL_W; x += 4) R(x, 6 + (x / 4) % 2 * 2, 2, 3, 0x58B868);
  R(0, 0, 9, V2_LBL_H, 0xB08452);
  for (int y = 0; y < V2_LBL_H; y += 8) R(0, y, 9, 2, 0x8A6238), R(2, y + 3, 4, 2, 0xE4BC86);
  R(7, 0, 2, V2_LBL_H, 0x5E3E22);
  R(69, 0, 2, V2_LBL_H, 0xE2C88A);
  R(71, 0, 9, V2_LBL_H, 0x4A98D8);
  for (int y = 4; y < V2_LBL_H; y += 10) R(73, y, 4, 2, 0xBFE6F5);
  R(9, 34, 60, 2, 0xA8DC8C);
  R(9, 36, 60, 2, 0x62A646);
  v2LblThumb(19, 26, 26, false);
  v2LblThumb(16, 52, 24, false);
  for (int y = 40; y > 22; y -= 5) R(51, y, 2, 2, 0xFF8A3A);
}
