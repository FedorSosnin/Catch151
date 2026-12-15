// Catching, quiz and daily visit (minigames.h).
#include "framework.h"
#include "shim/Arduino.h"
#include "../src/minigames.h"
#include "../src/pokerun.h"
#include "../src/surf.h"
#include "../src/pet.h"
#include "../src/dex.h"

TEST(catching, only_a_direct_throw_hits) {
  CHECK(catchHit(233, 233));
  CHECK(catchHit(233 + CATCH_RADIUS - 1, 233));
  CHECK(!catchHit(233 + CATCH_RADIUS, 233));
  CHECK(!catchHit(100, 233));
}

TEST(quiz, three_distinct_options_including_the_answer) {
  for (int answer = 1; answer <= 151; answer += 7)
    for (int a = 1; a <= 151; a += 11)
      for (int b = 1; b <= 151; b += 13)
        for (int pos = 0; pos < 3; pos++) {
          int16_t o[3];
          quizChoices(answer, a, b, pos, o);
          CHECK_EQ((int)o[pos], answer);
          CHECK(o[0] != o[1] && o[1] != o[2] && o[0] != o[2]);
          for (int i = 0; i < 3; i++) CHECK(o[i] >= 1 && o[i] <= 151);
        }
}

TEST(quiz, points_for_speed) {  // Fedor: "100 being instant guess and 0 being 10 seconds. If you got it wrong ... 0"
  CHECK_EQ(quizPoints(true, 0, 10000), (uint8_t)100);
  CHECK_EQ(quizPoints(true, 49, 10000), (uint8_t)100);  // (rounded)
  CHECK_EQ(quizPoints(true, 2500, 10000), (uint8_t)75);
  CHECK_EQ(quizPoints(true, 5000, 10000), (uint8_t)50);
  CHECK_EQ(quizPoints(true, 9950, 10000), (uint8_t)1);
  CHECK_EQ(quizPoints(true, 9951, 10000), (uint8_t)0);
  CHECK_EQ(quizPoints(true, 10000, 10000), (uint8_t)0);  // out of time
  CHECK_EQ(quizPoints(true, 60000, 10000), (uint8_t)0);
  CHECK_EQ(quizPoints(false, 0, 10000), (uint8_t)0);  // wrong: nothing, however quick
  CHECK_EQ(quizPoints(true, 0, 0), (uint8_t)0);
  uint32_t game = 0;
  for (int i = 0; i < QUIZ_ROUNDS; i++) game += quizPoints(true, 0, 10000);
  CHECK_EQ(game, (uint32_t)1000);  // the most a game can score (the relay's max for it)
}

TEST(visitor, once_a_day_and_in_daytime) {
  uint32_t day = 20000;
  uint8_t h = visitorHour(day);
  CHECK(h >= 9 && h <= 18);
  CHECK(!visitorDue(day, h - 1, 0));
  CHECK(visitorDue(day, h, 0));
  CHECK_MSG(!visitorDue(day, h, day), "does not repeat on the same day");
  CHECK(!visitorDue(day, 21, 0));
  CHECK(visitorDue(day + 1, 20, day));
  CHECK_MSG(!visitorDue(0, 12, 5), "with no valid hour nobody comes");
}

TEST(visitor, hour_varies_between_days) {
  bool differs = false;
  for (uint32_t d = 20000; d < 20030; d++) differs = differs || visitorHour(d) != visitorHour(20000);
  CHECK(differs);
}

TEST(quit, only_from_bottom_to_top) {
  CHECK(swipeUpQuit(233, 400, 233, 200, 300));
  CHECK_MSG(!swipeUpQuit(233, 200, 233, 40, 300), "from the top does not count");
  CHECK_MSG(!swipeUpQuit(233, 200, 233, 400, 300), "downward does not count");
  CHECK_MSG(!swipeUpQuit(233, 400, 233, 340, 300), "a shifted tap does not count");
  CHECK_MSG(!swipeUpQuit(100, 400, 300, 200, 300), "diagonal does not count");
  CHECK_MSG(!swipeUpQuit(233, 400, 233, 200, 1500), "too slow does not count");
}

