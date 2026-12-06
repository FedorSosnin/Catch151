#pragma once
#include <math.h>
#include <stdint.h>
#include <string.h>
#include "battle.h"
#include "dex.h"
#include "tiltsnap.h"

// Rush Defend (the tenth mini game): its rules without hardware (test/test_rushdefend.cpp); rushdefend_v2.h draws it
// and the sketch wires it in. Fedor's idea (2026-12-05): "Your raised pokemon walks on grassy ground at the bottom,
// facing the top of the screen ... Waves of pokemon come down from the top ... Once they get close enough, your pokemon
// auto-attacks forward, shown as a dotted line and a crosshair ... You earn points for each pokemon defeated, until
// you're overrun."
// The wild ones come out of the tall grass along the top in waves and walk down the field, between a sandstone hill on
// the left and a lake on the right, toward a low lip of land near the bottom (Fedor picked each from the mockups, the
// shared notes' wave-defend/). Yours walks left and right along the bottom, its back to you (tilt, a finger held to one
// side, the arrow keys), and attacks straight up by itself, twice a second, the first one in its way anywhere on the
// field (Fedor, after playing it: "allow our pokemon to shoot way further down the field"). Each one that reaches the
// lip gets past: a heart; three and the game is over. Knocking them out fills a bar under yours; full, it's a button
// with its move's name, as in a battle: a tap on it (the Knomi's button, Space) lets go of its special move.
// Waves grow every 15 s; about two minutes in, more walks in than yours can knock down (docs/RUSHDEFEND.md).

// ----- the field (screen px, the 466 canvas) -----
#define RD_X0 132          // the foes' middles: from the hill's foot...
#define RD_X1 348          // ...to the lake's bank
#define RD_ME_Y 396        // yours' feet: room under it for the special's button (rushdefend_v2.h)
#define RD_ME_X0 124       // where yours can walk (its middle)
#define RD_ME_X1 344
#define RD_GRASS_Y 98      // where they come out: their feet in the tall grass along the top
#define RD_OUT_Y 128       // out of the grass: the special reaches them from here
#define RD_REACH_Y 136     // past here yours' attack reaches them: just out of the grass, the whole field
#define RD_LINE_Y 348      // the lip: one whose feet reach it has got past

// ----- yours and its attack -----
#define RD_ME_V 260.0f     // px a second at full tilt
#define RD_FIRE_S 0.5f     // twice a second while one is in its way
#define RD_SHOT_V 900.0f   // the attack's pieces fly this fast (the hit lands when they get there)
#define RD_HIT_HALF 18     // in its way: its middle this near yours' (a big one RD_HIT_HALF_BIG)
#define RD_HIT_HALF_BIG 30
#define RD_HIT_S 0.16f     // a hit's white flash
#define RD_KO_S 0.5f       // a knocked out one fading
#define RD_HEARTS 3

// ----- the wild ones: HP in halves of a hit (a hit does 2; super effective 4, not very 1) -----
enum : uint8_t { RD_BASIC = 0, RD_EVO, RD_BIG };
static const uint8_t RD_HP[3] = { 2, 4, 16 };       // 1 hit, 2 hits, 8 hits (Fedor: "the pokemon with health bars take so long")
static const uint16_t RD_PTS[3] = { 10, 25, 100 };
static const uint8_t RD_METER_ADD[3] = { 1, 2, 5 };
static const uint8_t RD_PAST_HEARTS[3] = { 1, 1, 2 };  // a big one getting past costs two
#define RD_WAVE_BONUS 50   // a wave all knocked out, none past: this times its number

