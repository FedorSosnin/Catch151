// The XL's touch reads with their glitches taken out (touch_filter.h): one touch is one press and one lift.
#include "framework.h"
#include "shim/Arduino.h"
#include "../src/touch_filter.h"
#include "../src/minigames.h"

namespace {
struct Feed {
  TouchFilter f;
  int presses = 0, lifts = 0;
  int16_t liftX = -1, liftY = -1;
  bool wasDown = false;
  void read(TfRead r, int16_t x = 0, int16_t y = 0) {
    f.feed(r, x, y);
    if (f.down && !wasDown) presses++;
    if (!f.down && wasDown) lifts++, liftX = f.x, liftY = f.y;
    wasDown = f.down;
  }
  void finger(int16_t x, int16_t y, int n = 1) {
    for (int i = 0; i < n; i++) read(TF_FINGER, x, y);
  }
  void none(int n = 1) {
    for (int i = 0; i < n; i++) read(TF_NONE);
  }
};
}  // namespace

TEST(touch_filter, a_clean_tap_is_one_press_and_one_lift) {
  Feed t;
  t.none(3);
  t.finger(100, 200, 4);
  CHECK(t.f.down);
  CHECK_EQ(t.f.x, 100);
  CHECK_EQ(t.f.y, 200);
  t.none();
  CHECK(t.f.down);  // (one read with no finger isn't a lift yet)
  t.none();
  CHECK(!t.f.down);
  CHECK_EQ(t.presses, 1);
  CHECK_EQ(t.lifts, 1);
}

// a read with no finger in the middle of a touch was a lift and a new press: a second tap where the first one landed
TEST(touch_filter, a_gap_of_one_read_is_no_lift) {
  Feed t;
  t.finger(233, 150, 3);
  t.none();
  t.finger(233, 151, 3);
  t.none(2);
  CHECK_EQ(t.presses, 1);
  CHECK_EQ(t.lifts, 1);
  CHECK_EQ((int)t.f.gaps, 1);
}

TEST(touch_filter, a_failed_read_changes_nothing) {
  Feed t;
  t.read(TF_FAIL);
  CHECK(!t.f.down);
  t.finger(50, 60, 2);
  t.read(TF_FAIL);
  t.read(TF_FAIL);
  t.read(TF_FAIL);
  CHECK(t.f.down);  // (failed reads aren't "no finger")
  t.finger(51, 60);
  t.none(2);
  CHECK_EQ(t.presses, 1);
  CHECK_EQ(t.lifts, 1);
  CHECK_EQ((int)t.f.fails, 4);
}

TEST(touch_filter, one_far_read_is_dropped) {
  Feed t;
  t.finger(100, 380, 3);
  t.finger(400, 40);  // garbled: the other side of the screen for one read
  CHECK_EQ(t.f.x, 100);
  CHECK_EQ(t.f.y, 380);
  t.finger(102, 378, 2);
  CHECK_EQ(t.f.x, 102);
  CHECK_EQ(t.f.y, 378);
  CHECK_EQ((int)t.f.jumps, 1);
}

// a touch low on the screen whose last read, as the finger rolls off, lands high: it was a swipe up, which leaves any
// game (Dungeon Crawler, closing by itself on the XL). Now it lifts where it was
TEST(touch_filter, a_far_read_just_before_the_lift_is_dropped) {
  Feed t;
  t.finger(233, 400, 5);
  t.finger(233, 230);
  t.none(2);
  CHECK_EQ(t.lifts, 1);
  CHECK_EQ(t.liftX, 233);
  CHECK_EQ(t.liftY, 400);
  CHECK(!swipeUpQuit(233, 400, t.liftX, t.liftY, 200));
  CHECK(swipeUpQuit(233, 400, 233, 230, 200));  // (what it was before)
  CHECK_EQ((int)t.f.jumps, 1);
}

TEST(touch_filter, a_real_fast_move_is_followed) {
  Feed t;
  t.finger(100, 300, 2);
  t.finger(260, 300);  // far: held back for a read
  CHECK_EQ(t.f.x, 100);
  t.finger(400, 300);  // still far from where it was: it moved
  CHECK_EQ(t.f.x, 400);
  t.finger(420, 300);
  CHECK_EQ(t.f.x, 420);
  CHECK_EQ((int)t.f.jumps, 0);
  // and a real swipe up, a read at a time, still leaves a game
  Feed s;
  for (int y = 400; y >= 200; y -= 25) s.finger(233, (int16_t)y);
  s.none(2);
  CHECK(swipeUpQuit(233, 400, s.liftX, s.liftY, 300));
}

// a quick tap's reads with every kind of glitch in them: still one press and one lift, where it was touched
TEST(touch_filter, a_noisy_tap_is_one_tap) {
  Feed t;
  t.finger(300, 120);
  t.none();
  t.finger(301, 121);
  t.read(TF_FAIL);
  t.finger(5, 460);
  t.finger(301, 122);
  t.none();
  t.finger(300, 122);
  t.none(2);
  CHECK_EQ(t.presses, 1);
  CHECK_EQ(t.lifts, 1);
  CHECK_EQ(t.liftX, 300);
  CHECK_EQ(t.liftY, 122);
}

TEST(touch_filter, the_chips_bytes) {
  int32_t x = -1, y = -1;
  const uint8_t none[5] = { 0, 0, 0, 0, 0 };
  CHECK(tfDecode(none, 480, &x, &y) == TF_NONE);
  const uint8_t one[5] = { 1, 0x81, 0x2C, 0x00, 0xC8 };  // (the event bits over X's high nibble are left out)
  CHECK(tfDecode(one, 480, &x, &y) == TF_FINGER);
  CHECK_EQ(x, 300);
  CHECK_EQ(y, 200);
  const uint8_t two[5] = { 2, 0, 10, 0, 10 };
  CHECK(tfDecode(two, 480, &x, &y) == TF_FAIL);
  const uint8_t ff[5] = { 0xFF, 0xFF, 0xFF, 0xFF, 0xFF };  // (a read the chip didn't answer)
  CHECK(tfDecode(ff, 480, &x, &y) == TF_FAIL);
  const uint8_t off[5] = { 1, 0x01, 0xE0, 0x00, 0x10 };  // x 480: off the panel
  CHECK(tfDecode(off, 480, &x, &y) == TF_FAIL);
}
