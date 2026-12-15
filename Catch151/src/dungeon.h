#pragma once
#include <stdint.h>
#include "battle.h"

// Dungeon Crawler: turn-based rules without hardware (test/test_dungeon.cpp). The player takes a step and
// then each rival acts. Moving into an occupied tile is attacking with the best move against that
// rival, with the same formula as battle, so training the pet shows here.
//
// Finds (Fedor, 2026-11-30: "The game is a bit too bland ... collect them and click to use them ... a repel that
// keeps pokemon from following you ... Something simple"; of the mockup's, the berries and the Repel, "longer than
// 20 steps", then "50 is likely too long. Lets try 30. Also candy can give you a burst of speed so each click in a
// direction moves you two spaces the rest of the floor"): berries, Repels and Candies lie on the floors; walked over,
// each goes in the bag (DN_BAG of them; a full bag leaves it lying), and is used from there when you like (dnUse()),
// which takes no turn. Each kind does its own thing: the Oran Berry heals, the Razz Berry makes the next hits
// stronger, the Pinap Berry shows the way to the stairs, the Repel keeps the wild ones from following or hitting you
// for DN_REPEL_STEPS steps, and the Candy makes each step two tiles till the stairs (dnStep() says where it stops
// short).

#define DN_W 21
#define DN_H 15
#define DN_ROOMS 6            // 3 x 2 sectors of 7 x 7
#define DN_MONS 8
#define DN_FINDS 3            // lying on a floor: one or two berries, now and then a Repel or a Candy
#define DN_BAG 3              // what the bag holds
#define DN_ALERT 4            // tiles within which a rival chases you
#define DN_HP_MULT 4          // withstand several fights in a row, not just one
#define DN_BERRY_PCT 35       // HP an Oran Berry heals
#define DN_FLOOR_PCT 25       // HP recovered when descending
#define DN_ITEM_PCT 40        // a floor with an item on it besides its berries: a Repel or a Candy, as likely
#define DN_POWER_HITS 3       // a Razz Berry: this many of your hits...
#define DN_POWER_MULT 2       // ...this many times as hard
#define DN_REPEL_STEPS 30     // a Repel: your steps it lasts

enum DnTile : uint8_t { DN_WALL, DN_FLOOR, DN_STAIRS };

// what can lie on a floor and go in the bag (the berries and the Candy are the food menu's: Oran blue, Razz red,
// Pinap green)
enum DnKind : uint8_t { DN_ORAN, DN_RAZZ, DN_PINAP, DN_REPEL, DN_CANDY, DN_KINDS };

// what using one did (dnUse())
enum DnUse : uint8_t { DN_USED, DN_NO_SLOT, DN_NOT_NOW };

struct DnMon {
  BtlFighter f;
  int8_t x, y;
  bool on;
};

struct DnItem { int8_t x, y; bool on; uint8_t kind; };

// what happened on the last turn, for drawing it
struct DnHit {
  bool mine;
  int8_t mon;       // the rival that hits or is hit
  uint8_t move;     // MOVE_TBL index
  uint16_t dmg;
  uint8_t eff;
  bool ko;
};

struct DnState {
  uint8_t map[DN_H][DN_W];
  BtlFighter me;
  int8_t x, y, faceX;
  uint8_t floor;
  bool dead, descended;
  uint16_t kos;
  uint32_t rng;
  DnMon mon[DN_MONS];
  DnItem find[DN_FINDS];
  DnHit hits[DN_MONS + 1];
  uint8_t hitCount;
  int8_t stairsX, stairsY;
  uint8_t bag[DN_BAG], bagN;  // its kinds, in the order picked up
  uint8_t power;              // your hits left at DN_POWER_MULT (Razz Berry)
  uint8_t repel;              // your steps left that the wild ones keep away (Repel)
  bool way;                   // the way to the stairs shown, until the next floor (Pinap Berry)
  bool fast;                  // two tiles a step, until the next floor (Candy)
  // what the last step or use did, for drawing it: the kind picked up (-1 none), one left lying as the bag was full
  // (-1 none), the kind used (-1 none)
  int8_t got, full, used;
};

