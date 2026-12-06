// Rush Defend's rules (rushdefend.h): the field on the round screen, the waves, yours' attack (its reach, its way,
// twice a second), the hearts, the wave bonus, the special move, the type matchups, the lines swapped in, and whole
// games played by a bot that plays like a person: hard at about two minutes (Fedor: "I'd like game to get really
// challenging around 2 minutes"), and how far apart the 151 end up with the matchups off, full, and only the good side.
#include <algorithm>
#include <math.h>
#include <stdio.h>
#include <vector>
#include "framework.h"
#include "shim/Arduino.h"
#include "../src/rushdefend.h"

static const float DT = 1.0f / 30;

// a game with nothing spawning (the first wave held off), for placing foes by hand
static void quiet(RdState &s, int16_t me = 4, uint8_t types = RD_TYPES_OFF) {
  rdStart(s, 7, me, rdType(me), types);
  s.nextWaveT = 1e9f;
  s.wave = 1;
  s.waveDone[1] = true;  // (no wave bonus for the ones placed by hand)
}
static int place(RdState &s, int16_t dex, uint8_t cls, float x, float y, float v = 0) {
  for (int i = 0; i < RD_MAX; i++)
    if (!s.f[i].on) {
      RdFoe &e = s.f[i];
      memset(&e, 0, sizeof(e));
      e.on = true, e.cls = cls, e.dex = dex, e.x = x, e.y = y, e.v = v, e.hp = (int8_t)RD_HP[cls], e.wave = s.wave;
      s.waveAlive[s.wave]++;
      return i;
    }
  return -1;
}
static uint32_t run(RdState &s, float secs, float tilt = 0) {
  uint32_t ev = 0;
  for (float t = 0; t < secs; t += DT) ev |= rdStep(s, DT, tilt);
  return ev;
}

TEST(rushdefend, the_field_and_yours_walk_fit_the_round_screen) {
  // yours' whole sprite (about 50 px wide, 64 tall at most) inside the circle wherever it walks
  for (int x : { RD_ME_X0, RD_ME_X1 }) {
    int side = x < 233 ? -1 : 1;
    CHECK(hypotf(x - 233 + side * 20, RD_ME_Y - 233) <= 233);       // its feet
    CHECK(hypotf(x - 233 + side * 26, RD_ME_Y - 30 - 233) <= 233);  // its middle
    CHECK(hypotf(x - 233, RD_ME_Y + 4 - 233) <= 233);               // its shadow
  }
  CHECK(RD_ME_X0 <= RD_X0 && RD_ME_X1 >= RD_X1 - 4);  // it can stand under every one that comes
  for (int x : { RD_X0, RD_X1 }) CHECK(hypotf(x - 233, RD_GRASS_Y - 233) <= 220);  // they come out inside the circle
  CHECK(RD_GRASS_Y < RD_OUT_Y && RD_OUT_Y < RD_REACH_Y && RD_REACH_Y < RD_LINE_Y && RD_LINE_Y < RD_ME_Y);
}

