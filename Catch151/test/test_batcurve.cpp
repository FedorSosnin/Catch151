#include "framework.h"
#include "../src/batcurve.h"

TEST(batcurve, extremes) {
  CHECK_EQ(batPercentFromMv(4300), 100);
  CHECK_EQ(batPercentFromMv(4200), 100);
  CHECK_EQ(batPercentFromMv(BAT_CUTOFF_MV), 0);
  CHECK_EQ(batPercentFromMv(3000), 0);
  CHECK_EQ(batPercentFromMv(3840), 50);
}

TEST(batcurve, monotonic_and_covers_full_range) {
  int prev = 100;
  for (int mv = 4200; mv >= BAT_CUTOFF_MV; mv--) {
    int p = batPercentFromMv(mv);
    CHECK(p <= prev);
    CHECK(p >= 0 && p <= 100);
    prev = p;
  }
  CHECK_EQ(batPercentFromMv(3660), 8);  // between (3610, 5) and (3690, 10)
}

// readings every 2 s from t0 at the same voltage; returns whether a shutdown is needed at the end
static bool lowFor(BatMonitor &m, int mv, uint32_t t0, uint32_t ms) {
  bool r = false;
  for (uint32_t t = t0; t <= t0 + ms; t += 2000) { m.sample(mv, t); r = m.shutdownNeeded(t); }
  return r;
}

TEST(batcurve, shutdown_requires_sustained_low_voltage) {
  BatMonitor m;
  CHECK(!lowFor(m, 3250, 100000, 20000));  // 20 s is not enough
  CHECK(lowFor(m, 3250, 120000, 12000));   // 30+ s in a row is
}

TEST(batcurve, load_dip_does_not_shut_down) {
  BatMonitor m;
  for (uint32_t t = 100000; t < 130000; t += 2000) m.sample(3700, t);
  // a long load (sound, radio) sinks the voltage below the limit for 20 s and then it recovers
  CHECK(!lowFor(m, 3200, 130000, 20000));
  m.sample(3700, 152000); m.sample(3700, 154000); m.sample(3700, 156000); m.sample(3700, 158000);
  CHECK(!m.shutdownNeeded(160000));
}

TEST(batcurve, no_shutdown_right_after_boot) {
  BatMonitor m;
  for (uint32_t t = 0; t <= 20000; t += 2000) m.sample(3200, t);
  CHECK(!m.shutdownNeeded(20000));
  CHECK(!m.shutdownNeeded(BAT_BOOT_GRACE_MS - 1));
  for (uint32_t t = 22000; t <= 60000; t += 2000) m.sample(3200, t);
  CHECK(m.shutdownNeeded(60000));
}

TEST(batcurve, failed_reading_resets_the_count) {
  BatMonitor m;
  lowFor(m, 3250, 100000, 24000);
  CHECK_EQ(m.sample(0, 126000), -1);
  CHECK(!m.shutdownNeeded(128000));
  CHECK(!lowFor(m, 3250, 128000, 20000));
}

TEST(batcurve, percentage_only_drops_while_discharging) {
  BatMonitor m;
  m.seed(60);                              // the PMU said 60 when unplugged
  CHECK_EQ(m.sample(4100, 1000), 60);      // voltage inflated by charging does not raise it
  int a = 60;
  for (uint32_t t = 3000; t < 23000; t += 2000) a = m.sample(3700, t);  // the voltage really drops
  CHECK(a < 60 && a > 10);
  int b = m.sample(4000, 5000);            // a spike does not raise it either
  CHECK_EQ(b, a);
  CHECK_EQ(m.sample(3840, 7000) <= a, true);
}

TEST(batcurve, without_seed_starts_on_the_curve) {
  BatMonitor m;
  CHECK_EQ(m.sample(3840, 1000), 50);
  m.reset();
  CHECK_EQ(m.pct, -1);
}