inline uint32_t dnRand(DnState &s, uint32_t n) {  // xorshift: reproducible games in tests
  uint32_t x = s.rng;
  x ^= x << 13;
  x ^= x >> 17;
  x ^= x << 5;
  s.rng = x;
  return n ? x % n : 0;
}

inline bool dnWalkable(const DnState &s, int x, int y) {
  return x >= 0 && y >= 0 && x < DN_W && y < DN_H && s.map[y][x] != DN_WALL;
}

inline int dnMonAt(const DnState &s, int x, int y) {
  for (int i = 0; i < DN_MONS; i++)
    if (s.mon[i].on && s.mon[i].x == x && s.mon[i].y == y) return i;
  return -1;
}

inline int dnFindAt(const DnState &s, int x, int y) {
  for (int i = 0; i < DN_FINDS; i++)
    if (s.find[i].on && s.find[i].x == x && s.find[i].y == y) return i;
  return -1;
}

// deeper, higher-level rivals: depth is what tightens the screws
inline uint8_t dnFoeLevel(uint8_t myLevel, uint8_t floor) {
  int l = (int)myLevel - 5 + floor / 2;
  return l < 2 ? 2 : (l > BTL_LEVEL_CAP ? BTL_LEVEL_CAP : (uint8_t)l);
}

// one of your moves does something to dex: a rival none of them touches could never be beaten (a Normal Pokemon's
// Tackle and a Ghost; a low Pikachu's Thunder Shock and a Diglett), and a Ghost's own moves don't touch a Normal one
// either, so it stood beside you for good (Fedor, 2026-12-14: "impossible to beat and im stuck"). As the tower's
// towerStalemate().
inline bool dnCanHurt(const DnState &s, int16_t dex) {
  BtlMoves m = btlMovesFor(s.me.dex, s.me.level, dex);
  for (int i = 0; i < m.count; i++)
    if (btlEffect(MOVE_TBL[m.ids[i]].type, DEX_TBL[dex].type)) return true;
  return false;
}

inline bool dnCanMeet(const DnState &s, int16_t d, uint8_t lvl) {
  return DEX_TBL[d].rarity != R_LEGENDARY && btlMinLevel(d) <= lvl && dnCanHurt(s, d);
}

inline int16_t dnPickSpecies(DnState &s, uint8_t lvl) {
  for (int i = 0; i < 40; i++) {
    int16_t d = 1 + dnRand(s, DEX_COUNT);
    if (dnCanMeet(s, d, lvl)) return d;
  }
  if (dnCanMeet(s, 16, lvl)) return 16;  // Pidgey: base form, appears at any level
  for (int16_t d = 1; d <= DEX_COUNT; d++)  // (one you can touch: a Ghost of yours and a Normal Pidgey)
    if (dnCanMeet(s, d, lvl)) return d;
  return 16;
}

struct DnRoom { int8_t x, y, w, h; };

inline void dnCarve(DnState &s, int x0, int y0, int x1, int y1) {  // L-shaped corridor
  for (int x = x0; x != x1; x += x1 > x0 ? 1 : -1) s.map[y0][x] = DN_FLOOR;
  for (int y = y0; y != y1; y += y1 > y0 ? 1 : -1) s.map[y][x1] = DN_FLOOR;
  s.map[y1][x1] = DN_FLOOR;
}

inline void dnRoomSpot(DnState &s, const DnRoom &r, int8_t &x, int8_t &y) {
  x = r.x + dnRand(s, r.w);
  y = r.y + dnRand(s, r.h);
}