TEST(rushdefend, waves_grow_by_two_with_evolved_ones_from_the_third_and_a_big_one_every_fourth) {
  CHECK(rdWaveCount(1) == 6 && rdWaveCount(2) == 8 && rdWaveCount(8) == 20);
  CHECK(rdWaveEvo(1) == 0 && rdWaveEvo(2) == 0 && rdWaveEvo(3) == 2 && rdWaveEvo(8) == 7);
  CHECK(!rdWaveBig(1) && !rdWaveBig(3) && rdWaveBig(4) && rdWaveBig(8) && !rdWaveBig(9));
  CHECK(rdWaveV(1) == RD_V0 && rdWaveV(2) > rdWaveV(1) && rdWaveV(200) == RD_VMAX);
  RdState s;
  rdStart(s, 3, 25, TY_ELECTRIC, RD_TYPES_OFF);
  CHECK(s.lines[0] == 0 && RD_LINES[0].basic == 19);  // Rattata's line first
  for (int i = 1; i < RD_LINES_ON; i++) CHECK(s.lines[i] < RD_EARLY && s.lines[i] != 0);
  uint32_t ev = run(s, 0.7f);
  CHECK((ev & RDE_WAVE) && s.wave == 1);
  run(s, RD_SPAWN_S);
  CHECK(s.waveSpawned == 6);
  int basics = 0;
  for (const RdFoe &e : s.f)
    if (e.on) {
      basics += e.cls == RD_BASIC;
      CHECK(e.x >= RD_X0 && e.x <= RD_X1 && e.y >= RD_GRASS_Y);
      bool ofLine = false;
      for (uint8_t l : s.lines) ofLine = ofLine || e.dex == RD_LINES[l].basic;
      CHECK(ofLine);
    }
  CHECK(basics == 6);
  // left alone, wave 2 comes 15 s after wave 1
  ev = run(s, RD_WAVE_S - RD_SPAWN_S);
  CHECK(s.wave == 2);
}

TEST(rushdefend, it_attacks_by_itself_twice_a_second_the_first_one_in_its_way_and_in_reach) {
  RdState s;
  quiet(s);
  s.meX = 200;
  int far = place(s, 19, RD_BASIC, 200, RD_REACH_Y - 20);  // not in reach yet
  int aside = place(s, 19, RD_BASIC, 200 + RD_HIT_HALF + 4, 330);  // in reach, not in its way
  uint32_t ev = run(s, 1.0f);
  CHECK(!(ev & RDE_SHOT) && s.f[far].hp == 2 && s.f[aside].hp == 2);
  int evo = place(s, 20, RD_EVO, 205, 300);
  int low = place(s, 19, RD_BASIC, 196, 340);  // the lower one is first in its way
  CHECK(rdTarget(s) == low);
  ev = run(s, 0.3f);
  CHECK((ev & RDE_SHOT) && (ev & RDE_KO) && s.f[low].koT > 0 && s.score == 10);
  CHECK(s.meter == 1 && s.kos == 1);
  ev = run(s, 1.2f);  // then the evolved one: two hits, half a second apart
  CHECK(s.f[evo].koT > 0 && s.score == 35 && s.meter == 3);
  // a big one: eight hits, 100 points, 5 on the meter
  RdState b;
  quiet(b);
  b.meX = 300;
  int big = place(b, 143, RD_BIG, 300 + RD_HIT_HALF_BIG - 2, 300);
  run(b, 3.0f);
  CHECK(RD_HP[RD_BIG] == 16 && b.f[big].hp == 16 - 2 * 6 && b.f[big].koT <= 0);  // six hits in three seconds (the first at once)
  run(b, 1.1f);
  CHECK(b.f[big].koT > 0 && b.score == 100 && b.meter == 5 && b.bigsKo == 1);
}

TEST(rushdefend, steering_walks_yours_along_the_bottom_within_its_reach) {
  RdState s;
  quiet(s);
  float x0 = s.meX;
  rdStep(s, 0.5f, 1);
  CHECK(fabsf(s.meX - (x0 + RD_ME_V * 0.5f)) < 0.01f || s.meX == RD_ME_X1);
  run(s, 3, 1);
  CHECK(s.meX == RD_ME_X1);
  run(s, 3, -1);
  CHECK(s.meX == RD_ME_X0);
  run(s, 0.1f, -5);  // (a tilt past full is full)
  CHECK(s.meX == RD_ME_X0 && s.meTilt == -1);
}

