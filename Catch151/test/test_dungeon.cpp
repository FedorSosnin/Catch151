// Dungeon Crawler rules (dungeon.h).
#include "framework.h"
#include "shim/Arduino.h"
#include "shim/Preferences.h"
#include "../src/dungeon.h"
#include "../src/pet.h"
#include <algorithm>
#include <stdio.h>
#include <vector>

static BtlFighter fighter(int16_t dex, uint8_t lvl, uint8_t trained) {
  const DexEntry &d = DEX_TBL[dex];
  BtlFighter f;
  f.dex = dex;
  f.level = lvl;
  f.hp = f.maxHp = btlMaxHp(d.bHp, lvl);
  f.atk = btlStat(d.bAtk, 100, lvl, trained);
  f.def = btlStat(d.bDef, 100, lvl, 0);
  f.spe = btlStat(d.bSpe, 100, lvl, 0);
  return f;
}

// plays along the shortest path until it falls; returns the floor reached
static int botDepth(int16_t dex, uint8_t lvl, uint8_t trained, uint32_t seed) {
  static DnState s;
  dnStart(s, fighter(dex, lvl, trained), seed);
  for (int i = 0; i < 6000 && !s.dead; i++) {
    int use = dnBotUse(s);  // the finds, as DNBOT uses them
    if (use >= 0) {
      if (dnUse(s, use) != DN_USED) return -1;
      continue;
    }
    int8_t dx = 0, dy = 0;
    if (!dnBotDir(s, dx, dy) || !dnStep(s, dx, dy)) return -1;
  }
  return s.floor;
}

static int medianDepth(int16_t dex, uint8_t lvl, uint8_t trained) {
  std::vector<int> d;
  for (uint32_t i = 1; i <= 101; i++) d.push_back(botDepth(dex, lvl, trained, i * 2654435761u));
  std::sort(d.begin(), d.end());
  return d[50];
}

TEST(dungeon, stairs_are_always_reachable) {
  static DnState s;
  for (uint32_t seed = 1; seed <= 500; seed++) {
    dnStart(s, fighter(1, 20, 0), seed * 2654435761u);
    int8_t dx, dy;
    CHECK(dnWalkable(s, s.x, s.y));
    CHECK(dnBotDir(s, dx, dy));
    for (int x = 0; x < DN_W; x++) CHECK(s.map[0][x] == DN_WALL && s.map[DN_H - 1][x] == DN_WALL);
    for (int y = 0; y < DN_H; y++) CHECK(s.map[y][0] == DN_WALL && s.map[y][DN_W - 1] == DN_WALL);
  }
}

TEST(dungeon, rivals_spawn_far_away_and_on_the_floor) {
  static DnState s;
  for (uint32_t seed = 1; seed <= 200; seed++) {
    dnStart(s, fighter(25, 30, 0), seed * 2654435761u);
    for (auto &m : s.mon) {
      if (!m.on) continue;
      CHECK(dnWalkable(s, m.x, m.y));
      CHECK(abs(m.x - s.x) + abs(m.y - s.y) >= 4);
      CHECK(DEX_TBL[m.f.dex].rarity != R_LEGENDARY);
      CHECK(btlMinLevel(m.f.dex) <= m.f.level);
    }
  }
}

TEST(dungeon, walls_do_not_use_up_the_turn) {
  static DnState s;
  dnStart(s, fighter(1, 20, 0), 7);
  for (auto &m : s.mon) m.on = false;
  s.map[s.y][s.x + 1] = DN_WALL;
  int x = s.x;
  CHECK(!dnStep(s, 1, 0));
  CHECK_EQ((int)s.x, x);
}