// Fedor's Waveshare 2.1 on 2026-11-23, twice a second (console BATLOG): on USB, unplugged at reading 135, plugged
// back in at 206 (a 2000 mAh cell at about 9%, charging at about 2 A)
static const int16_t PLUG_LOG[240] = {
  3692, 3695, 3692, 3692, 3689, 3689, 3689, 3695, 3689, 3689, 3692, 3695, 3692, 3692, 3689, 3689,
  3692, 3689, 3692, 3689, 3689, 3689, 3692, 3695, 3689, 3689, 3689, 3692, 3689, 3692, 3695, 3695,
  3692, 3692, 3686, 3698, 3695, 3695, 3689, 3695, 3692, 3695, 3698, 3695, 3695, 3695, 3692, 3695,
  3695, 3692, 3695, 3698, 3695, 3695, 3692, 3692, 3695, 3692, 3698, 3692, 3692, 3689, 3692, 3695,
  3698, 3695, 3695, 3695, 3698, 3695, 3698, 3695, 3698, 3689, 3692, 3695, 3695, 3698, 3692, 3695,
  3692, 3695, 3698, 3692, 3695, 3701, 3689, 3692, 3695, 3695, 3698, 3692, 3689, 3692, 3692, 3686,
  3692, 3689, 3695, 3698, 3695, 3692, 3698, 3683, 3698, 3689, 3692, 3692, 3701, 3692, 3704, 3698,
  3695, 3698, 3695, 3707, 3695, 3698, 3695, 3698, 3692, 3698, 3698, 3698, 3695, 3695, 3698, 3695,
  3698, 3701, 3695, 3698, 3695, 3695, 3683, 3592, 3580, 3583, 3577, 3583, 3583, 3571, 3577, 3577,
  3577, 3574, 3577, 3574, 3577, 3574, 3577, 3577, 3574, 3571, 3574, 3571, 3574, 3574, 3580, 3574,
  3571, 3574, 3571, 3571, 3568, 3571, 3571, 3574, 3571, 3574, 3571, 3571, 3571, 3571, 3568, 3565,
  3568, 3568, 3568, 3571, 3571, 3568, 3568, 3568, 3565, 3568, 3568, 3568, 3568, 3568, 3565, 3574,
  3568, 3568, 3568, 3568, 3568, 3562, 3568, 3571, 3568, 3571, 3568, 3574, 3565, 3589, 3680, 3680,
  3683, 3689, 3686, 3686, 3686, 3692, 3686, 3686, 3689, 3683, 3686, 3689, 3689, 3686, 3692, 3689,
  3695, 3689, 3689, 3689, 3686, 3689, 3686, 3686, 3689, 3692, 3689, 3689, 3689, 3689, 3689, 3686
};

TEST(batcurve, plug_steps_in_the_real_log) {
  BatPlugDetect d;
  d.charging = true;  // as if the plugging in had been seen
  uint32_t t = 0;
  for (int i = 0; i < 240; i++, t += 500) {
    bool c = d.sample(PLUG_LOG[i], t);
    if (i < 135) CHECK(c);                // on USB
    if (i >= 140 && i < 206) CHECK(!c);   // unplugged: seen within 2.5 s
    if (i >= 211) CHECK(c);               // plugged back in: seen within 2.5 s
  }
}

TEST(batcurve, plug_ignores_noise_and_small_load_steps) {
  BatPlugDetect d;
  uint32_t t = 0;
  for (int i = 0; i < 400; i++, t += 500) {
    int mv = 3800 + ((i * 7) % 25) - 12;  // +-12 mV of noise
    if (i >= 100 && i < 200) mv -= 30;    // a load (the amplifier, Wi-Fi) taking 30 mV for 50 s
    if (i >= 300) mv += 25;
    CHECK(!d.sample(mv, t));
  }
  d.charging = true;
  for (int i = 0; i < 100; i++, t += 500) CHECK(d.sample(3800 - (i >= 50 ? 30 : 0), t));
}

