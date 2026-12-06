// A mild snap for tilt: steering by tilting the device, what's steered settles onto the nearest thing worth being under
// when the tilt is gentle, as a finger or the arrow keys put it there exactly (Fedor, 2026-12-06: "using your finger or
// keyboard keys is MUCH more accurate and easier. It makes it less fun for those that are on a small device. Maybe this
// is something that we need to incorporate in all of our games that include tilt"). Only for tilt: a finger and the
// keys steer as they did. Berry Defend had it first (rushdefend.h rdStep()); Berry Drop (under the berry), Volley Ball
// (under where the ball comes down, volley.h vbSnapX()) and PikaSurf (into the open lane, surf.h surfSnapX()) have it
// too, the same snap (Fedor, the same day: "Berry Defend's snap feels great. Lets follow that model to start"). Not
// Reel Fishing's aim ring nor a battle's Poke Ball throw (Fedor: "Lets remove this from Reel Fishing, its good the way
// it is, nothing for the pokeball throw either").
#pragma once
#include <math.h>

#define TILT_SNAP_R 34.0f     // px: a thing this close to x pulls it in...
#define TILT_SNAP_FREE 0.45f  // ...unless the tilt's past this: the player means to go elsewhere
#define TILT_SNAP_RATE 7.0f   // how fast it's pulled in: about 63% of the way in 1/7 s

// x after dt s of a gentle tilt with target the nearest thing to it (NAN: none), pulled toward it by up to maxV px a
// second; tilt (-1..1) is what the player's doing. Not pulled past it, nor at all from more than TILT_SNAP_R away
inline float tiltSnap(float x, float target, float tilt, float dt, float maxV) {
  if (target != target || fabsf(tilt) > TILT_SNAP_FREE) return x;
  float d = target - x;
  if (fabsf(d) > TILT_SNAP_R || (tilt * d < 0 && fabsf(tilt) > 0.12f)) return x;  // (tilting away from it: let it go)
  float k = TILT_SNAP_RATE * dt, step = d * (k > 1 ? 1 : k), most = maxV * dt;
  if (step > most) step = most;
  if (step < -most) step = -most;
  return x + step;
}