// ----- the waves (tuned with the bot, test/test_rushdefend.cpp: hard from about 1:45) -----
#define RD_WAVE_S 15.0f    // a wave starts every 15 s...
#define RD_SPAWN_S 11.0f   // ...its foes coming out over the first 11
#define RD_CLEAR_GAP_S 2.5f  // or this long after the last one was cleared, if that's sooner
#define RD_V0 14.0f        // wave 1 walks this fast (px a second: 19 s from the grass to the lip)...
#define RD_DV 2.5f         // ...each wave this much faster...
#define RD_VMAX 40.0f      // ...up to this
#define RD_BIG_V 0.6f      // a big one, this much of its wave's pace
#define RD_BIG_EVERY 4     // a big one in every fourth wave
// waves stop growing after the 12th (28 a wave, 11 of them evolved; by then they walk at RD_VMAX): every wave can be
// beaten by a sharp player saving specials for a pinch, though from the 10th not without them (Fedor: "I think all the
// waves despite how hard they are should be 'possible' if you are on point and sharp", "maybe waves 10 and on you can
// only beat with a special"). Growing on, by wave 19 even a perfect one was overrun
#define RD_WAVE_CAP 12
inline uint8_t rdWaveCount(uint8_t n) { n = n > RD_WAVE_CAP ? RD_WAVE_CAP : n; return (uint8_t)(4 + 2 * n); }  // 6, 8, 10, ...
inline uint8_t rdWaveEvo(uint8_t n) { n = n > RD_WAVE_CAP ? RD_WAVE_CAP : n; return n >= 3 ? (uint8_t)(n - 1) : 0; }  // 2 in wave 3, then one more each
inline uint8_t rdWaveBig(uint8_t n) { return n % RD_BIG_EVERY == 0 ? 1 : 0; }
inline float rdWaveV(uint8_t n) {
  float v = RD_V0 + RD_DV * (n - 1);
  return v > RD_VMAX ? RD_VMAX : v;
}

// ----- the special move -----
#define RD_METER 20        // full
#define RD_SPECIAL_HITS 3  // three hits on every one out of the grass...
#define RD_SPECIAL_PUSH 40 // ...and the rest pushed back
#define RD_SPECIAL_S 0.9f  // how long it shows
// specials stack: up to three kept, to save for a pinch (Fedor: "It would be great if you can stack specials, save them
// for a pinch, maybe waves 10 and on you can only beat with a special"); the meter fills toward the next meanwhile
#define RD_CHARGES 3
// one kept and one near the ridge: a nudge, its button jumping with a sound, at most every 3 s (Fedor, after playing it
// on the XL: "your finger is kind of on the button sliding left to right and you kind of forget that you have this
// superpower"; every 5 s whatever was happening, it nagged one saved on purpose)
#define RD_NUDGE_S 3.0f
#define RD_PINCH_PX 70     // a pinch: one this close to the ridge

// ----- type matchups (Fedor: "might need to test with and without") -----
enum : uint8_t { RD_TYPES_OFF = 0, RD_TYPES_FULL, RD_TYPES_UP };
#ifndef RD_TYPES
#define RD_TYPES RD_TYPES_UP  // (picked from the bot's spread over all 151: docs/RUSHDEFEND.md)
#endif
// a hit's damage, in halves: 2, or by the type chart (full: immune counts as half, so nothing is out of reach; up:
// only super effective counts)
inline uint8_t rdDamage(uint8_t att, uint8_t def, uint8_t mode) {
  if (mode == RD_TYPES_OFF) return 2;
  uint8_t e = btlEffect(att, def);
  if (mode == RD_TYPES_UP) return e == 4 ? 4 : 2;
  return e == 0 ? 1 : e;
}

// ----- who comes: lines of a basic and its evolution, and the big ones -----
struct RdLine { uint8_t basic, evo; };
static const RdLine RD_LINES[] = {
  { 19, 20 }, { 16, 17 }, { 10, 11 }, { 13, 14 }, { 41, 42 }, { 43, 44 }, { 60, 61 }, { 50, 51 },  // the first eight: the early
  { 23, 24 }, { 27, 28 }, { 48, 49 }, { 46, 47 }, { 52, 53 }, { 54, 55 }, { 56, 57 }, { 21, 22 },  // ones, of six types
  { 69, 70 }, { 74, 75 }, { 81, 82 }, { 84, 85 }, { 92, 93 }, { 98, 99 }, { 100, 101 }, { 118, 119 },
  { 29, 30 }, { 32, 33 }, { 66, 67 }, { 77, 78 }, { 63, 64 }, { 96, 97 }, { 58, 59 }, { 37, 38 },
};
#define RD_NLINES (int)(sizeof(RD_LINES) / sizeof(RD_LINES[0]))
#define RD_EARLY 8         // a game starts with Rattata's line and two more of the first eight
#define RD_LINES_ON 3      // lines in play at once (their sprites loaded); one is swapped for a new one now and then
#define RD_SWAP_EVERY 2    // ...at the start of waves 3, 5, 7, ... (more kinds, so no one type decides a game)
// the big ones, of nine types (a super effective hit halves a big one's eight: with five Normal or Rock ones, the Fighting
// types far outscored the rest): Snorlax, Tauros, Onix, Gyarados, Rhydon, Machamp, Exeggutor, Magmar, Electabuzz
static const uint8_t RD_BIGS[] = { 143, 128, 95, 130, 112, 68, 103, 126, 125 };
#define RD_NBIGS (int)sizeof(RD_BIGS)