TEST(rushdefend, one_reaching_the_lip_gets_past_and_costs_a_heart_a_big_one_two_three_and_its_over) {
  RdState s;
  quiet(s);
  s.meX = RD_ME_X0;
  place(s, 19, RD_BASIC, 300, RD_LINE_Y - 5, 20);
  uint32_t ev = run(s, 0.5f);
  CHECK((ev & RDE_PAST) && s.hearts == 2 && s.pastN == 1 && s.pastDex == 19 && s.pastT > 0);
  place(s, 143, RD_BIG, 300, RD_LINE_Y - 2, 20);
  ev = run(s, 0.5f);
  CHECK((ev & RDE_PAST) && (ev & RDE_END) && s.hearts == 0 && s.phase == RDP_END);
  float t = s.t;
  CHECK(rdStep(s, DT, 1) == 0 && s.t == t);  // over: nothing moves
  CHECK(rdSpecial(s) == 0);
}

TEST(rushdefend, a_wave_all_knocked_out_earns_its_bonus_and_brings_the_next_one_sooner) {
  RdState s;
  rdStart(s, 5, 4, TY_FIRE, RD_TYPES_OFF);
  run(s, 0.7f);
  CHECK(s.wave == 1);
  run(s, RD_SPAWN_S + 0.1f);  // all six out
  CHECK(s.waveSpawned == s.waveTotal);
  uint32_t ev = 0;
  for (RdFoe &e : s.f)
    if (e.on && e.koT <= 0) ev |= rdHurt(s, e, 2, false);
  CHECK((ev & RDE_CLEAR) && s.clearWave == 1 && s.clearBonus == RD_WAVE_BONUS && s.score == 6 * 10 + RD_WAVE_BONUS * 1);
  CHECK(s.nextWaveT <= s.t + RD_CLEAR_GAP_S + 0.001f);
  ev = run(s, RD_CLEAR_GAP_S + 0.1f);
  CHECK((ev & RDE_WAVE) && s.wave == 2);
  // a wave with one past: over all the same (WAVE 2 CLEAR!), but no bonus
  run(s, RD_SPAWN_S + 0.1f);
  bool first = true;
  for (RdFoe &e : s.f)
    if (e.on && e.koT <= 0) {
      if (first) e.y = RD_LINE_Y - 0.1f, first = false;
      else e.y = RD_GRASS_Y, e.v = 0;
    }
  run(s, 0.1f);
  uint32_t score = s.score, left = 0;  // (yours has knocked some down already: it reaches the whole field)
  ev = 0;
  for (RdFoe &e : s.f)
    if (e.on && e.koT <= 0) ev |= rdHurt(s, e, 2, false), left++;
  CHECK(left > 0 && (ev & RDE_CLEAR) && s.clearWave == 2 && s.clearBonus == 0 && s.score == score + left * 10 && s.hearts == 2);
}

TEST(rushdefend, the_special_fills_from_knock_outs_hits_everything_out_of_the_grass_and_pushes_the_rest_back) {
  RdState s;
  quiet(s, 4, RD_TYPES_OFF);
  CHECK(rdSpecial(s) == 0);  // none kept
  s.meter = RD_METER - 1;
  s.meX = 200;
  place(s, 19, RD_BASIC, 200, 330);
  uint32_t ev = run(s, 0.3f);
  CHECK((ev & RDE_READY) && s.charges == 1 && s.meter == 0);  // one kept, the meter toward the next
  int a = place(s, 19, RD_BASIC, 150, 200);
  int b = place(s, 20, RD_EVO, 250, 250);
  int c = place(s, 143, RD_BIG, 300, 300);
  int g = place(s, 21, RD_BASIC, 330, RD_OUT_Y - 10);  // still in the grass: out of its reach
  uint32_t score = s.score;
  ev = rdSpecial(s);
  CHECK((ev & RDE_SPECIAL) && (ev & RDE_KO) && s.charges == 0 && s.specialT > 0 && s.specials == 1);
  CHECK(s.f[a].koT > 0 && s.f[b].koT > 0 && s.f[a].special && s.f[b].special);
  CHECK(s.f[c].koT <= 0 && s.f[c].hp == RD_HP[RD_BIG] - 6 && s.f[c].y == 300 - RD_SPECIAL_PUSH);
  CHECK(s.f[g].hp == 2 && s.f[g].y == RD_OUT_Y - 10);
  CHECK(s.score == score + 10 + 25 && s.meter == 0);  // points as usual, nothing on the meter
  CHECK(rdSpecial(s) == 0);  // used
  run(s, RD_SPECIAL_S + 0.1f);
  CHECK(s.specialT == 0);
}