TEST(batcurve, plug_counts_as_charged_after_a_while_at_the_top) {
  BatPlugDetect d;
  uint32_t t = 0;
  for (int i = 0; i < 20; i++, t += 500) d.sample(4100, t);
  for (int i = 0; i < 20; i++, t += 500) d.sample(4200, t);  // plugged in near the top
  CHECK(d.charging);
  uint32_t t0 = t;
  for (; t - t0 < BAT_FULL_MS - 10000; t += 500) d.sample(4200, t);
  CHECK(d.charging);
  for (; t - t0 < BAT_FULL_MS + 10000; t += 500) d.sample(4200, t);
  CHECK(!d.charging);
  for (int i = 0; i < 20; i++, t += 500) d.sample(4180, t);  // unplugged: a small fall, nothing to change
  CHECK(!d.charging);
}

TEST(batcurve, plug_no_cell) {
  BatPlugDetect d;
  d.charging = true;
  CHECK(!d.sample(0, 0));
  CHECK_EQ(d.n, 0);
}

// The same board started on USB (just flashed), every 2 s for 4 minutes: charging, so no step to see
static const int16_t USB_CLIMB[] = {
  3716, 3719, 3722, 3719, 3722, 3716, 3725, 3728, 3719, 3722, 3728, 3725, 3728, 3731, 3731, 3725, 3722, 3722, 
  3725, 3725, 3725, 3725, 3725, 3728, 3731, 3725, 3725, 3728, 3740, 3734, 3731, 3725, 3725, 3725, 3719, 3725, 
  3719, 3734, 3734, 3728, 3734, 3728, 3731, 3728, 3731, 3722, 3731, 3728, 3731, 3731, 3731, 3728, 3728, 3734, 
  3731, 3734, 3731, 3734, 3734, 3728, 3737, 3728, 3734, 3734, 3728, 3731, 3731, 3731, 3728, 3731, 3734, 3734, 
  3728, 3731, 3734, 3725, 3731, 3740, 3737, 3728, 3731, 3731, 3737, 3743, 3731, 3731, 3737, 3734, 3740, 3740, 
  3731, 3737, 3734, 3743, 3731, 3737, 3743, 3743, 3740, 3728, 3743, 3740, 3731, 3743, 3743, 3749, 3746, 3749, 
  3740, 3743, 3749, 3746, 3734, 3746, 3743, 3734, 3743, 3743, 3743, 3749, 3749, 3746, 3749, 3737, 3746, 3740, 
  3743, 3731
};

TEST(batcurve, plug_climb_after_a_start_on_usb) {
  BatPlugDetect d;
  uint32_t t = 0;
  int n = sizeof(USB_CLIMB) / sizeof(USB_CLIMB[0]);
  for (int i = 0; i < n; i++)
    for (int k = 0; k < 4; k++, t += 500) {  // its readings were 2 s apart: four of ours each
      d.sample(USB_CLIMB[i], t);
      if (t < 3UL * 60 * 1000) CHECK(!d.charging);  // fewer than four minutes: not yet
    }
  CHECK(d.charging);  // after four
}

TEST(batcurve, plug_no_climb_on_the_cell_alone) {
  BatPlugDetect d;
  uint32_t t = 0;
  for (int i = 0; i < 20 * 120; i++, t += 500) {
    int mv = 3800 - i / 80 + ((i * 7) % 25) - 12;  // falling 1.5 mV a minute, with noise
    if (i >= 5 * 120) mv += 9;                     // a load stops: up once,
    if (i >= 5 * 120) mv += (i - 5 * 120) / 120;   // then a slow recovery of 1 mV a minute
    CHECK(!d.sample(mv, t));
  }
}