// ----- what happened in a step (for the sounds, the words on the screen, the sprites to load) -----
#define RDE_SHOT 1u        // an attack let go
#define RDE_HIT 2u         // ...landed
#define RDE_SUPER 4u       // ...super effective
#define RDE_KO 8u          // one knocked out
#define RDE_PAST 16u       // one got past: a heart gone
#define RDE_WAVE 32u       // a new wave
#define RDE_BIG 64u        // a big one came out
#define RDE_CLEAR 128u     // a wave all gone (clearWave): its bonus if none of it got past (clearBonus)
#define RDE_READY 256u     // the meter filled: one more special kept
#define RDE_SPECIAL 512u   // the special let go
#define RDE_END 1024u      // the last heart gone
#define RDE_LINES 2048u    // the lines in play changed: load their sprites
#define RDE_NUDGE 4096u    // a special kept and one near the ridge: its button jumps

enum RdPhase : uint8_t { RDP_PLAY, RDP_END };

#define RD_MAX 40          // on the field at once
struct RdFoe {
  bool on;
  uint8_t cls, wave;
  int16_t dex;
  float x, y, v;
  int8_t hp;               // halves of a hit
  float hitT, koT;         // a hit's flash left; knocked out this long (0: not)
  bool special;            // knocked out by the special (no meter for it)
  uint16_t seed;           // for its walk's beat
};
struct RdShot {
  bool on;
  int8_t tgt;
  float x, y0, y1, k, dur;  // from (x, y0) up to y1, k 0..1 of the way
};
struct RdState {
  uint32_t rng;
  RdPhase phase;
  float t;                 // time played
  int16_t meDex;
  uint8_t meType, spType, types;  // yours' type, its special's, the matchups (RD_TYPES_*)
  float meX, meTilt;       // where yours is; how it was steered (for its facing)
  uint8_t hearts;
  uint32_t score;
  uint8_t wave;            // the wave on (1..)
  float waveT0, nextWaveT;
  uint8_t waveTotal, waveSpawned, waveEvoLeft, waveBigLeft;
  int16_t waveBigDex;      // this wave's big one, picked as it starts (its sprite loaded before it comes out)
  uint8_t waveAlive[256];  // each wave's on the field, by its number
  bool waveLost[256];      // ...one of it got past (no bonus)
  bool waveDone[256];      // ...all of it gone
  uint8_t clearWave;       // the last wave all gone (RDE_CLEAR)...
  uint32_t clearBonus;     // ...and its bonus (0: one got past)
  uint8_t lines[RD_LINES_ON];
  uint8_t linesOld;        // which one goes next
  RdFoe f[RD_MAX];
  RdShot shots[4];
  float fireT;
  int8_t target;           // the one in yours' way now (-1: none)
  uint8_t charges;         // specials kept (0..RD_CHARGES)
  uint8_t meter;           // toward the next one (0..RD_METER)
  float readyT;            // since the last one was kept (0: none kept): its moment on the screen
  float nudgeT;            // since the last nudge (0: none), for its jump on the screen and the wait for the next
  float specialT;          // since the special was let go (0: not showing)
  float pastT;             // since one last got past (for the red edge)
  int16_t pastDex;
  float pastX;
  uint16_t kos, specials, pastN, bigsKo;  // the game's count
  uint32_t lastPts;        // the last knock out's points, for the words over it
};