// specials stack, up to three, the meter filling toward the next (Fedor: "It would be great if you can stack specials,
// save them for a pinch"); each kept has its moment on the screen from then; one kept and one near the ridge, a nudge
// at most every RD_NUDGE_S (Fedor: "you kind of forget that you have this superpower"), none when it's quiet
TEST(rushdefend, specials_stack_up_to_three_and_one_kept_is_nudged_in_a_pinch) {
  RdState s;
  quiet(s, 7, RD_TYPES_OFF);
  CHECK(s.readyT == 0 && s.charges == 0);
  s.meter = RD_METER - 1;
  s.meX = 200;
  place(s, 19, RD_BASIC, 200, 330);
  uint32_t ev = 0;
  int steps = 0;
  while (!(ev & RDE_READY) && steps++ < 60) ev = rdStep(s, DT, 0);
  CHECK((ev & RDE_READY) && s.charges == 1 && s.readyT > 0 && s.readyT < DT);
  s.meter = RD_METER - 2;  // an evolved one fills it past full: the second kept, the one over toward the third
  int evo = place(s, 20, RD_EVO, 200, 330);
  ev = run(s, 1.2f);
  CHECK(s.f[evo].koT > 0 && (ev & RDE_READY) && s.charges == 2 && s.meter == 0);
  CHECK((rdFill(s) & RDE_READY) && s.charges == RD_CHARGES && s.meter == 0);  // a test copy's RDFULL: the third
  CHECK(rdFill(s) == 0);                                                     // no more than three
  place(s, 19, RD_BASIC, 200, 330);
  run(s, 1.0f);
  CHECK(s.charges == RD_CHARGES && s.meter == 0);  // three kept: knock-outs don't fill it
  // quiet: no nudge
  CHECK(!(run(s, 2 * RD_NUDGE_S) & RDE_NUDGE));
  // one near the ridge (away from yours: not knocked out): a nudge now, then one each RD_NUDGE_S, the same at 12 fps
  int near = place(s, 19, RD_BASIC, 330, RD_LINE_Y - RD_PINCH_PX + 5);
  int nudges = 0;
  for (float t = 0; t < 2 * RD_NUDGE_S - 0.1f; t += DT) {
    s.f[near].y = RD_LINE_Y - RD_PINCH_PX + 5;  // (held there)
    nudges += (rdStep(s, DT, 0) & RDE_NUDGE) ? 1 : 0;
  }
  CHECK(nudges == 2);
  CHECK(s.nudgeT > 0);
  nudges = 0;
  for (float t = 0; t < 2 * RD_NUDGE_S; t += 1 / 12.0f) {
    s.f[near].y = RD_LINE_Y - RD_PINCH_PX + 5;
    nudges += (rdStep(s, 1 / 12.0f, 0) & RDE_NUDGE) ? 1 : 0;
  }
  CHECK(nudges == 2);
  // let go one at a time: each one fewer, the moment over only with the last
  CHECK((rdSpecial(s) & RDE_SPECIAL) && s.charges == 2 && s.readyT > 0);
  CHECK((rdSpecial(s) & RDE_SPECIAL) && s.charges == 1 && s.readyT > 0);
  CHECK((rdSpecial(s) & RDE_SPECIAL) && s.charges == 0 && s.readyT == 0);
  CHECK(rdSpecial(s) == 0);
  place(s, 19, RD_BASIC, 330, RD_LINE_Y - RD_PINCH_PX + 5);
  CHECK(!(rdStep(s, DT, 0) & RDE_NUDGE));  // none kept: no nudge
}