// a finger's way: the side it's furthest to; on your Pokemon none; held near a diagonal, the way it was going stays
// until it's clearly the other (Fedor, 2026-12-12: quick taps on the Knomi went the wrong way, so a held finger walks)
TEST(dungeon, a_finger_walks_toward_its_side) {
  int8_t x = 9, y = 9;
  CHECK(!dnTouchDir(0, 0, 0, 0, x, y));
  CHECK(!dnTouchDir(25, -25, 0, 0, x, y));  // on your Pokemon
  CHECK(dnTouchDir(150, 20, 0, 0, x, y) && x == 1 && y == 0);
  CHECK(dnTouchDir(-150, 20, 0, 0, x, y) && x == -1 && y == 0);
  CHECK(dnTouchDir(20, 150, 0, 0, x, y) && x == 0 && y == 1);
  CHECK(dnTouchDir(20, -150, 0, 0, x, y) && x == 0 && y == -1);
  CHECK(dnTouchDir(100, 110, 0, 0, x, y) && x == 0 && y == 1);  // a tap just past the diagonal: down
  CHECK(dnTouchDir(100, 110, 1, 0, x, y) && x == 1 && y == 0);  // held going right: still right
  CHECK(dnTouchDir(100, 140, 1, 0, x, y) && x == 0 && y == 1);  // clearly below: down
  CHECK(dnTouchDir(-110, -100, 0, -1, x, y) && x == 0 && y == -1);  // held going up: still up
  CHECK(dnTouchDir(-140, -100, 0, -1, x, y) && x == -1 && y == 0);
  CHECK(dnTouchDir(-100, 120, 1, 0, x, y) && x == -1 && y == 0);  // slid across to the left: sideways, so left
  CHECK(dnTouchDir(-100, 140, 1, 0, x, y) && x == 0 && y == 1);  // past 4:3 there: down
}

TEST(dungeon, attack_by_entering_the_rivals_tile) {
  static DnState s;
  dnStart(s, fighter(4, 30, 0), 11);
  for (auto &m : s.mon) m.on = false;
  s.map[s.y][s.x + 1] = DN_FLOOR;
  s.mon[0].f = btlMakeWild(1, 10, 80);
  s.mon[0].x = s.x + 1;
  s.mon[0].y = s.y;
  s.mon[0].on = true;
  int x = s.x;
  uint16_t hp = s.mon[0].f.hp;
  CHECK(dnStep(s, 1, 0));
  CHECK_EQ((int)s.x, x);
  CHECK_EQ(s.hits[0].mine, true);
  CHECK(!s.mon[0].on || s.mon[0].f.hp < hp);
  CHECK_MSG(strcmp(MOVE_TBL[s.hits[0].move].name, "EMBER") == 0 || strcmp(MOVE_TBL[s.hits[0].move].name, "SLASH") == 0,
            "uses its best move");
}

// (Fedor, 2026-12-14: a Porygon met a Gastly, neither could touch the other, "impossible to beat and im stuck")
TEST(dungeon, every_rival_is_one_you_can_hurt) {
  static DnState s;
  // Porygon and Rattata (Normal) can't touch a Ghost; Gastly's Ghost moves can't touch a Normal or Psychic one; a
  // Pikachu under 16 knows only Thunder Shock, nothing to a Ground one; Charmander for one that can touch them all
  const struct { int16_t dex; uint8_t lvl; } PETS[] = { { 137, 10 }, { 19, 6 }, { 92, 12 }, { 25, 8 }, { 4, 10 } };
  int ghostsMet = 0;
  for (auto &p : PETS)
    for (uint32_t seed = 1; seed <= 150; seed++) {
      dnStart(s, fighter(p.dex, p.lvl, 0), seed * 2654435761u);
      for (int fl = 0; fl < 12; fl++) {
        for (auto &m : s.mon) {
          if (!m.on) continue;
          uint8_t id = dnBestMove(s, m.f);
          uint16_t d = btlDamage(s.me.level, MOVE_TBL[id], s.me.atk, m.f.def, DEX_TBL[s.me.dex].type,
                                 DEX_TBL[m.f.dex].type, 85);
          CHECK_MSG(d > 0, "a rival your moves can't touch");
          if (d == 0) printf("    pet %d lv %d meets %d on floor %d (seed %u)\n", p.dex, p.lvl, m.f.dex, s.floor, seed);
          if (p.dex == 4 && DEX_TBL[m.f.dex].type == TY_GHOST) ghostsMet++;
        }
        s.floor++;
        dnNewFloor(s);
      }
    }
  CHECK_MSG(ghostsMet > 0, "a pet that can touch Ghosts still meets them");
}

TEST(dungeon, adjacent_rival_hits) {
  static DnState s;
  dnStart(s, fighter(4, 30, 0), 11);
  for (auto &m : s.mon) m.on = false;
  s.mon[0].f = btlMakeWild(1, 30, 80);
  s.mon[0].x = s.x;
  s.mon[0].y = s.y;
  s.mon[0].on = true;  // not the same tile; it is repositioned below
  s.map[s.y][s.x + 1] = DN_FLOOR;
  s.mon[0].x = s.x + 1;
  uint16_t hp = s.me.hp;
  dnFoesAct(s);
  CHECK(s.me.hp < hp);
}