inline uint32_t rdRand(RdState &s) {  // xorshift32
  uint32_t x = s.rng;
  x ^= x << 13;
  x ^= x >> 17;
  x ^= x << 5;
  return s.rng = x ? x : 0x9E3779B9u;
}
inline float rdRandF(RdState &s) { return (rdRand(s) & 0xFFFF) / 65535.0f; }
inline uint8_t rdType(int16_t dex) { return dex >= 1 && dex <= DEX_COUNT ? DEX_TBL[dex].type : TY_NORMAL; }
inline bool rdLineOn(const RdState &s, uint8_t line) {
  for (int i = 0; i < RD_LINES_ON; i++)
    if (s.lines[i] == line) return true;
  return false;
}

// a fresh game: yours (its type, its special's type), the matchups
inline void rdStart(RdState &s, uint32_t seed, int16_t meDex, uint8_t spType, uint8_t types = RD_TYPES) {
  memset(&s, 0, sizeof(s));
  s.rng = seed ? seed : 1;
  for (int i = 0; i < 4; i++) rdRand(s);
  s.phase = RDP_PLAY;
  s.meDex = meDex;
  s.meType = rdType(meDex);
  s.spType = spType;
  s.types = types;
  s.meX = (RD_ME_X0 + RD_ME_X1) / 2.0f;
  s.hearts = RD_HEARTS;
  s.target = -1;
  s.lines[0] = 0;  // Rattata's line first ("weaker basics like Rattata first")
  for (int i = 1; i < RD_LINES_ON; i++) {
    uint8_t l;
    do l = (uint8_t)(1 + rdRand(s) % (RD_EARLY - 1));
    while (rdLineOn(s, l));
    s.lines[i] = l;
  }
  s.nextWaveT = 0.6f;  // the first wave a moment after GO
}

inline int rdFoesOn(const RdState &s) {
  int n = 0;
  for (const RdFoe &e : s.f) n += e.on && e.koT <= 0;
  return n;
}
inline float rdHitHalf(const RdFoe &e) { return e.cls == RD_BIG ? RD_HIT_HALF_BIG : RD_HIT_HALF; }
// the one in yours' way: past the reach line, within its hit width, the nearest yours (the lowest)
inline int rdTarget(const RdState &s) {
  int best = -1;
  for (int i = 0; i < RD_MAX; i++) {
    const RdFoe &e = s.f[i];
    if (!e.on || e.koT > 0 || e.y < RD_REACH_Y) continue;
    if (fabsf(e.x - s.meX) > rdHitHalf(e)) continue;
    if (best < 0 || e.y > s.f[best].y) best = i;
  }
  return best;
}

// where a gentle tilt settles yours (tiltsnap.h): under the one in reach nearest the ridge within TILT_SNAP_R of it
inline float rdSnapX(const RdState &s) {
  int best = -1;
  for (int i = 0; i < RD_MAX; i++) {
    const RdFoe &e = s.f[i];
    if (!e.on || e.koT > 0 || e.y < RD_REACH_Y || fabsf(e.x - s.meX) > TILT_SNAP_R) continue;
    if (best < 0 || e.y > s.f[best].y) best = i;
  }
  return best < 0 ? NAN : s.f[best].x;
}

// a wave's next one out of the grass: where (not on top of one that just came out), what, how fast
inline uint32_t rdSpawn(RdState &s) {
  int slot = -1;
  for (int i = 0; i < RD_MAX; i++)
    if (!s.f[i].on) { slot = i; break; }
  s.waveSpawned++;
  if (slot < 0) return 0;  // (never with the waves as they are: 40 is far more than a field holds)
  uint8_t left = (uint8_t)(s.waveTotal - s.waveSpawned + 1), cls = RD_BASIC;
  uint32_t r = rdRand(s) % left;
  if (r < s.waveBigLeft) cls = RD_BIG, s.waveBigLeft--;
  else if (r < (uint32_t)(s.waveBigLeft + s.waveEvoLeft)) cls = RD_EVO, s.waveEvoLeft--;
  RdFoe &e = s.f[slot];
  memset(&e, 0, sizeof(e));
  e.on = true;
  e.cls = cls;
  e.wave = s.wave;
  const RdLine &L = RD_LINES[s.lines[rdRand(s) % RD_LINES_ON]];
  e.dex = cls == RD_BIG ? s.waveBigDex : cls == RD_EVO ? L.evo : L.basic;
  e.hp = (int8_t)RD_HP[cls];
  e.v = rdWaveV(s.wave) * (0.9f + 0.2f * rdRandF(s)) * (cls == RD_BIG ? RD_BIG_V : 1.0f);
  e.y = RD_GRASS_Y;
  e.seed = (uint16_t)rdRand(s);
  float lo = RD_X0 + (cls == RD_BIG ? 20 : 0), hi = RD_X1 - (cls == RD_BIG ? 20 : 0);
  for (int k = 0; k < 6; k++) {  // away from the ones still at the grass's edge
    e.x = lo + (hi - lo) * rdRandF(s);
    bool clear = true;
    for (int i = 0; i < RD_MAX; i++)
      if (i != slot && s.f[i].on && s.f[i].y < RD_GRASS_Y + 40 && fabsf(s.f[i].x - e.x) < 36) clear = false;
    if (clear) break;
  }
  s.waveAlive[s.wave]++;
  return cls == RD_BIG ? RDE_BIG : 0;
}