static float runBotGame(uint32_t seed, float maxT, float frame) {
  RunState s;
  runStart(s, seed);
  while (!s.dead && s.t < maxT) runStep(s, frame, runBotWantsJump(s));
  return s.t;
}

TEST(pokerun, without_jumping_you_crash_soon) {
  RunState s;
  runStart(s, 7);
  while (!s.dead && s.t < 10) runStep(s, 0.045f, false);
  CHECK(s.dead);
  CHECK(s.t > 2.0f);  // there is time to get oriented
}

TEST(pokerun, it_is_always_passable) {
  for (float frame : { 0.03f, 0.045f, 0.085f })
    for (uint32_t seed = 1; seed <= 100; seed++)
      CHECK(runBotGame(seed * 97, 300, frame) >= 300);
}

TEST(pokerun, gets_faster_with_a_cap) {
  CHECK(runSpeed(30) > runSpeed(0));
  CHECK(runSpeed(60) > runSpeed(30));
  CHECK(runSpeed(1000) == RUN_SPEED_MAX);
  CHECK(runMinGap(0) > runMinGap(30));
  CHECK(runMinGap(1000) == RUN_GAP_MIN);
}

TEST(pokerun, challenge_arrives_between_30_and_60_seconds) {
  // margin from seeing the obstacle until touching it: generous at first, tight later
  float seen0 = (RUN_SEEN_X - RUN_PET_X) / runSpeed(0), seen30 = (RUN_SEEN_X - RUN_PET_X) / runSpeed(30),
        seen60 = (RUN_SEEN_X - RUN_PET_X) / runSpeed(60);
  CHECK(seen0 > 1.2f);
  CHECK(seen30 > 0.75f);
  CHECK(seen60 < 0.65f);
}

TEST(pokerun, a_stall_does_not_kill) {
  RunState s;
  runStart(s, 7);
  float x;
  for (int i = 0; i < 40; i++) runStep(s, 0.045f, false);
  x = s.dist;
  runStep(s, 5.0f, false);
  CHECK(s.dist - x < runSpeed(s.t) * 0.13f);
}

TEST(pokerun, record_is_saved_and_old_saves_unchanged) {
  Pet p;
  p.begin();
  p.chooseStarter(1);
  p.eggTap(); p.eggTap(); p.eggTap();
  p.gameHi = 130;
  p.runResult(48);
  CHECK_EQ(p.runHi, (uint16_t)48);
  CHECK_MSG(p.gameHi == 130, "does not touch the Berry Drop record");
  p.runResult(20);
  CHECK_EQ(p.runHi, (uint16_t)48);
}

TEST(clock, 12_hour_clock) {
  CHECK_EQ(clock12Hour(0), 12);
  CHECK_EQ(clock12Hour(1), 1);
  CHECK_EQ(clock12Hour(11), 11);
  CHECK_EQ(clock12Hour(12), 12);
  CHECK_EQ(clock12Hour(13), 1);
  CHECK_EQ(clock12Hour(23), 11);
}

TEST(catch_, the_shakes_hold_as_often_as_the_chance) {
  for (uint8_t chance : { CATCH_CHANCE_IN, CATCH_CHANCE_MID, CATCH_CHANCE_OUT }) {
    int held = 0, at[4] = {};
    for (int roll = 0; roll < 100; roll++)
      for (int r3 = 0; r3 < 3; r3++) {
        uint8_t b = catchBreakAt(roll, r3, chance);
        CHECK(b <= CATCH_SHAKES);
        at[b]++;
        held += b == 0;
      }
    CHECK_EQ(held, chance * 3);
    CHECK(at[1] == at[2] && at[2] == at[3]);  // a break-out on any of the three shakes alike
  }
}