TEST(batcurve, plug_percentage_holds_across_plugging) {
  BatPlugDetect d;
  d.charging = true;  // as if the plugging in had been seen, with no lift known
  uint32_t t = 0;
  int unplugged = -1, last = -1;
  for (int i = 0; i < 240; i++, t += 500) {
    d.sample(PLUG_LOG[i], t);
    int p = d.percent(PLUG_LOG[i], t);
    if (i == 200) unplugged = p;  // on the cell: about 3%
    if (i >= 211) {
      CHECK(p >= unplugged - 1 && p <= unplugged + 2);  // plugged back in: no jump (it was 3% to 10% before)
      CHECK(p >= last);                                 // and only up while charging
    }
    last = p;
  }
  CHECK(d.lift >= 80 && d.lift <= 130);
}

TEST(batcurve, plug_percentage_only_down_on_the_cell) {
  BatPlugDetect d;
  uint32_t t = 0;
  int last = 101;
  for (int i = 0; i < 400; i++, t += 500) {
    int mv = 3850 - i / 40 + (i >= 200 && i < 260 ? 12 : 0);  // a load stopping for half a minute
    d.sample(mv, t);
    int p = d.percent(mv, t);
    CHECK(p <= last);
    last = p;
  }
}

TEST(batcurve, plug_percentage_reaches_100_at_the_top) {
  BatPlugDetect d;
  uint32_t t = 0;
  for (int i = 0; i < 20; i++, t += 500) d.sample(4090, t);
  for (int i = 0; i < 20; i++, t += 500) d.sample(4200, t);  // plugged in: a 110 mV lift
  CHECK(d.charging);
  CHECK_EQ(d.lift, 110);
  int first = d.percent(4200, t), last = first;
  CHECK(first < 95);
  uint32_t t0 = t;
  for (; t - t0 < BAT_FULL_MS - 60000; t += 500) {
    d.sample(4200, t);
    int p = d.percent(4200, t);
    CHECK(p >= last);
    last = p;
  }
  CHECK(last >= 98);
  for (; t - t0 < BAT_FULL_MS + 60000; t += 500) d.sample(4200, t);
  CHECK(!d.charging);
  CHECK_EQ(d.percent(4200, t), 100);
}

// ---- the board's own reading, and the end of a charge (2026-11-28) ----
// Readings twice a second with the noise of Fedor's XL resting on USB (BATLOG, 2026-11-28: 4093 to 4102 mV)
static const int8_t XL_NOISE[] = { -1, -1, -1, 2, 5, -4, 2, 2, -1, -4, -4, 2, 2, -1, -1, 2, 2, 2, -4 };
struct BatSim {
  BatPlugDetect d;
  uint32_t t = 0;
  uint32_t i = 0;
  float k = 1.0f;  // what the board reads for 1 mV (Fedor's: a full cell as about 4.10 V)
  int read(float trueMv) { return (int)(trueMv * k + 0.5f) + XL_NOISE[i++ % sizeof(XL_NOISE)]; }
  // minutes of readings, the true voltage going from a to b; returns the last percentage
  int run(float a, float b, float minutes, int *minPct = nullptr, int *maxPct = nullptr) {
    int n = (int)(minutes * 120), p = -1;
    for (int j = 0; j < n; j++, t += 500) {
      int mv = read(a + (b - a) * j / (n > 1 ? n - 1 : 1));
      d.sample(mv, t);
      p = d.percent(mv, t);
      if (minPct && p < *minPct) *minPct = p;
      if (maxPct && p > *maxPct) *maxPct = p;
    }
    return p;
  }
};