// tilting (Fedor: "using your finger or keyboard keys is MUCH more accurate"), a gentle tilt settles yours under the
// nearest one in reach; tilting harder, or away from it, it goes where it's tilted; a finger and the keys aren't snapped
TEST(rushdefend, a_gentle_tilt_snaps_yours_under_the_nearest_one) {
  RdState s;
  quiet(s, 4, RD_TYPES_OFF);
  s.meX = 200;
  int a = place(s, 19, RD_BASIC, 226, 200);
  s.f[a].hp = 100;  // (yours attacks it once it's under it: it stays out, for the next checks)
  run(s, 0.6f, 0);  // the keys or a finger, let go: it stays
  CHECK(s.meX == 200);
  for (float t = 0; t < 0.6f; t += DT) rdStep(s, DT, 0, true);  // tilt, held level: under it
  CHECK(fabsf(s.meX - s.f[a].x) < 1.5f);
  s.meX = 200;
  for (float t = 0; t < 0.6f; t += 1 / 12.0f) rdStep(s, 1 / 12.0f, 0, true);  // the same at 12 frames a second
  CHECK(fabsf(s.meX - s.f[a].x) < 1.5f);
  s.meX = 200;
  for (int i = 0; i < 3; i++) rdStep(s, DT, -0.3f, true);  // tilting away from it: away
  CHECK(s.meX < 200);
  s.meX = 150;
  rdStep(s, DT, 0, true);  // too far from it: no pull
  CHECK(s.meX == 150);
  s.meX = 200;
  float was = s.meX;
  rdStep(s, DT, 0.8f, true);  // tilting hard: its own speed, no more
  CHECK(fabsf(s.meX - (was + 0.8f * RD_ME_V * DT)) < 0.01f);
  s.f[a].y = RD_REACH_Y - 10;  // not in reach yet: no pull
  s.meX = 200;
  rdStep(s, DT, 0, true);
  CHECK(s.meX == 200);
  CHECK(tiltSnap(10, NAN, 0, DT, 100) == 10);
}

TEST(rushdefend, matchups_off_full_and_only_the_good_side) {
  CHECK(rdDamage(TY_WATER, TY_FIRE, RD_TYPES_OFF) == 2);
  CHECK(rdDamage(TY_WATER, TY_FIRE, RD_TYPES_FULL) == 4 && rdDamage(TY_WATER, TY_FIRE, RD_TYPES_UP) == 4);
  CHECK(rdDamage(TY_FIRE, TY_WATER, RD_TYPES_FULL) == 1 && rdDamage(TY_FIRE, TY_WATER, RD_TYPES_UP) == 2);
  CHECK(rdDamage(TY_NORMAL, TY_GHOST, RD_TYPES_FULL) == 1);  // immune counts as half: nothing is out of reach
  CHECK(rdDamage(TY_NORMAL, TY_GHOST, RD_TYPES_UP) == 2);
  RdState s;  // Squirtle's water on a Ponyta knocks out an evolved fire one in one hit
  quiet(s, 7, RD_TYPES_UP);
  s.meX = 200;
  int r = place(s, 78, RD_EVO, 200, 330);
  uint32_t ev = run(s, 0.3f);
  CHECK((ev & RDE_SUPER) && s.f[r].koT > 0);
}