// the closer to the middle, the surer: the green circle always holds, the second ring three times in four
TEST(catch_, the_rings_reward_a_good_aim) {
  CHECK_EQ(catchChance(233, 233), CATCH_CHANCE_IN);
  CHECK_EQ(catchChance(233 + CATCH_RING_IN - 1, 233), CATCH_CHANCE_IN);
  CHECK_EQ(catchChance(233 - CATCH_RING_IN, 233), CATCH_CHANCE_MID);
  CHECK_EQ(catchChance(233 + CATCH_RING_MID, 233), CATCH_CHANCE_OUT);
  CHECK_EQ(catchChance(233 - CATCH_RADIUS + 1, 233), CATCH_CHANCE_OUT);
  CHECK_EQ(catchChance(233 + CATCH_RADIUS, 233), 0);
  CHECK(catchChance(233 + CATCH_RADIUS, 233) == 0 && !catchHit(233 + CATCH_RADIUS, 233));  // the same edge
}

// ---------- PikaSurf ----------

TEST(surf, the_water_speeds_up_and_the_rows_close_in_as_in_pokerun) {
  CHECK(surfSpeed(0) == SURF_SPEED_START);
  CHECK(surfSpeed(10) > surfSpeed(0));
  CHECK(surfSpeed(1000) == SURF_SPEED_MAX);
  CHECK(surfMinGap(0) == SURF_GAP_START);
  CHECK(surfMinGap(SURF_GAP_TIGHTEN / 2) < SURF_GAP_START);
  CHECK(surfMinGap(1000) == SURF_GAP_MIN);
}

// plays a whole run with the bot, checking every step; returns how long it lasted
static float surfPlay(uint32_t seed, float maxT, bool bot, int &rows, int &doubles, bool &pikaTouched,
                      bool &threeBlocked, float &pikaGoneAt) {
  SurfState s;
  surfStart(s, seed);
  SurfRow seen[SURF_ROWS] = {};
  rows = doubles = 0;
  pikaTouched = threeBlocked = false;
  pikaGoneAt = -1;
  while (!s.dead && s.t < maxT) {
    surfStep(s, 1 / 30.0f, bot ? surfBotTilt(s) : 0);
    for (int i = 0; i < SURF_ROWS; i++) {
      const SurfRow &r = s.rows[i];
      if (r.on && (!seen[i].on || r.y > seen[i].y)) {  // a new row in this slot
        rows++;
        if (r.lanes == 7) threeBlocked = true;
        if (r.lanes != 1 && r.lanes != 2 && r.lanes != 4) doubles++;
      }
      seen[i] = r;
      if (r.on && s.pikaY < SURF_PIKA_GONE_Y && r.y - SURF_ROCK_HALF_H < SURF_SEEN_Y &&  // one you could see
          fabsf(r.y - s.pikaY) < SURF_ROCK_HALF_H + SURF_PIKA_HALF_H && surfRowHitsAt(r, s.pikaX, SURF_PIKA_HALF_W))
        pikaTouched = true;
    }
    if (pikaGoneAt < 0 && s.pikaY >= SURF_PIKA_GONE_Y) pikaGoneAt = s.t;
  }
  return s.t;
}

TEST(surf, a_quick_player_can_always_get_through_and_pikachu_never_hits) {
  for (uint32_t seed = 1; seed <= 25; seed++) {
    int rows, doubles;
    bool touched, three;
    float gone;
    float t = surfPlay(seed * 7919, 240, true, rows, doubles, touched, three, gone);
    CHECK_MSG(t >= 240, "the bot crashed: a row it could not reach in time");
    CHECK_MSG(!touched, "Pikachu touched a rock");
    CHECK_MSG(!three, "a row blocked all three lanes");
    CHECK(rows > 150);
    CHECK_MSG(doubles > rows / 4, "two-rock rows come in");
    CHECK_MSG(gone > 30 && gone < 50, "Pikachu pulls ahead and is gone in under a minute");
  }
}

TEST(surf, standing_still_does_not_last) {
  for (uint32_t seed = 1; seed <= 25; seed++) {
    int rows, doubles;
    bool touched, three;
    float gone;
    float t = surfPlay(seed * 104729, 120, false, rows, doubles, touched, three, gone);
    CHECK_MSG(t < 60, "a rock comes down the middle sooner or later");
  }
}