inline uint32_t rdNewWave(RdState &s) {
  uint32_t ev = RDE_WAVE;
  s.wave++;
  s.waveT0 = s.t;
  s.nextWaveT = s.t + RD_WAVE_S;
  s.waveTotal = rdWaveCount(s.wave);
  s.waveSpawned = 0;
  s.waveBigLeft = rdWaveBig(s.wave);
  s.waveBigDex = s.waveBigLeft ? RD_BIGS[rdRand(s) % RD_NBIGS] : 0;
  s.waveEvoLeft = rdWaveEvo(s.wave);
  if (s.waveEvoLeft + s.waveBigLeft >= s.waveTotal) s.waveEvoLeft = (uint8_t)(s.waveTotal - 1 - s.waveBigLeft);
  if (s.wave > 1 && (s.wave - 1) % RD_SWAP_EVERY == 0) {  // a line swapped for a new one: the oldest, if none of it's out
    uint8_t i = s.linesOld, old = s.lines[i];
    bool out = false;
    for (const RdFoe &e : s.f)
      if (e.on && e.cls != RD_BIG && (e.dex == RD_LINES[old].basic || e.dex == RD_LINES[old].evo)) out = true;
    if (!out) {
      uint8_t l;
      do l = (uint8_t)(rdRand(s) % RD_NLINES);
      while (rdLineOn(s, l));
      s.lines[i] = l;
      s.linesOld = (uint8_t)((i + 1) % RD_LINES_ON);
      ev |= RDE_LINES;
    }
  }
  return ev;
}

// one gone from its wave (knocked out or past): the wave's over when it was the last, every time (Fedor: "It stops
// saying 'wave clear' and goes into later waves. It should say that every time"), its bonus only if none got past
inline uint32_t rdGone(RdState &s, const RdFoe &e) {
  if (s.waveAlive[e.wave]) s.waveAlive[e.wave]--;
  bool spawning = e.wave == s.wave && s.waveSpawned < s.waveTotal;
  if (s.waveAlive[e.wave] || spawning || s.waveDone[e.wave]) return 0;
  s.waveDone[e.wave] = true;
  if (e.wave == s.wave && s.t + RD_CLEAR_GAP_S < s.nextWaveT) s.nextWaveT = s.t + RD_CLEAR_GAP_S;
  s.clearWave = e.wave;
  s.clearBonus = s.waveLost[e.wave] ? 0 : RD_WAVE_BONUS * e.wave;
  s.score += s.clearBonus;
  return RDE_CLEAR;
}

// one knocked out: its points, the meter (not for the special's), its wave
inline uint32_t rdKo(RdState &s, RdFoe &e, bool bySpecial) {
  uint32_t ev = RDE_KO;
  e.koT = 0.0001f;
  e.special = bySpecial;
  s.score += RD_PTS[e.cls];
  s.lastPts = RD_PTS[e.cls];
  s.kos++;
  if (e.cls == RD_BIG) s.bigsKo++;
  if (!bySpecial && s.charges < RD_CHARGES) {
    s.meter = (uint8_t)(s.meter + RD_METER_ADD[e.cls]);
    if (s.meter >= RD_METER) {  // one more kept; what's over goes toward the next (none past the third)
      s.charges++;
      s.meter = s.charges < RD_CHARGES ? (uint8_t)(s.meter - RD_METER) : 0;
      s.readyT = 0.0001f;
      ev |= RDE_READY;
    }
  }
  return ev | rdGone(s, e);
}