// a floor of its own: a corridor across the middle and one down it, you where they cross at (10, 7), nobody on it
// and nothing lying
static void corridor(DnState &s) {
  for (auto &m : s.mon) m.on = false;
  for (auto &f : s.find) f.on = false;
  for (int y = 0; y < DN_H; y++)
    for (int x = 0; x < DN_W; x++) s.map[y][x] = DN_WALL;
  for (int x = 1; x < DN_W - 1; x++) s.map[7][x] = DN_FLOOR;
  for (int y = 1; y < DN_H - 1; y++) s.map[y][10] = DN_FLOOR;
  s.x = 10;
  s.y = 7;
}
static void putMon(DnState &s, int i, int x, int y) {
  s.mon[i].f = btlMakeWild(1, 10, 80);
  s.mon[i].x = x;
  s.mon[i].y = y;
  s.mon[i].on = true;
}

TEST(dungeon, finds_go_in_the_bag_and_stairs_descend) {
  static DnState s;
  dnStart(s, fighter(7, 20, 0), 3);
  corridor(s);
  s.me.hp = 1;
  s.find[0] = { (int8_t)(s.x + 1), s.y, true, DN_ORAN };
  CHECK(dnStep(s, 1, 0));
  CHECK_EQ((int)s.got, (int)DN_ORAN);
  CHECK_EQ((int)s.bagN, 1);
  CHECK_EQ((int)s.me.hp, 1);  // not eaten: kept for when it's wanted
  CHECK(!s.find[0].on);
  CHECK_EQ((int)dnUse(s, 0), (int)DN_USED);
  CHECK_EQ((int)s.used, (int)DN_ORAN);
  CHECK_EQ((int)s.bagN, 0);
  CHECK(s.me.hp > 1);
  uint16_t hp = s.me.hp;
  corridor(s);
  s.map[s.y][s.x + 1] = DN_STAIRS;
  CHECK(dnStep(s, 1, 0));
  CHECK(s.descended);
  CHECK_EQ((int)s.floor, 2);
  CHECK(s.me.hp > hp);
}

TEST(dungeon, a_full_bag_leaves_it_lying) {
  static DnState s;
  dnStart(s, fighter(7, 20, 0), 5);
  corridor(s);
  for (int i = 0; i < DN_BAG; i++) s.bag[s.bagN++] = DN_RAZZ;
  s.find[0] = { (int8_t)(s.x + 1), s.y, true, DN_REPEL };
  CHECK(dnStep(s, 1, 0));
  CHECK_EQ((int)s.got, -1);
  CHECK_EQ((int)s.full, (int)DN_REPEL);
  CHECK(s.find[0].on);
  CHECK_EQ((int)s.bagN, DN_BAG);
  CHECK_EQ((int)dnUse(s, 1), (int)DN_USED);  // room again: walking back on picks it up
  CHECK(dnStep(s, -1, 0));
  CHECK(dnStep(s, 1, 0));
  CHECK_EQ((int)s.got, (int)DN_REPEL);
  CHECK_EQ((int)s.bag[DN_BAG - 1], (int)DN_REPEL);  // in the order picked up
}

TEST(dungeon, using_takes_no_turn_and_useless_ones_stay) {
  static DnState s;
  dnStart(s, fighter(4, 30, 0), 11);
  corridor(s);
  putMon(s, 0, s.x + 1, s.y);
  uint16_t hp = s.me.hp;
  s.bag[0] = DN_ORAN;  // on full HP
  s.bag[1] = DN_RAZZ;
  s.bagN = 2;
  CHECK_EQ((int)dnUse(s, 0), (int)DN_NOT_NOW);
  CHECK_EQ((int)s.bagN, 2);
  CHECK_EQ((int)dnUse(s, 1), (int)DN_USED);
  CHECK_EQ(s.me.hp, hp);  // the rival next to you didn't get a turn
  CHECK_EQ((int)s.mon[0].x, s.x + 1);
  CHECK_EQ((int)s.bagN, 1);
  CHECK_EQ((int)s.bag[0], (int)DN_ORAN);
  CHECK_EQ((int)dnUse(s, 5), (int)DN_NO_SLOT);
  s.me.hp = 1;  // the Oran Berry, wanted now
  CHECK_EQ((int)dnUse(s, 0), (int)DN_USED);
  CHECK_EQ((int)s.me.hp, 1 + s.me.maxHp * DN_BERRY_PCT / 100);
  s.bag[0] = DN_PINAP;
  s.bagN = 1;
  CHECK_EQ((int)dnUse(s, 0), (int)DN_USED);
  CHECK(s.way);
  s.bag[0] = DN_PINAP;
  s.bagN = 1;
  CHECK_EQ((int)dnUse(s, 0), (int)DN_NOT_NOW);  // already shown
}