TEST(rushdefend, a_line_is_swapped_for_a_new_one_every_other_wave_for_the_sprites_to_load) {
  RdState s;
  rdStart(s, 11, 1, TY_GRASS, RD_TYPES_OFF);
  uint8_t before[RD_LINES_ON];
  memcpy(before, s.lines, sizeof(before));
  uint32_t ev = 0;
  for (int k = 0; k < 3; k++) {  // waves 1..3, each knocked out as it comes
    s.nextWaveT = s.t;
    ev = rdStep(s, DT, 0);
    for (RdFoe &e : s.f) e.on = false;
  }
  CHECK(s.wave == 3 && (ev & RDE_LINES));
  int changed = 0;
  for (int i = 0; i < RD_LINES_ON; i++) changed += s.lines[i] != before[i];
  CHECK(changed == 1);
  for (int i = 0; i < RD_LINES_ON; i++)
    for (int j = i + 1; j < RD_LINES_ON; j++) CHECK(s.lines[i] != s.lines[j]);
}

// ----- whole games -----
struct RdGame { float t; uint8_t wave; uint32_t score; uint16_t specials, kos; };
static RdGame playBot(int16_t me, uint8_t types, uint32_t seed, float react = 0.25f, float err = 8, float dt = DT) {
  RdState s;
  rdStart(s, seed, me, rdType(me), types);
  RdBot b;
  uint32_t rnd = seed * 2654435761u + 1;
  while (s.phase == RDP_PLAY && s.t < 900) {
    if (rdBotSpecial(s)) rdSpecial(s);
    rdStep(s, dt, rdBotTilt(s, b, dt, rnd, react, err));
  }
  return { s.t, s.wave, s.score, s.specials, s.kos };
}
static float median(std::vector<float> v) {
  std::sort(v.begin(), v.end());
  return v[v.size() / 2];
}

TEST(rushdefend, a_person_on_a_small_screen_lasts_about_two_minutes_a_careful_player_longer) {
  // the bot as a person on the Knomi's small screen (0.9 s to react, 45 px out): when yours reached only the field's
  // lower half and a big one took 12 hits, it lost in wave 5, about 75 s in, as Fedor did on his Knomi ("I feel like
  // wave 5 is very intense too quickly ... you lose everytime we see one"). Now it's hard at about two minutes ("I'd
  // like game to get really challenging around 2 minutes"), and a careful player (0.25 s, 8 px) lasts well past that
  std::vector<float> person, careful, wave, sp;
  int past5 = 0;
  for (uint32_t seed = 1; seed <= 120; seed++) {
    RdGame g = playBot(4, RD_TYPES_OFF, seed, 0.9f, 45);
    person.push_back(g.t);
    wave.push_back(g.wave);
    sp.push_back(g.specials);
    past5 += g.wave > 5;
    careful.push_back(playBot(4, RD_TYPES_OFF, seed).t);
  }
  printf("    rush defend bot (Charmander, matchups off): a person %.0f s (wave %.0f, %.0f specials, %d%% past wave 5), "
         "careful %.0f s\n", median(person), median(wave), median(sp), past5 * 100 / 120, median(careful));
  CHECK(median(person) > 110 && median(person) < 160);
  CHECK(past5 >= 108);  // nine games in ten get past wave 5
  CHECK(median(careful) > median(person) + 30);
  CHECK(median(sp) >= 2);  // a few specials a game
}