// a floor: six rooms joined in a snake, so the stairs are always reachable
inline void dnNewFloor(DnState &s) {
  for (int y = 0; y < DN_H; y++)
    for (int x = 0; x < DN_W; x++) s.map[y][x] = DN_WALL;

  DnRoom rooms[DN_ROOMS];
  static const uint8_t SNAKE[DN_ROOMS] = { 0, 1, 2, 5, 4, 3 };  // 0 1 2 top, 3 4 5 bottom
  for (int i = 0; i < DN_ROOMS; i++) {
    DnRoom &r = rooms[i];
    r.w = 3 + dnRand(s, 3);
    r.h = 3 + dnRand(s, 3);
    r.x = (i % 3) * 7 + 1 + dnRand(s, 6 - r.w);
    r.y = (i / 3) * 7 + 1 + dnRand(s, 6 - r.h);
    for (int y = r.y; y < r.y + r.h; y++)
      for (int x = r.x; x < r.x + r.w; x++) s.map[y][x] = DN_FLOOR;
  }
  for (int i = 0; i + 1 < DN_ROOMS; i++) {
    const DnRoom &a = rooms[SNAKE[i]], &b = rooms[SNAKE[i + 1]];
    dnCarve(s, a.x + a.w / 2, a.y + a.h / 2, b.x + b.w / 2, b.y + b.h / 2);
  }

  // you start at one end of the snake and the stairs are at the other
  bool flip = dnRand(s, 2);
  const DnRoom &first = rooms[flip ? 3 : 0], &last = rooms[flip ? 0 : 3];
  dnRoomSpot(s, first, s.x, s.y);
  int8_t sx, sy;
  dnRoomSpot(s, last, sx, sy);
  s.map[sy][sx] = DN_STAIRS;
  s.stairsX = sx;
  s.stairsY = sy;
  s.way = s.fast = false;  // a Pinap Berry shows one floor's way; a Candy speeds you over one floor

  for (auto &m : s.mon) m.on = false;
  for (auto &f : s.find) f.on = false;

  uint8_t lvl = dnFoeLevel(s.me.level, s.floor);
  int count = 2 + s.floor / 3;
  if (count > DN_MONS) count = DN_MONS;
  for (int i = 0; i < count; i++) {
    const DnRoom &r = rooms[SNAKE[1 + dnRand(s, DN_ROOMS - 1)]]; 
    int8_t x, y;
    dnRoomSpot(s, r, x, y);
    int dist = (x > s.x ? x - s.x : s.x - x) + (y > s.y ? y - s.y : s.y - y);
    if (dist < 4 || dnMonAt(s, x, y) >= 0 || s.map[y][x] == DN_STAIRS) continue;
    s.mon[i].f = btlMakeWild(dnPickSpecies(s, lvl), lvl, btlWildGene(dnRand(s, 16)));
    s.mon[i].x = x;
    s.mon[i].y = y;
    s.mon[i].on = true;
  }
  // one or two berries, half of them Oran (the one that heals), and now and then a Repel or a Candy
  int berries = 1 + dnRand(s, 2);
  bool item = dnRand(s, 100) < DN_ITEM_PCT;
  for (int i = 0; i < berries + (item ? 1 : 0) && i < DN_FINDS; i++) {
    uint8_t r = dnRand(s, 4);
    uint8_t kind = i == berries ? (r < 2 ? DN_REPEL : DN_CANDY) : (r < 2 ? DN_ORAN : r == 2 ? DN_RAZZ : DN_PINAP);
    int8_t x, y;
    dnRoomSpot(s, rooms[dnRand(s, DN_ROOMS)], x, y);
    if (s.map[y][x] == DN_STAIRS || (x == s.x && y == s.y) || dnMonAt(s, x, y) >= 0 || dnFindAt(s, x, y) >= 0) continue;
    s.find[i] = { x, y, true, kind };
  }
}

// me already brings level and stats; HP is multiplied here
inline void dnStart(DnState &s, const BtlFighter &me, uint32_t seed) {
  s.me = me;
  s.me.maxHp = me.maxHp * DN_HP_MULT;
  s.me.hp = s.me.maxHp;
  s.floor = 1;
  s.dead = s.descended = false;
  s.kos = 0;
  s.hitCount = 0;
  s.bagN = 0;
  s.power = s.repel = 0;
  s.got = s.full = s.used = -1;
  s.faceX = 1;
  s.rng = seed ? seed : 1;
  dnNewFloor(s);
}

