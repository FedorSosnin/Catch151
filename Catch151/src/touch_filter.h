#pragma once
#include <stdint.h>

// The XL's touch, read every 8 ms (ws21_hal.h KnomiTouch): what its reads say about the finger, with the glitches of
// single reads taken out (Fedor, 2026-12-01, on the XL: "you will occasionally get a flash of another screen as you
// click on things"; Dungeon Crawler closing by itself).
//
// The XL's touch task queues every press and lift it sees, so a quick tap is never lost while a frame is drawn. That
// also kept every glitch of the chip's reads: a read that failed (the bus) or came back empty for one sample in the
// middle of a touch was a lift, and the next read a new press. A control acts the moment it's touched, so one touch
// was two taps: the first opened a screen, the second pressed whatever lay under the finger on it (the screen showed
// for a frame, then the next one). The Knomi asks the chip every 20 ms, and only the state it finds then, so a
// glitch there mostly fell between two looks. A read far from the last one, for one sample (a garbled read, or the
// finger rolling off as it lifts), moved the finger there: a touch low on the screen lifting "high" was a swipe up,
// which leaves any game.
//
// So:
// - a read that failed, or that says something the chip can't (more than one finger, a point off its 480 x 480),
//   changes nothing;
// - a lift is taken when TF_LIFT_READS reads in a row find no finger; a finger found before that was only a gap;
// - a point more than TF_JUMP px from the last one is held back for a read: taken if the next is also that far from
//   the last (the finger really moved fast), dropped if the next is back near it, or if the finger lifts.
// The counts are the console's TOUCHSTAT (how often each happened on the board).
#define TF_LIFT_READS 2  // reads in a row with no finger: a lift (8 ms apart on the XL: 16 ms at most added)
#define TF_JUMP 140      // px from the last point in one read: held back (a finger at 1.5 m/s moves ~110 px in 8 ms)

enum TfRead : uint8_t {
  TF_FAIL,    // the read failed, or made no sense
  TF_NONE,    // no finger
  TF_FINGER,  // a finger, at (x, y)
};

struct TouchFilter {
  bool down = false;    // what the reads say, glitches out: a finger on it...
  int16_t x = 0, y = 0;  // ...and where (the last place it was, after a lift)
  uint8_t noneRun = 0;   // reads in a row with no finger, while down
  bool held = false;     // a point far from the last, waiting for the next read
  int16_t hx = 0, hy = 0;
  uint32_t fails = 0, gaps = 0, jumps = 0;  // reads that changed nothing; gaps bridged; far points dropped

  // one read; true if down or (x, y) changed
  bool feed(TfRead r, int16_t rx, int16_t ry) {
    if (r == TF_FAIL) {
      fails++;
      return false;
    }
    if (r == TF_NONE) {
      if (!down) return false;
      if (++noneRun < TF_LIFT_READS) return false;
      if (held) jumps++;  // (a far point just before the lift: the finger rolling off, not a move)
      held = false;
      down = false;
      noneRun = 0;
      return true;
    }
    if (!down) {  // a press
      down = true;
      x = rx, y = ry;
      noneRun = 0;
      held = false;
      return true;
    }
    if (noneRun) gaps++;  // a read or so with no finger, the finger still there: no lift
    noneRun = 0;
    if (far(rx, ry, x, y)) {
      if (!held) {
        held = true;
        hx = rx, hy = ry;
        return false;
      }
      held = false;  // two far reads in a row: it moved
      x = rx, y = ry;
      return true;
    }
    if (held) jumps++;  // the far one was a glitch: back near the last point
    held = false;
    if (rx == x && ry == y) return false;
    x = rx, y = ry;
    return true;
  }

  static bool far(int16_t ax, int16_t ay, int16_t bx, int16_t by) {
    int32_t dx = ax - bx, dy = ay - by;
    return dx * dx + dy * dy > (int32_t)TF_JUMP * TF_JUMP;
  }
};

// The chip's 5 bytes from register 0x02 (finger count, then X and Y high and low; the CST816S's and the CST820's
// layout): a finger and where on the panel, no finger, or nonsense (more than one finger, a point off the panel)
inline TfRead tfDecode(const uint8_t b[5], int panel, int32_t *px, int32_t *py) {
  const uint8_t n = b[0] & 0x0F;
  if (n == 0) return TF_NONE;
  if (n > 1) return TF_FAIL;
  *px = (b[1] & 0x0F) << 8 | b[2];
  *py = (b[3] & 0x0F) << 8 | b[4];
  if (*px >= panel || *py >= panel) return TF_FAIL;
  return TF_FINGER;
}