// a sharp player's specials: kept for a pinch (one about to get past that won't fall in time), or let go when the third
// is kept and many are out (not to waste the meter)
static bool sharpSpecial(const RdState &s) {
  if (!s.charges) return false;
  int out = 0;
  for (int i = 0; i < RD_MAX; i++) {
    const RdFoe &e = s.f[i];
    if (!e.on || e.koT > 0 || e.y < RD_OUT_Y) continue;
    out++;
    float left = (RD_LINE_Y - e.y) / (e.v > 1 ? e.v : 1);  // s till it's past
    if (left < 1.2f && !(i == s.target && (e.hp + 1) / 2 <= 1)) return true;
  }
  return s.charges >= RD_CHARGES && out >= 8;
}
// every wave can be beaten if you're sharp (Fedor: "all the waves despite how hard they are should be 'possible' if you
// are on point and sharp"), from the 10th only with specials ("maybe waves 10 and on you can only beat with a special"):
// a sharp bot (0.12 s, 3 px) saving them for a pinch plays ten minutes, past wave 30; never letting one go, it's overrun
// by wave 11
TEST(rushdefend, every_wave_can_be_beaten_when_sharp_from_the_tenth_only_with_specials) {
  int lasted = 0, overrun = 0;
  for (uint32_t seed = 1; seed <= 20; seed++) {
    for (int use = 0; use < 2; use++) {
      RdState s;
      rdStart(s, seed, 4, rdType(4), RD_TYPES_OFF);
      RdBot b;
      uint32_t rnd = seed * 2654435761u + 1;
      while (s.phase == RDP_PLAY && s.t < 600) {
        if (use && sharpSpecial(s)) rdSpecial(s);
        rdStep(s, DT, rdBotTilt(s, b, DT, rnd, 0.12f, 3));
      }
      if (use) lasted += s.phase == RDP_PLAY && s.wave >= 30;
      else overrun += s.phase == RDP_END && s.wave <= 11;
    }
  }
  printf("    berry defend, a sharp bot: 10 minutes saving specials in %d of 20; overrun by wave 11 without in %d of 20\n",
         lasted, overrun);
  CHECK(lasted >= 19);
  CHECK(overrun >= 18);
}

TEST(rushdefend, the_same_game_at_any_frame_rate) {
  // the Knomi draws it at about 21 frames a second (45 to 49 ms a frame, measured 2026-12-05), the Mac at 60, and a
  // busy moment can drop lower: the game steps by the time each frame took, so it lasts as long at each. Played as a
  // person plays (since the waves stop growing, a careful player's games are long and turn on small edges)
  std::vector<float> at30, at12;
  for (uint32_t seed = 1; seed <= 60; seed++) {
    at30.push_back(playBot(4, RD_TYPES_OFF, seed, 0.9f, 45).t);
    at12.push_back(playBot(4, RD_TYPES_OFF, seed, 0.9f, 45, 1.0f / 12).t);
  }
  printf("    rush defend bot at 30 and 12 frames a second: %.0f s, %.0f s\n", median(at30), median(at12));
  CHECK(fabsf(median(at12) - median(at30)) < 8);
}

TEST(rushdefend, the_151_end_up_closer_with_only_the_good_side_of_the_matchups) {
  // each of the 151 played by the good bot, with the matchups off, full and only the good side: the gap between the
  // best and the worst species' median score
  const uint8_t modes[3] = { RD_TYPES_OFF, RD_TYPES_FULL, RD_TYPES_UP };
  float lo[3], hi[3];
  int16_t loDex[3], hiDex[3];
  for (int m = 0; m < 3; m++) {
    lo[m] = 1e9f, hi[m] = 0;
    for (int16_t d = 1; d <= 151; d++) {
      std::vector<float> sc;
      for (uint32_t seed = 1; seed <= 7; seed++) sc.push_back((float)playBot(d, modes[m], seed * 7919).score);  // (the same
                                                                                                      // waves for all)
      float md = median(sc);
      if (md < lo[m]) lo[m] = md, loDex[m] = d;
      if (md > hi[m]) hi[m] = md, hiDex[m] = d;
    }
    printf("    rush defend over the 151, matchups %s: worst %s %.0f, best %s %.0f (%.2fx)\n",
           m == 0 ? "off " : m == 1 ? "full" : "up  ", DEX_TBL[loDex[m]].name, lo[m], DEX_TBL[hiDex[m]].name, hi[m],
           hi[m] / lo[m]);
  }
  CHECK(hi[0] == lo[0]);                  // off: all the same (the same waves, the same hits)
  CHECK(lo[2] >= lo[0] * 0.95f);          // only the good side: nobody does worse than with them off (but for the
                                          // luck of a game that went another way)
  CHECK(hi[1] / lo[1] > hi[2] / lo[2]);   // full spreads them further than only the good side
}