// the player doesn't choose a move: the one that hurts that rival most is used
inline uint8_t dnBestMove(const DnState &s, const BtlFighter &foe) {
  BtlMoves ms = btlMovesFor(s.me.dex, s.me.level, foe.dex);
  uint8_t best = ms.ids[0];
  uint16_t top = 0;
  for (uint8_t i = 0; i < ms.count; i++) {
    uint16_t d = btlDamage(s.me.level, MOVE_TBL[ms.ids[i]], s.me.atk, foe.def, DEX_TBL[s.me.dex].type, DEX_TBL[foe.dex].type, 100);
    if (d > top) { top = d; best = ms.ids[i]; }
  }
  return best;
}

inline void dnAddHit(DnState &s, bool mine, int mon, uint8_t move, uint16_t dmg, uint8_t eff, bool ko) {
  if (s.hitCount <= DN_MONS) s.hits[s.hitCount++] = { mine, (int8_t)mon, move, dmg, eff, ko };
}

inline void dnFoesAct(DnState &s) {
  if (s.repel) return;  // a Repel: the wild ones keep away, neither following nor hitting you
  for (int i = 0; i < DN_MONS && !s.dead; i++) {
    DnMon &m = s.mon[i];
    if (!m.on) continue;
    int dx = s.x - m.x, dy = s.y - m.y;
    int adx = dx < 0 ? -dx : dx, ady = dy < 0 ? -dy : dy;
    if (adx + ady == 1) {
      BtlMoves ms = btlMovesFor(m.f.dex, m.f.level, s.me.dex);
      uint8_t id = ms.ids[btlWildMove(ms, dnRand(s, 100))];
      uint8_t mt = DEX_TBL[m.f.dex].type, mine = DEX_TBL[s.me.dex].type;
      uint16_t d = btlDamage(m.f.level, MOVE_TBL[id], m.f.atk, s.me.def, mt, mine, 85 + dnRand(s, 16));
      s.me.hp = d >= s.me.hp ? 0 : s.me.hp - d;
      s.dead = s.me.hp == 0;
      dnAddHit(s, false, i, id, d, btlEffect(MOVE_TBL[id].type, mine), s.dead);
    } else if (adx + ady <= DN_ALERT) {
      int8_t sx = dx > 0 ? 1 : (dx < 0 ? -1 : 0), sy = dy > 0 ? 1 : (dy < 0 ? -1 : 0);
      bool horizFirst = adx >= ady;
      for (int t = 0; t < 2; t++) {
        bool h = (t == 0) == horizFirst;
        int nx = m.x + (h ? sx : 0), ny = m.y + (h ? 0 : sy);
        if ((nx != m.x || ny != m.y) && dnWalkable(s, nx, ny) && dnMonAt(s, nx, ny) < 0 && !(nx == s.x && ny == s.y)) {
          m.x = nx;
          m.y = ny;
          break;
        }
      }
    }
  }
}

// you, on (x, y) (free): down the stairs if they're there (true: a new floor), else whatever lies there goes in the bag
inline bool dnArrive(DnState &s, int x, int y) {
  s.x = x;
  s.y = y;
  if (s.map[y][x] == DN_STAIRS) {  // nobody follows you when descending
    if (s.floor < 255) s.floor++;
    uint32_t heal = (uint32_t)s.me.maxHp * DN_FLOOR_PCT / 100;
    s.me.hp = s.me.hp + heal > s.me.maxHp ? s.me.maxHp : s.me.hp + heal;
    s.descended = true;
    dnNewFloor(s);
    return true;
  }
  int f = dnFindAt(s, x, y);
  if (f >= 0) {  // in the bag, if there's room; else it stays where it lies
    if (s.bagN < DN_BAG) {
      s.find[f].on = false;
      s.bag[s.bagN++] = s.find[f].kind;
      s.got = s.find[f].kind;
    } else {
      s.full = s.find[f].kind;
    }
  }
  return false;
}