TEST(surf, parking_between_two_lanes_does_not_last) {
  // two rocks side by side leave no room between them: the way through is an open lane
  for (int x : { 183, 283 })
    for (uint32_t seed = 1; seed <= 25; seed++) {
      SurfState s;
      surfStart(s, seed * 7907);
      s.x = x;
      while (!s.dead && s.t < 120) surfStep(s, SURF_FIXED_DT, 0);
      CHECK_MSG(s.dead && s.t < 90, "sat between the lanes and lasted");
    }
}

TEST(surf, parking_at_the_edges_does_not_last) {
  // out past the outer lanes (Fedor 2026-12-15: "you should be able to go further right and left"): an outer lane's
  // rock has another beside it out there, so the edge is no hiding place
  for (int x : { SURF_X_MIN, SURF_X_MAX })
    for (uint32_t seed = 1; seed <= 25; seed++) {
      SurfState s;
      surfStart(s, seed * 7907);
      s.x = x;
      while (!s.dead && s.t < 120) surfStep(s, SURF_FIXED_DT, x < SURF_CX ? -1 : 1);
      CHECK_MSG(s.dead && s.t < 90, "sat at the edge and lasted");
    }
  CHECK(SURF_X_MIN < SURF_CX - SURF_LANE_DX - SURF_PET_HALF_W * 2 && SURF_X_MAX > SURF_CX + SURF_LANE_DX + SURF_PET_HALF_W * 2);
}

// a player who rides out at the edges whenever the next row leaves that side open, and makes for the nearest opening
// when it doesn't: the rows still always let them through (each opening within reach of the edges too)
TEST(surf, a_quick_player_at_the_edges_gets_through) {
  for (uint32_t seed = 1; seed <= 25; seed++) {
    SurfState s;
    surfStart(s, seed * 6151);
    while (!s.dead && s.t < 240) {
      float tilt = surfBotTilt(s);
      const SurfRow *r = surfNextRow(s, SURF_PET_Y, 600, SURF_PET_HALF_H);
      if (tilt == 0 && r) {  // safe where it is: out to the edge on its side, if this row leaves it open
        int lane = s.x < SURF_CX ? 0 : 2;
        float edge = lane ? SURF_X_MAX : SURF_X_MIN;
        if (!(r->lanes >> lane & 1) && !surfCrosses(*r, s.x, edge, SURF_PET_HALF_W + 4)) {
          float d = (edge - s.x) / 30.0f;
          tilt = d > 1 ? 1 : d < -1 ? -1 : d;
        }
      }
      surfStep(s, 1 / 30.0f, tilt);
    }
    CHECK_MSG(s.t >= 240, "the edge rider crashed: a row it could not reach in time");
    if (s.t < 240) printf("  seed %u crashed at %.1f s\n", seed * 6151, s.t);
  }
}

TEST(surf, the_first_rows_are_single_rocks) {
  SurfState s;
  surfStart(s, 12345);
  while (s.t < SURF_DOUBLE_FROM) {
    surfStep(s, 1 / 30.0f, surfBotTilt(s));
    for (auto &r : s.rows)
      if (r.on) CHECK(r.lanes == 1 || r.lanes == 2 || r.lanes == 4);
  }
}

TEST(surf, a_stall_does_not_crash_through_a_rock) {
  SurfState s;
  surfStart(s, 99);
  s.rows[0] = { SURF_PET_Y + 60.0f, 2, { 0, 0, 0 }, true };  // a rock coming up the middle, under yours
  surfStep(s, 5.0f, 0);  // five seconds' stall: counted as 0.12 s
  CHECK(s.t < 0.2f);
  CHECK(s.rows[0].y > SURF_PET_Y);
}