TEST(dungeon, razz_berry_hits_twice_as_hard_three_times) {
  static DnState a, b;
  dnStart(a, fighter(4, 30, 0), 21);
  corridor(a);
  putMon(a, 0, a.x + 1, a.y);
  a.mon[0].f.hp = a.mon[0].f.maxHp = 60000;  // (it stays up for every hit)
  a.mon[0].f.atk = 1;
  b = a;
  b.bag[0] = DN_RAZZ;
  b.bagN = 1;
  CHECK_EQ((int)dnUse(b, 0), (int)DN_USED);
  CHECK_EQ((int)b.power, DN_POWER_HITS);
  for (int i = 0; i < DN_POWER_HITS + 1; i++) {
    CHECK(dnStep(a, 1, 0));
    CHECK(dnStep(b, 1, 0));
    uint16_t da = a.hits[0].dmg, db = b.hits[0].dmg;  // the same rolls: the same seed and steps
    if (i < DN_POWER_HITS) CHECK_EQ((int)db, (int)da * DN_POWER_MULT);
    else CHECK_EQ((int)db, (int)da);
  }
  CHECK_EQ((int)b.power, 0);
}

TEST(dungeon, repel_keeps_them_away_for_its_steps) {  // (Fedor: "longer than 20 steps")
  static DnState s;
  dnStart(s, fighter(4, 30, 0), 31);
  corridor(s);
  int x0 = s.x;
  putMon(s, 0, x0 - 1, s.y);  // right behind you, and it would follow
  s.bag[0] = DN_REPEL;
  s.bagN = 1;
  CHECK_EQ((int)dnUse(s, 0), (int)DN_USED);
  CHECK_EQ((int)s.repel, DN_REPEL_STEPS);
  uint16_t hp = s.me.hp;
  dnFoesAct(s);  // next to you, it doesn't hit
  CHECK_EQ(s.me.hp, hp);
  CHECK(dnStep(s, 1, 0));
  CHECK_EQ((int)s.mon[0].x, x0 - 1);  // nor follow
  CHECK_EQ((int)s.repel, DN_REPEL_STEPS - 1);
  for (int i = 1; i < DN_REPEL_STEPS; i++) {  // back and forth till it runs out
    CHECK(dnStep(s, i % 2 ? -1 : 1, 0));
    CHECK_EQ((int)s.mon[0].x, x0 - 1);
  }
  CHECK_EQ((int)s.repel, 0);
  CHECK_EQ(s.me.hp, hp);
  s.x = x0 + 2;  // run out: it follows again (4 tiles off, it sees you)
  CHECK(dnStep(s, 1, 0));
  CHECK_EQ((int)s.mon[0].x, x0);
}

TEST(dungeon, floors_have_finds_on_the_floor) {
  static DnState s;
  int kinds[DN_KINDS] = {}, floors = 0;
  for (uint32_t seed = 1; seed <= 400; seed++) {
    dnStart(s, fighter(25, 30, 0), seed * 2654435761u);
    floors++;
    int here = 0;
    for (auto &f : s.find) {
      if (!f.on) continue;
      CHECK(dnWalkable(s, f.x, f.y));
      CHECK(s.map[f.y][f.x] != DN_STAIRS);
      CHECK(!(f.x == s.x && f.y == s.y));
      CHECK(dnMonAt(s, f.x, f.y) < 0);
      CHECK(f.kind < DN_KINDS);
      kinds[f.kind]++;
      here++;
    }
    CHECK(here <= DN_FINDS);
    CHECK(!s.way && s.bagN == 0 && !s.repel && !s.power);
    CHECK_EQ((int)s.map[s.stairsY][s.stairsX], (int)DN_STAIRS);
  }
  for (int k = 0; k < DN_KINDS; k++) CHECK_MSG(kinds[k] > 10, "every kind turns up");
  CHECK(kinds[DN_ORAN] > kinds[DN_RAZZ] && kinds[DN_ORAN] > kinds[DN_PINAP]);  // the one that heals, most often
  CHECK_RANGE((kinds[DN_REPEL] + kinds[DN_CANDY]) * 100 / floors, 28, 45);  // a Repel or a Candy on a floor in 3
  CHECK_RANGE(kinds[DN_REPEL] * 100 / (kinds[DN_REPEL] + kinds[DN_CANDY]), 35, 65);  // as likely
}