// one player step (dx, dy in -1..1, one of them 0). false if it doesn't spend the turn (wall).
inline bool dnStep(DnState &s, int8_t dx, int8_t dy) {
  if (s.dead) return false;
  int nx = s.x + dx, ny = s.y + dy;
  if (!dnWalkable(s, nx, ny)) return false;
  s.hitCount = 0;
  s.descended = false;
  s.got = s.full = s.used = -1;
  if (dx) s.faceX = dx;

  int target = dnMonAt(s, nx, ny);
  if (target >= 0) {
    DnMon &m = s.mon[target];
    uint8_t id = dnBestMove(s, m.f);
    uint8_t ft = DEX_TBL[m.f.dex].type;
    uint16_t d = btlDamage(s.me.level, MOVE_TBL[id], s.me.atk, m.f.def, DEX_TBL[s.me.dex].type, ft, 85 + dnRand(s, 16));
    if (s.power) {  // a Razz Berry's
      uint32_t p = (uint32_t)d * DN_POWER_MULT;
      d = p > 65535 ? 65535 : (uint16_t)p;
      s.power--;
    }
    m.f.hp = d >= m.f.hp ? 0 : m.f.hp - d;
    bool ko = m.f.hp == 0;
    dnAddHit(s, true, target, id, d, btlEffect(MOVE_TBL[id].type, ft), ko);
    if (ko) { m.on = false; s.kos++; }
  } else {
    if (dnArrive(s, nx, ny)) return true;  // (down the stairs)
    // a Candy: on one more tile the same way, unless something stops you on the first: a find there, a way opening to
    // the side that the tile you came from didn't have (a corridor's mouth: two at a time you'd go past it each time),
    // or the next tile a wall or taken
    if (s.fast && s.got < 0 && s.full < 0) {
      int bx = nx + dx, by = ny + dy;
      bool side = false;
      for (int k = -1; k <= 1; k += 2) {
        int px = dy ? k : 0, py = dx ? k : 0;
        if (dnWalkable(s, nx + px, ny + py) && !dnWalkable(s, nx - dx + px, ny - dy + py)) side = true;
      }
      if (!side && dnWalkable(s, bx, by) && dnMonAt(s, bx, by) < 0 && dnArrive(s, bx, by)) return true;
    }
  }
  dnFoesAct(s);
  if (s.repel) s.repel--;  // (counted after they kept away: DN_REPEL_STEPS whole steps)
  return true;
}

// uses what's in the bag at slot. It takes no turn. One that would do nothing now stays in the bag: an Oran Berry
// on full HP, a Pinap Berry with the way already shown, a Candy already running.
inline DnUse dnUse(DnState &s, uint8_t slot) {
  if (s.dead || slot >= s.bagN) return DN_NO_SLOT;
  uint8_t k = s.bag[slot];
  s.got = s.full = -1;
  s.hitCount = 0;
  switch (k) {
    case DN_ORAN: {
      if (s.me.hp >= s.me.maxHp) return DN_NOT_NOW;
      uint32_t heal = (uint32_t)s.me.maxHp * DN_BERRY_PCT / 100;
      s.me.hp = s.me.hp + heal > s.me.maxHp ? s.me.maxHp : s.me.hp + heal;
      break;
    }
    case DN_RAZZ: s.power = s.power + DN_POWER_HITS > 9 ? 9 : s.power + DN_POWER_HITS; break;
    case DN_PINAP:
      if (s.way) return DN_NOT_NOW;
      s.way = true;
      break;
    case DN_REPEL: s.repel = s.repel + DN_REPEL_STEPS > 250 ? 250 : s.repel + DN_REPEL_STEPS; break;
    default:  // DN_CANDY
      if (s.fast) return DN_NOT_NOW;
      s.fast = true;
      break;
  }
  for (uint8_t i = slot; i + 1 < s.bagN; i++) s.bag[i] = s.bag[i + 1];
  s.bagN--;
  s.used = k;
  return DN_USED;
}