// a whole charge on a board reading 1.5% low: unplugged at 3.9 V, plugged in (2 A, a 100 mV lift), the climb to
// the charger's 4.2 V, the charger holding it there for 40 minutes, letting go, the rest on USB, then unplugged
TEST(batcurve, cal_learnt_from_the_chargers_4v2) {
  BatSim s;
  s.k = 0.985f;
  s.run(3900, 3895, 3);  // on the cell
  CHECK(!s.d.charging);
  s.run(4000, 4040, 2);  // plugged in
  CHECK(s.d.charging);
  CHECK(s.d.lift >= 90 && s.d.lift <= 110);
  s.run(4040, 4200, 20);  // the climb, with the lift
  CHECK(s.d.charging);
  CHECK_EQ(s.d.cal, BAT_CAL_ONE);  // nothing learnt while it climbs
  int lo = 101, hi = -1;
  s.run(4200, 4200, 40, &lo, &hi);  // the charger's 4.2 V, its current fading
  int want = (int)(BAT_CAL_ONE / 0.985f + 0.5f);
  CHECK(s.d.cal >= want - 3 && s.d.cal <= want + 3);
  CHECK(s.d.calNew);
  CHECK(s.d.cvMv >= 4135 && s.d.cvMv <= 4141);
  s.d.calNew = false;
  s.run(4188, 4172, 30, &lo, &hi);  // let go: 12 mV down at once, then the rest settling
  CHECK(!s.d.charging);
  CHECK(s.d.full);
  CHECK_EQ(s.d.percent(s.read(4172), s.t), 100);
  CHECK(!s.d.calNew);                 // learnt once
  CHECK_EQ(s.run(4172, 4170, 60), 100);  // an hour on USB: still full
  int last = 100;
  lo = 101;
  for (int m = 0; m < 60; m++) {  // unplugged: a 15 mV load, then 1.25 mV a minute
    int p = s.run(4155 - 1.25f * m, 4155 - 1.25f * (m + 1), 1, &lo);
    CHECK(p <= last);
    last = p;
  }
  CHECK(!s.d.full);
  CHECK(!s.d.charging);
  CHECK(last >= 82 && last <= 88);  // 4.08 V: 85% on the curve (the readings here aren't smoothed)
}

// once learnt, the same board reads the true voltage: the top of the next charge is the charger's 4.2 V
TEST(batcurve, cal_makes_the_top_4v2) {
  BatSim s;
  s.k = 0.985f;
  s.d.cal = s.d.calSaved = (uint16_t)(BAT_CAL_ONE / 0.985f + 0.5f);  // as loaded from NVS
  s.d.calSrc = BAT_CAL_CHARGER;
  s.run(3900, 3895, 3);
  s.run(4000, 4040, 2);
  s.run(4040, 4200, 20);
  int hi = -1;
  s.run(4200, 4200, 35, nullptr, &hi);
  CHECK_EQ(hi, 100);  // the lift fades out at the top
  CHECK(s.d.calMv(s.read(4200)) >= 4195 && s.d.calMv(s.read(4200)) <= 4205);
  CHECK(!s.d.calNew);  // nothing new to save
}

// a slow charge near the top climbs about 1.3 mV a minute: that isn't the charger's 4.2 V
TEST(batcurve, cal_not_learnt_from_a_slow_climb) {
  BatSim s;
  s.d.startCharge(30);
  s.run(4060, 4100, 30);
  CHECK(s.d.charging);
  CHECK_EQ(s.d.cvMv, 0);
  CHECK_EQ(s.d.cal, BAT_CAL_ONE);
}

// a flat stretch lower down (the middle of the curve) can't be the charger's 4.2 V: it would be more than 4% off
TEST(batcurve, cal_not_learnt_from_the_middle) {
  BatSim s;
  s.d.startCharge(100);
  s.run(3850, 3851, 30);
  CHECK_EQ(s.d.cvMv, 0);
  CHECK_EQ(s.d.cal, BAT_CAL_ONE);
}

// the charger let go before 30 minutes at the top: the charge still ends, and it's full
TEST(batcurve, charge_ends_when_the_charger_lets_go) {
  BatSim s;
  s.d.startCharge(100);
  s.run(4150, 4200, 8);
  s.run(4200, 4200, 12);
  CHECK(s.d.charging);
  s.run(4188, 4178, 15);
  CHECK(!s.d.charging);
  CHECK(s.d.full);
  CHECK_EQ(s.d.percent(s.read(4178), s.t), 100);
}