// a hit of n halves on e (by yours' attack or the special)
inline uint32_t rdHurt(RdState &s, RdFoe &e, int dmg, bool bySpecial) {
  e.hp = (int8_t)(e.hp - dmg);
  e.hitT = RD_HIT_S;
  return e.hp <= 0 ? rdKo(s, e, bySpecial) : 0;
}

// one more special kept now (a test copy's RDFULL)
inline uint32_t rdFill(RdState &s) {
  if (s.phase != RDP_PLAY || s.charges >= RD_CHARGES) return 0;
  s.charges++;
  if (s.charges >= RD_CHARGES) s.meter = 0;
  s.readyT = 0.0001f;
  return RDE_READY;
}

// the special: three hits on every one out of the grass, the rest pushed back
inline uint32_t rdSpecial(RdState &s) {
  if (s.phase != RDP_PLAY || !s.charges) return 0;
  uint32_t ev = RDE_SPECIAL;
  if (!--s.charges) s.readyT = 0;
  s.specialT = 0.0001f;
  s.specials++;
  for (RdFoe &e : s.f) {
    if (!e.on || e.koT > 0 || e.y < RD_OUT_Y) continue;
    uint32_t k = rdHurt(s, e, RD_SPECIAL_HITS * rdDamage(s.spType, rdType(e.dex), s.types), true);
    ev |= k;
    if (!(k & RDE_KO)) e.y = e.y - RD_SPECIAL_PUSH < RD_OUT_Y ? RD_OUT_Y : e.y - RD_SPECIAL_PUSH;
  }
  return ev;
}

// one step of dt s, yours steered by tilt (-1..1: the tilt, a finger, the keys); snap: it's the device's tilt, and a
// gentle one settles yours under the nearest one (tiltsnap.h)
inline uint32_t rdStep(RdState &s, float dt, float tilt, bool snap = false) {
  if (s.phase != RDP_PLAY) {
    if (s.specialT > 0) s.specialT += dt;
    return 0;
  }
  uint32_t ev = 0;
  s.t += dt;
  if (s.specialT > 0 && (s.specialT += dt) > RD_SPECIAL_S) s.specialT = 0;
  if (s.pastT > 0 && (s.pastT += dt) > 1.2f) s.pastT = 0;
  if (s.readyT > 0) s.readyT += dt;
  if (s.nudgeT > 0) s.nudgeT += dt;
  if (s.charges && (s.nudgeT <= 0 || s.nudgeT >= RD_NUDGE_S) && s.readyT > 1.0f) {  // (not over its moment)
    for (const RdFoe &e : s.f)
      if (e.on && e.koT <= 0 && e.y > RD_LINE_Y - RD_PINCH_PX) {
        ev |= RDE_NUDGE;
        s.nudgeT = 0.0001f;
        break;
      }
  }
  tilt = tilt < -1 ? -1 : tilt > 1 ? 1 : tilt;
  s.meTilt = tilt;
  s.meX += tilt * RD_ME_V * dt;
  if (snap) s.meX = tiltSnap(s.meX, rdSnapX(s), tilt, dt, RD_ME_V);
  s.meX = s.meX < RD_ME_X0 ? RD_ME_X0 : s.meX > RD_ME_X1 ? RD_ME_X1 : s.meX;
  // the waves: a new one every RD_WAVE_S (sooner when the last is cleared), its foes out of the grass one by one
  if (s.t >= s.nextWaveT) ev |= rdNewWave(s);
  if (s.wave && s.waveSpawned < s.waveTotal) {
    float gap = RD_SPAWN_S / s.waveTotal;
    while (s.waveSpawned < s.waveTotal && s.t >= s.waveT0 + s.waveSpawned * gap) ev |= rdSpawn(s);
  }
  // the foes walk; one at the lip gets past
  for (RdFoe &e : s.f) {
    if (!e.on) continue;
    if (e.koT > 0) {
      if ((e.koT += dt) > RD_KO_S) e.on = false;
      continue;
    }
    if (e.hitT > 0) e.hitT = e.hitT > dt ? e.hitT - dt : 0;
    e.y += e.v * dt;
    if (e.y >= RD_LINE_Y) {
      e.on = false;
      ev |= RDE_PAST;
      s.pastN++;
      s.pastT = 0.0001f;
      s.pastDex = e.dex;
      s.pastX = e.x;
      s.waveLost[e.wave] = true;
      uint8_t lose = RD_PAST_HEARTS[e.cls];
      s.hearts = s.hearts > lose ? (uint8_t)(s.hearts - lose) : 0;
      ev |= rdGone(s, e);
      if (!s.hearts) {
        s.phase = RDP_END;
        return ev | RDE_END;
      }
    }
  }
  // yours' attack: twice a second at the one in its way, landing when its pieces get there
  s.target = (int8_t)rdTarget(s);
  if (s.fireT > 0) s.fireT -= dt;
  if (s.target >= 0 && s.fireT <= 0) {
    for (RdShot &sh : s.shots)
      if (!sh.on) {
        const RdFoe &e = s.f[s.target];
        sh = { true, s.target, s.meX, RD_ME_Y - 40.0f, e.y - 16, 0, 0 };
        sh.dur = (sh.y0 - sh.y1) / RD_SHOT_V;
        if (sh.dur < 0.02f) sh.dur = 0.02f;
        s.fireT += RD_FIRE_S;  // (added, not set: twice a second whatever the frame rate)
        ev |= RDE_SHOT;
        break;
      }
  }
  if (s.fireT < 0) s.fireT = 0;  // none in its way: ready the moment one is
  for (RdShot &sh : s.shots) {
    if (!sh.on) continue;
    sh.k += dt / sh.dur;
    if (sh.k < 1) continue;
    sh.on = false;
    RdFoe &e = s.f[sh.tgt];
    if (!e.on || e.koT > 0) continue;  // (knocked out on the way: it flies on and is gone)
    uint8_t d = rdDamage(s.meType, rdType(e.dex), s.types);
    ev |= RDE_HIT | (d > 2 ? RDE_SUPER : 0) | rdHurt(s, e, d, false);
  }
  return ev;
}