// what the bot (tests, DNBOT) uses before its step: the Pinap Berry at once, an Oran Berry when low, a Razz Berry
// with a rival next to it, a Repel when low with one next to it. -1: nothing. (Not the Candy: two tiles a step along
// its shortest way, it would walk past a turn and back again.)
inline int dnBotUse(const DnState &s) {
  bool next = false;
  for (const DnMon &m : s.mon)
    if (m.on && (m.x - s.x) * (m.x - s.x) + (m.y - s.y) * (m.y - s.y) == 1) next = true;
  bool low = s.me.hp * 100 < s.me.maxHp * 40;
  for (uint8_t i = 0; i < s.bagN; i++) {
    uint8_t k = s.bag[i];
    if (k == DN_PINAP && !s.way) return i;
    if (k == DN_ORAN && low) return i;
    if (k == DN_RAZZ && next && !s.power) return i;
    if (k == DN_REPEL && next && low && !s.repel) return i;
  }
  return -1;
}

// The way a finger walks you, from where it is on the screen (dx, dy from the middle): toward the side it's furthest to.
// On your Pokemon (within DN_TOUCH_MID px of the middle) none: there a tap opens the bag, and a held finger waits.
// prevX/prevY, the way it was walking while held (0, 0 for a tap): near a diagonal it keeps that way until the finger
// is clearly on the other side (a third further that way), so a thumb resting between two doesn't flip between them.
#define DN_TOUCH_MID 40
inline bool dnTouchDir(int dx, int dy, int8_t prevX, int8_t prevY, int8_t &outX, int8_t &outY) {
  if (dx * dx + dy * dy < DN_TOUCH_MID * DN_TOUCH_MID) return false;
  int ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy;
  bool horiz = ax >= ay;
  if (prevX && !prevY) horiz = ay * 3 <= ax * 4;  // walking sideways: up or down only past 4:3
  else if (prevY && !prevX) horiz = ax * 3 > ay * 4;
  outX = horiz ? (dx > 0 ? 1 : -1) : 0;
  outY = horiz ? 0 : (dy > 0 ? 1 : -1);
  return true;
}

// first step of the shortest path to the stairs, walking over rivals (they are
// attacked on arrival). For tests and for watching long games on the board.
inline bool dnBotDir(const DnState &s, int8_t &outX, int8_t &outY) {
  static int8_t fromX[DN_H][DN_W], fromY[DN_H][DN_W];
  static uint8_t seen[DN_H][DN_W];
  static uint16_t queue[DN_W * DN_H];
  for (int y = 0; y < DN_H; y++)
    for (int x = 0; x < DN_W; x++) seen[y][x] = 0;
  static const int8_t DX[4] = { 1, -1, 0, 0 }, DY[4] = { 0, 0, 1, -1 };
  int head = 0, tail = 0;
  queue[tail++] = s.y * DN_W + s.x;
  seen[s.y][s.x] = 1;
  while (head < tail) {
    int cy = queue[head] / DN_W, cx = queue[head] % DN_W;
    head++;
    if (s.map[cy][cx] == DN_STAIRS) {
      while (fromX[cy][cx] != s.x || fromY[cy][cx] != s.y) {
        int px = fromX[cy][cx], py = fromY[cy][cx];
        cx = px;
        cy = py;
      }
      outX = cx - s.x;
      outY = cy - s.y;
      return true;
    }
    for (int d = 0; d < 4; d++) {
      int nx = cx + DX[d], ny = cy + DY[d];
      if (!dnWalkable(s, nx, ny) || seen[ny][nx]) continue;
      seen[ny][nx] = 1;
      fromX[ny][nx] = cx;
      fromY[ny][nx] = cy;
      queue[tail++] = ny * DN_W + nx;
    }
  }
  return false;
}