// unplugged while charging slowly (a 30 mV step, under BAT_STEP_MV): missed, but the minutes keep falling, so the
// charge ends there, below the top, and not full; the number then only goes down
TEST(batcurve, missed_unplug_ends_the_charge) {
  BatSim s;
  s.run(3850, 3845, 3);
  s.d.startCharge(30);
  s.run(3880, 3900, 10);
  CHECK(s.d.charging);
  int last = 101;
  bool ended = false;
  for (int m = 0; m < 30; m++) {
    int p = s.run(3870 - 1.5f * m, 3870 - 1.5f * (m + 1), 1);
    if (!s.d.charging) {
      if (ended) CHECK(p <= last);
      ended = true;
      last = p;
    }
  }
  CHECK(ended);
  CHECK(!s.d.full);
  CHECK(last < 50);
}

// started on USB with a full cell (after a flash or an update): no step, but it sits still at the top, so full
TEST(batcurve, full_found_after_a_start_on_usb) {
  BatSim s;
  int p = s.run(4176, 4176, 5);
  CHECK(!s.d.full);
  CHECK(p >= 97 && p < 100);
  CHECK_EQ(s.run(4176, 4176, 10), 100);
  CHECK(s.d.full);
  CHECK(!s.d.charging);
}

// the cell alone near the top keeps falling under the board's load: never taken for full
TEST(batcurve, not_full_on_the_cell_at_the_top) {
  BatSim s;
  for (int m = 0; m < 40; m++) {
    s.run(4195 - 1.0f * m, 4195 - 1.0f * (m + 1), 1);
    CHECK(!s.d.full);
    CHECK(!s.d.charging);
  }
}

// Fedor's XL: reading 1.5% low, full and resting on USB, nothing learnt: at first it shows the 87% he saw; after half
// an hour still up there it takes a first correction from the resting cell, and shows 100%
TEST(batcurve, uncalibrated_board_corrects_itself_on_usb) {
  BatSim s;
  s.k = 0.985f;
  int p = s.run(4160, 4160, 15);
  CHECK(!s.d.full);  // 4.10 V as read: under the top
  CHECK(p >= 86 && p <= 89);
  CHECK_EQ(s.d.calSrc, BAT_CAL_NONE);
  s.run(4160, 4160, 14);
  CHECK_EQ(s.d.calSrc, BAT_CAL_NONE);  // (half an hour in all)
  p = s.run(4160, 4160, 2);
  CHECK_EQ(s.d.calSrc, BAT_CAL_REST);
  CHECK(s.d.calNew);
  int want = (int)(BAT_REST_MV * BAT_CAL_ONE / (4160 * 0.985f) + 0.5f);
  CHECK(s.d.cal >= want - 3 && s.d.cal <= want + 3);
  CHECK(s.d.full);
  CHECK_EQ(p, 100);
  s.d.calNew = false;
  CHECK_EQ(s.run(4160, 4160, 60), 100);
  CHECK(!s.d.calNew);  // taken once
}

// the first correction from a resting cell gives way to the charger's 4.2 V at the next charge
TEST(batcurve, cal_rest_gives_way_to_the_charger) {
  BatSim s;
  s.k = 0.985f;
  s.run(4185, 4185, 35);  // a cell resting a little higher than BAT_REST_MV
  CHECK_EQ(s.d.calSrc, BAT_CAL_REST);
  int rest = s.d.cal;
  s.d.calNew = false;
  s.run(3900, 3895, 3);  // unplugged and used,
  s.run(4000, 4040, 2);  // plugged in again
  s.run(4040, 4200, 20);
  s.run(4200, 4200, 15);
  CHECK_EQ(s.d.calSrc, BAT_CAL_CHARGER);
  CHECK(s.d.calNew);  // (saved: a new source)
  int want = (int)(BAT_CAL_ONE / 0.985f + 0.5f);
  CHECK(s.d.cal >= want - 3 && s.d.cal <= want + 3);
  CHECK(rest < want);  // the estimate was a little off, as expected
}