// ----- a bot that plays like a person (the tests' whole games, the console's RDBOT): it picks the one most in need
// (in reach or nearly, the lowest; a big one first when it's close), walks under it with a person's reaction time
// and a little error, and lets the special go when the field is crowded or one is about to get past -----
struct RdBot {
  float thinkT = 0, aimX = 233;
  int8_t want = -1;
};
inline float rdBotTilt(RdState &s, RdBot &b, float dt, uint32_t &rnd, float react = 0.25f, float err = 8) {
  b.thinkT -= dt;
  if (b.thinkT <= 0) {
    b.thinkT = react;
    int best = -1;
    float bestScore = -1e9f;
    for (int i = 0; i < RD_MAX; i++) {
      const RdFoe &e = s.f[i];
      if (!e.on || e.koT > 0 || e.y < RD_REACH_Y - 60) continue;
      float score = e.y + (e.cls == RD_BIG && e.y > RD_LINE_Y - 90 ? 120 : 0) - fabsf(e.x - s.meX) * 0.15f;
      if (score > bestScore) bestScore = score, best = i;
    }
    b.want = (int8_t)best;
    rnd ^= rnd << 13, rnd ^= rnd >> 17, rnd ^= rnd << 5;
    float jit = ((rnd & 0xFF) / 255.0f - 0.5f) * 2 * err;
    b.aimX = best >= 0 ? s.f[best].x + jit : s.meX;
  }
  float d = b.aimX - s.meX;
  return d > 40 ? 1 : d < -40 ? -1 : d / 40;
}
inline bool rdBotSpecial(const RdState &s) {
  if (!s.charges) return false;
  int out = 0;
  bool close = false;
  for (const RdFoe &e : s.f)
    if (e.on && e.koT <= 0 && e.y >= RD_OUT_Y) {
      out++;
      if (e.y > RD_LINE_Y - 50) close = true;
    }
  return out >= 7 || (close && out >= 3);
}
