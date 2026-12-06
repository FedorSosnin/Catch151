// The tilt snap (tiltsnap.h), the one every game steered by tilt has: Berry Defend's (Fedor: "Berry Defend's snap
// feels great. Lets follow that model to start"). Held level or tilted gently near the thing worth being under, what's
// steered settles on it; tilting harder, or away from it, it goes where it's tilted.
#include <math.h>
#include "framework.h"
#include "shim/Arduino.h"
#include "../src/tiltsnap.h"

static const float V = 259;  // Berry Drop's and PikaSurf's top speed

// x after secs held at tilt toward target, the way a game moves it: the tilt's own way first, then the snap
static float hold(float x, float target, float tilt, float secs, float dt, float v = V) {
  for (float t = 0; t < secs - dt / 2; t += dt) x = tiltSnap(x + tilt * v * dt, target, tilt, dt, v);
  return x;
}

TEST(tiltsnap, held_level_it_settles_on_it_in_about_half_a_second) {
  float x = hold(200, 220, 0, 1 / 7.0f, 1 / 60.0f);
  CHECK(x > 210 && x < 216);  // about 63% of the way in a seventh of a second
  CHECK(fabsf(hold(200, 220, 0, 0.5f, 1 / 30.0f) - 220) < 1);
  CHECK(fabsf(hold(240, 220, 0, 0.5f, 1 / 30.0f) - 220) < 1);  // from either side
  CHECK(fabsf(hold(200, 220, 0.1f, 1.0f, 1 / 30.0f) - 220) < 5);  // a hand not quite level: it stays by it
  CHECK(hold(200, 220, 0.3f, 1.0f, 1 / 30.0f) > 240);  // tilted on toward it, past it: let go, it goes on
}

TEST(tiltsnap, the_same_at_any_frame_rate) {
  float at60 = hold(200, 225, 0, 0.5f, 1 / 60.0f);
  CHECK(fabsf(hold(200, 225, 0, 0.5f, 1 / 30.0f) - at60) < 1);
  CHECK(fabsf(hold(200, 225, 0, 0.5f, 1 / 12.0f) - at60) < 1);   // (the Knomi in a busy game)
  CHECK(fabsf(hold(200, 225, 0, 0.5f, 1 / 120.0f) - at60) < 1);  // (PikaSurf's fixed steps)
}

TEST(tiltsnap, never_past_it_nor_from_out_of_reach) {
  CHECK(tiltSnap(219, 220, 0, 5, V) == 220);  // (a long step: onto it, no further)
  CHECK(tiltSnap(221, 220, 0, 5, V) == 220);
  CHECK(tiltSnap(220, 220, 0, 1 / 30.0f, V) == 220);
  CHECK(tiltSnap(220 - TILT_SNAP_R - 1, 220, 0, 1 / 30.0f, V) == 220 - TILT_SNAP_R - 1);
  CHECK(tiltSnap(300, 220, 0, 1 / 30.0f, V) == 300);
  CHECK(tiltSnap(200, NAN, 0, 1 / 30.0f, V) == 200);  // nothing to be under
}

TEST(tiltsnap, tilting_harder_or_away_it_goes_where_its_tilted) {
  const float dt = 1 / 30.0f;
  CHECK(tiltSnap(200, 220, TILT_SNAP_FREE + 0.01f, dt, V) == 200);
  CHECK(tiltSnap(200, 220, 0.9f, dt, V) == 200);
  CHECK(tiltSnap(200, 220, -0.13f, dt, V) == 200);  // a few degrees away from it: let go
  CHECK(tiltSnap(240, 220, 0.13f, dt, V) == 240);
  CHECK(hold(210, 220, -0.3f, 0.3f, dt) < 210);  // and it goes
}

TEST(tiltsnap, never_faster_than_its_own_top_speed) {
  for (float d = 1; d <= TILT_SNAP_R; d += 0.5f) {
    CHECK(tiltSnap(200, 200 + d, 0, 0.1f, 40) - 200 <= 40 * 0.1f + 1e-4f);
    CHECK(tiltSnap(200, 200 + d, 0, 1 / 30.0f, V) - 200 <= V / 30 + 1e-4f);
  }
}

// the back and forth: overshooting it by a little and levelling off, it comes back and stays, no swinging past again
TEST(tiltsnap, an_overshoot_levelled_off_comes_back_and_stays) {
  const float dt = 1 / 30.0f;
  float x = 236, target = 220, most = x;  // 16 px past it, the device level again
  for (int i = 0; i < 30; i++) {
    x = tiltSnap(x, target, 0, dt, V);
    CHECK(x >= target);  // not past it the other way
    CHECK(x <= most);    // only ever back toward it
    most = x;
  }
  CHECK(fabsf(x - target) < 0.5f);
}
