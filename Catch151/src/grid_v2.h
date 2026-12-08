#pragma once
// The pixel grid. Every piece of art on one grid (Fedor: "smaller things look sharper, larger things look pixelated.
// Nothing matches"): the world (the Pokemon, scenery, the icons you tap) has 4 px pixels, plainly doubled, never
// smoothed (Fedor, after Scale2x: "Everything just kind of looks like its melted instead of looking like sharp pixel
// art"); what you read over it (text, the bars, boxes and buttons) is on the 2 px grid. A 4 px cell is 2 Knomi px and 4
// XL px, a 2 px one a Knomi px and 2 XL px, so nothing lands on half a pixel. A thing's size comes from how many
// pixels it has, not from drawing them bigger: things drawn at 3 have smaller drawings below, the Pokemon are at 4
// (2 where a screen asks for a small one, 8 for a showcase: pmdGridScale()), placed lower where they'd be too tall
// (gPmdCeil). Rounded boxes and discs: gridsnap.h. Included at the top of scene_v2.h.

#define SNAP4(v) ((v) & ~3)  // (& ~3 floors negatives too)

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

// the pixel grid: the heart at half its pixels, for where it was drawn 1 px a pixel (drawMap() draws this at 2 instead:
// the same size on the screen, on the 2 px grid)
static const char *const SPR_HEART_HALF[16] = {
  "................",
  "................",
  "................",
  "....kkk..kkk....",
  "...krrrkkrrrk...",
  "..krwwrrrrrrRk..",
  "..krwrrrrrrrRk..",
  "..krrrrrrrrrRk..",
  "...krrrrrrrRk...",
  "....krrrrrRk....",
  ".....krrrRk.....",
  "......krRk......",
  ".......kk.......",
  "................",
  "................",
  "................",
};