// tilting the device, a gentle tilt settles yours in the middle of the nearest open lane (tiltsnap.h, Berry Defend's
// snap), so a lean doesn't swing it to and fro across the lane; never toward a rock; the arrow keys and a finger aren't
// snapped
TEST(surf, a_gentle_tilt_settles_yours_in_the_open_lane) {
  SurfState s;
  surfStart(s, 7);
  s.spawnIn = 1e9f;  // (no rows)
  s.x = surfLaneX(1) + 20;
  for (int i = 0; i < 120; i++) surfStep(s, SURF_FIXED_DT, 0);  // the keys, let go: it stays
  CHECK(s.x == surfLaneX(1) + 20);
  for (int i = 0; i < 72; i++) surfStep(s, SURF_FIXED_DT, 0, true);  // the tilt, held level: in the lane in 0.6 s
  CHECK(fabsf(s.x - surfLaneX(1)) < 1);
  s.x = surfLaneX(0) - 15;  // from either side
  for (int i = 0; i < 72; i++) surfStep(s, SURF_FIXED_DT, 0, true);
  CHECK(fabsf(s.x - surfLaneX(0)) < 1);
  s.x = (surfLaneX(0) + surfLaneX(1)) / 2.0f;  // halfway between two: neither
  CHECK(surfSnapX(s) != surfSnapX(s));
  s.x = surfLaneX(1) + 20;
  s.rows[0] = { 380.0f, 2, { 0, 0, 0 }, true };  // a rock on screen coming up the middle lane: no pull into it
  CHECK(surfSnapX(s) != surfSnapX(s));
  s.rows[0].y = 520;  // still under the screen's edge: not seen yet
  CHECK(surfSnapX(s) == surfLaneX(1));
  s.rows[0] = { 380.0f, 1, { 0, 0, 0 }, true };  // the left one blocked: the middle's open
  CHECK(surfSnapX(s) == surfLaneX(1));
  s.x = surfLaneX(0) + 10;  // and none into the blocked one
  CHECK(surfSnapX(s) != surfSnapX(s));
  s.rows[0].on = false;
  s.x = surfLaneX(1) + 20;
  float was = s.x;
  surfStep(s, SURF_FIXED_DT, 0.8f, true);  // tilting hard: its own speed, no more
  CHECK(fabsf(s.x - (was + 0.8f * SURF_MOVE_V * SURF_FIXED_DT)) < 0.01f);
}

TEST(surf, the_record_and_its_reward) {
  Pet p;
  p.begin();
  p.chooseStarter(1);
  p.eggTap(); p.eggTap(); p.eggTap();
  p.surfHi = 0;
  uint16_t run = p.runHi;
  p.surfResult(52);
  CHECK_EQ(p.surfHi, (uint16_t)52);
  p.surfResult(30);
  CHECK_EQ(p.surfHi, (uint16_t)52);
  CHECK_MSG(p.runHi == run, "does not touch the Rock Hopper record");
}

TEST(surf, a_duel_on_the_same_course) {
  // the same session id gives both boards the same rows, whatever their frame rates
  SurfState a, b;
  surfStart(a, 424242);
  surfStart(b, 424242);
  for (int i = 0; i < 30 * 60; i++) {
    for (int k = 0; k < 4; k++) surfStep(a, SURF_FIXED_DT, surfBotTilt(a));  // a quick board and a slow one,
    if (i % 2 == 0)                                                           // both in fixed steps
      for (int k = 0; k < 8; k++) surfStep(b, SURF_FIXED_DT, surfBotTilt(b));
  }
  // b ran the same 60 s in its own rhythm: the same rows came up
  CHECK(fabsf(a.t - b.t) < 0.01f);
  for (int i = 0; i < SURF_ROWS; i++) {
    CHECK_EQ(a.rows[i].on, b.rows[i].on);
    if (a.rows[i].on) {
      CHECK_EQ((int)a.rows[i].lanes, (int)b.rows[i].lanes);
      CHECK(fabsf(a.rows[i].y - b.rows[i].y) < 1.0f);
    }
  }
  CHECK_EQ(surfDuelOutcome(415, 300), 1);
  CHECK_EQ(surfDuelOutcome(300, 415), -1);
  CHECK_EQ(surfDuelOutcome(300, 300), 0);
  CHECK(surfDistAt(0) == 0);
  CHECK(fabsf(surfDistAt(10) - (200 * 10 + 2.5f * 100)) < 0.5f);
  CHECK(surfDistAt(200) > surfDistAt(100));
}