TEST(dungeon, candy_two_tiles_a_step_till_the_stairs) {  // (Fedor: "each click in a direction moves you two spaces")
  static DnState s;
  dnStart(s, fighter(4, 30, 0), 51);
  corridor(s);
  s.bag[0] = DN_CANDY;
  s.bagN = 1;
  CHECK_EQ((int)dnUse(s, 0), (int)DN_USED);
  CHECK(s.fast);
  s.bag[0] = DN_CANDY;  // one running: the next stays in the bag
  s.bagN = 1;
  CHECK_EQ((int)dnUse(s, 0), (int)DN_NOT_NOW);
  s.bagN = 0;
  CHECK(dnStep(s, 1, 0));  // along the corridor: two at a time
  CHECK_EQ((int)s.x, 12);
  CHECK(dnStep(s, 1, 0));
  CHECK_EQ((int)s.x, 14);
  CHECK(dnStep(s, -1, 0));
  CHECK(dnStep(s, -1, 0));
  CHECK_EQ((int)s.x, 10);
  s.x = 11;  // where a way opens to the side (the corridor down): it stops there, not past it
  CHECK(dnStep(s, -1, 0));
  CHECK_EQ((int)s.x, 10);
  CHECK(dnStep(s, 0, 1));  // down that corridor: two at a time again
  CHECK_EQ((int)s.y, 9);
  s.x = 10;
  s.y = 7;
  putMon(s, 0, 12, 7);  // one in the way: as far as the tile before it
  CHECK(dnStep(s, 1, 0));
  CHECK_EQ((int)s.x, 11);
  for (int i = 0; i < s.hitCount; i++) CHECK_MSG(!s.hits[i].mine, "no hit on the way");
  s.mon[0].on = false;
  s.x = 18;  // the corridor's end: as far as the wall
  CHECK(dnStep(s, 1, 0));
  CHECK_EQ((int)s.x, 19);
  s.x = 10;
  s.find[0] = { 11, 7, true, DN_ORAN };  // a find: picked up, and it stops there
  CHECK(dnStep(s, 1, 0));
  CHECK_EQ((int)s.x, 11);
  CHECK_EQ((int)s.got, (int)DN_ORAN);
  s.x = 10;
  s.map[7][12] = DN_STAIRS;  // the stairs on the second tile: down, and the Candy's floor is over
  CHECK(dnStep(s, 1, 0));
  CHECK(s.descended);
  CHECK_EQ((int)s.floor, 2);
  CHECK(!s.fast);
}

TEST(dungeon, the_way_lasts_one_floor) {
  static DnState s;
  dnStart(s, fighter(7, 20, 0), 9);
  corridor(s);
  s.bag[0] = DN_PINAP;
  s.bagN = 1;
  CHECK_EQ((int)dnUse(s, 0), (int)DN_USED);
  CHECK(s.way);
  s.map[s.y][s.x + 1] = DN_STAIRS;
  CHECK(dnStep(s, 1, 0));
  CHECK(s.descended);
  CHECK(!s.way);
}

TEST(dungeon, training_and_evolving_reaches_deeper) {
  int fresh = medianDepth(1, 5, 0), mid = medianDepth(2, 20, 20), strong = medianDepth(3, 40, 40), wrecked = medianDepth(129, 5, 0);
  printf("  medians: new %d, mid %d, strong %d, magikarp %d\n", fresh, mid, strong, wrecked);
  CHECK_RANGE(fresh, 2, 12);
  CHECK_RANGE(mid, 4, 20);
  CHECK_RANGE(strong, 5, 30);
  CHECK(strong >= fresh);
  CHECK_MSG(medianDepth(1, 20, 60) > medianDepth(1, 20, 0), "training makes a difference");
}

TEST(dungeon, record_is_saved_and_old_saves_unchanged) {
  mockNvsReset();
  Pet p;
  p.begin();
  p.chooseStarter(1);
  p.eggTap(); p.eggTap(); p.eggTap();
  CHECK_EQ((int)p.dungeonHi, 0);
  p.dungeonResult(4);
  p.dungeonResult(2);
  CHECK_EQ((int)p.dungeonHi, 4);
  Pet q;
  q.begin();
  CHECK_EQ((int)q.dungeonHi, 4);
}