// a multimeter's correction (BATCAL) stays through a charge, which still ends at the charger's 4.2 V
TEST(batcurve, cal_from_a_meter_stays) {
  BatSim s;
  s.k = 0.985f;
  s.d.cal = s.d.calSaved = 10140;
  s.d.calSrc = BAT_CAL_METER;
  s.run(3900, 3895, 3);
  s.run(4000, 4040, 2);
  s.run(4040, 4200, 20);
  s.run(4200, 4200, 15);
  CHECK(s.d.cvMv != 0);
  CHECK_EQ(s.d.cal, 10140);
  CHECK_EQ(s.d.calSrc, BAT_CAL_METER);
  CHECK(!s.d.calNew);
  s.run(4188, 4170, 30);
  CHECK(!s.d.charging);
  CHECK(s.d.full);
  s.run(4170, 4170, 40);  // resting: no estimate over it either
  CHECK_EQ(s.d.cal, 10140);
}

// on the cell near the top, falling under the board's load: no first correction taken from it
TEST(batcurve, cal_rest_not_taken_on_the_cell) {
  BatSim s;
  s.k = 0.985f;
  for (int m = 0; m < 60; m++) s.run(4190 - 0.7f * m, 4190 - 0.7f * (m + 1), 1);
  CHECK_EQ(s.d.calSrc, BAT_CAL_NONE);
  CHECK_EQ(s.d.cal, BAT_CAL_ONE);
}

// a cell resting right on the top's edge: once full, it stays 100%, it doesn't flicker between 100 and 94
TEST(batcurve, full_doesnt_flicker_at_the_edge) {
  BatSim s;
  s.d.calSrc = BAT_CAL_CHARGER;  // (corrected already: no estimate)
  s.run(BAT_FULL_MV + 1, BAT_FULL_MV + 1, 11);
  CHECK(s.d.full);
  int lo = 101;
  s.run(BAT_FULL_MV - 1, BAT_FULL_MV - 1, 60, &lo);
  CHECK_EQ(lo, 100);
  CHECK(s.d.full);
  s.run(BAT_FULL_MV - 1, BAT_FULL_MV - BAT_FULL_HYST - 3, 10);  // falling: on the cell
  CHECK(!s.d.full);
}

// unplugged while the charger still holds 4.2 V (its current not yet faded): the step is seen, so not full, and the
// 4.2 V it had already found is kept
TEST(batcurve, unplugged_during_the_4v2_keeps_what_it_learnt) {
  BatSim s;
  s.k = 1.02f;  // a board reading 2% high
  s.run(3900, 3895, 3);
  s.run(4000, 4040, 2);
  s.run(4040, 4200, 20);
  s.run(4200, 4200, 12);
  int want = (int)(BAT_CAL_ONE / 1.02f + 0.5f);
  CHECK(s.d.cal >= want - 3 && s.d.cal <= want + 3);
  CHECK(s.d.charging);
  int p = s.run(4140, 4138, 1);  // unplugged: 60 mV down at once
  CHECK(!s.d.charging);
  CHECK(!s.d.full);
  CHECK(p >= 92 && p <= 95);
  CHECK(s.d.cal >= want - 3 && s.d.cal <= want + 3);
}

// a slow charge on a board reading 2% high: up past the top for over 30 minutes while still climbing, so not charged
// yet; it is once the charger's 4.2 V has been seen, and the board has learnt it
TEST(batcurve, slow_charge_waits_for_the_4v2) {
  BatSim s;
  s.k = 1.02f;
  s.d.startCharge(25);
  s.run(4060, 4180, 40);
  CHECK(s.d.charging);
  CHECK(s.d.topSince != 0);
  CHECK_EQ(s.d.cvMv, 0);
  s.run(4200, 4200, 12);
  CHECK(!s.d.charging);
  CHECK(s.d.full);
  int want = (int)(BAT_CAL_ONE / 1.02f + 0.5f);
  CHECK(s.d.cal >= want - 3 && s.d.cal <= want + 3);
}
