#include "pet.h"
#include "battle.h"
#include "tower.h"
#include "zones.h"
#include "minigames.h"
#include "dex.h"
#include "audio.h"
#include <new>
#include "textprefs.h"

void Pet::begin() {
  prefs.begin(SAVE_NS, false);
  if (!prefs.getBool("init", false)) {
    prefs.putBool("init", true);
    keptId = 0;  // a new game: a new id, so a board's flash can't bring back an older game's kept ones
    while (!keptId) keptId = (uint32_t)random(0x7FFFFFFF);
    prefs.putUInt("kpid", keptId);
    newEgg();
  } else {
    load();
  }
  bootSeen = prefs.getUInt("seen", 0);
  bootLife = lifeMin;
  lastTick = millis();
  // V2: a gamer tag made up for a player who has none (a new one, or one who closed its keyboard before 2.2.19), so
  // their scores show on the leaderboard as something; asked once to pick their own, before the first game chosen
  if (!gamerTag[0]) {
    gamerTagStarter((uint32_t)random(0x7FFFFFFF), gamerTag);
    tagGiven = true;
    pendingSave = true;
  }
}

void Pet::newEgg(bool keepNeeds) {
  ceremony = CER_NONE;
  neglectTicks = 0;
  weight = 0;
  speciesId = -1;
  prevSpeciesId = -1;
  eggTarget = pickEggSpecies();  // hidden species based on rarity and pokedex
  starterPick = (registeredCount() == 0);  // first game: the player picks the starter
  eggPick = !starterPick && lastEnd != CER_RUNAWAY;  // after a runaway the egg is decided by the draw
  // shiny roll: 1/4 after a good goodbye; otherwise 1/48 base, better with high streak/bond
  int shinyBase = SHINY_AFTER_GOODBYE;
  if (lastEnd != CER_FAREWELL && lastEnd != CER_RELEASE) {
    shinyBase = 48 - careBonus();
    if (shinyBase < 8) shinyBase = 8;
  }
  eggShiny = (random(shinyBase) == 0);
  // V2 (Fedor): no egg and no shiny roll. The four starters until a Pokemon of yours got to 3 days old (once a
  // goodbye had been offered, before the Lv 100 Club), then any base form in the Pokedex, regular or shiny: a Pokemon
  // is shiny only when you pick a shiny form you own. With any that wait (the Lv 100 Club), the pick's grid, them first
  starterPick = (!pickOk || eggChoiceCount() == 0) && keptN == 0;
  eggPick = !starterPick;
  eggShiny = false;
  eggStars = 0;  // picking a form sets its band; a drawn egg rolls 90-110
  eggTaps = 0;
  joy = 80;
  if (!keepNeeds) {  // (a Send keeps the others: the one you pick takes them over, as a swap)
    fullness = 80;
    energy = 80;
    hygiene = 100;
    poops = 0;
  }
  ageMinutes = 0;
  careMistakes = 0;
  mistakeCooldown = 0;
  sleeping = false;
  save();
}

// offline progression: time passed even while it was off, but with
// mercy: bars drop with a floor of 15 (it comes back hungry, not dead),
// with no neglect or runaways while away
static uint8_t dropTo(uint8_t v, uint8_t d, uint8_t fl) {
  if (v <= fl) return v;
  return (v - fl > d) ? v - d : fl;
}

void Pet::setClock(uint32_t nowEpoch) {
  lastSeenEpoch = nowEpoch;
  advanceDay();
  if (nowEpoch) save();  // saved right away: a power cut doesn't lose the reference
}

void Pet::noteTime(uint32_t nowEpoch) {
  if (!nowEpoch) return;
  lastSeenEpoch = nowEpoch;
  advanceDay();
}

// The day follows the clock's, with three guards, so setting the clock (the time screen, the computer's)
// can't hand out days: it never goes back; a new one needs DAY_MIN_LIVED minutes lived since the last
// began; and it skips ahead several only if the game lived through them. On network time the day is
// taken to begin at midnight, so starting it at 2 pm doesn't push tomorrow's candies to 2 am.
void Pet::advanceDay() {
  if (!lastSeenEpoch) return;
  uint32_t d = lastSeenEpoch / 86400;
  if (d <= gameDay) return;
  bool first = gameDay == 0;
  if (!first) {
    uint32_t lived = lifeMin - dayLife;
    if (lived < DAY_MIN_LIVED) return;
    uint32_t most = gameDay + 1 + (lived - DAY_MIN_LIVED) / 1440;
    if (d > most) d = most;
  }
  bool clockDay = d == lastSeenEpoch / 86400;  // not held back: the clock's own day
  gameDay = d;
  if (!metDay && !isEgg() && !starterPick && !eggPick) {  // V2: the day it came, as near as its age tells
    uint32_t back = ageMinutes / 1440;
    metDay = back < d ? d - back : 1;
  }
  dayLife = lifeMin - (clockDay && (first || clockTrusted) ? (lastSeenEpoch % 86400) / 60 : 0);
  pendingSave = true;
}

void Pet::syncClock(uint32_t nowEpoch) {
  uint32_t seen = prefs.getUInt("seen", 0);
  lastSeenEpoch = nowEpoch;
  if (nowEpoch == 0) return;
  applyAway((seen && nowEpoch > seen) ? (nowEpoch - seen) / 60 : 0);
}

void Pet::trustedTime(uint32_t utc, uint32_t localNow, bool measure) {
  if (utc < CLOCK_SANE_UTC) return;
  if (localNow) lastSeenEpoch = localNow;
  // minutes since the last trusted time, against those the game lived meanwhile (ticks, time away). A
  // save from before this was counted measures once from the local time it was saved at.
  uint32_t real = 0, lived = 0;
  if (refUtc) {
    real = utc > refUtc ? (utc - refUtc) / 60 : 0;
    lived = lifeMin - refLife;
  } else {
    real = (bootSeen && localNow > bootSeen) ? (localNow - bootSeen) / 60 : 0;
    lived = lifeMin - bootLife;
  }
  applyAway(measure && real > lived ? real - lived : 0);
  refUtc = utc;  // a game ahead of it (a minute of drift) starts over from here: nothing is taken back
  refLife = lifeMin;
  save();
}

void Pet::awayMinutes(uint32_t mins) {
  if (mins) applyAway(mins);
}

void Pet::applyAway(uint32_t mins) {
  lifeMin += mins;  // lived, even while it waits for a starter or says goodbye
  if (mins < 2 || ceremony != CER_NONE || starterPick || eggPick) {
    advanceDay();
    save();  // first time, no time to apply, or still choosing what to raise
    return;
  }
  if (mins > AWAY_CAP_MIN) mins = AWAY_CAP_MIN;

  for (uint32_t i = 0; i < mins; i++) {
    ageMinutes++;
    if (isEgg()) {
      if (ageMinutes >= 3) hatch();  // hatches while you were away
      continue;
    }
    if (sleeping) {  // rest: drops slowly with a floor, same as live
      energy = clamp100(energy + 6);
      if (ageMinutes % 2 == 0) {
        fullness = dropTo(fullness, 1, 30);
        joy = dropTo(joy, 1, 35);
      }
      if (ageMinutes % 3 == 0) hygiene = dropTo(hygiene, 1, 45);
      careMinute(true);
      continue;
    }
    fullness = dropTo(fullness, 2, 15);
    energy = dropTo(energy, 1, 15);
    hygiene = dropTo(hygiene, 1, 15);
    joy = dropTo(joy, 1, 15);
    careMinute(false);
  }
  if (!isEgg()) {
    if (!sleeping) {  // no pooping while sleeping
      uint8_t p = poops + mins / 240;
      poops = p > 3 ? 3 : p;
    }
    // evolution is NOT applied offline: it is left ready and the user triggers it
    // by tapping the critter when it returns (so they see the transformation)
  }
  Serial.printf("offline: %u min applied (lv.%u)\n", mins, level());
  checkOpen();
  advanceDay();
  save();
}

void Pet::update(uint32_t nowMs) {
  // end of ceremony: the creature leaves and a new egg remains
  if (ceremony != CER_NONE && !timeLeft(ceremonyUntil)) {
    newEgg();
    return;
  }
  if (isEgg() && !starterPick && !eggPick && ceremony == CER_NONE) {  // V2 has no egg: an older version's hatches now
    hatch();
    return;
  }
  while (nowMs - lastTick >= PET_TICK_MS) {
    lastTick += PET_TICK_MS;
    lifeMin++;  // even while choosing or saying goodbye: the trainer's time
    tick();
    advanceDay();
  }
}

// Good care forges defense: every GOOD_CARE_MIN minutes of it = +1 DEF. Sleep counts (needs dip
// overnight by design, and waking it starts the grace again); awake, a need under 40 is forgiven for
// CARE_GRACE_MIN minutes, about the time to notice and feed it, and then the streak starts over.
void Pet::careMinute(bool asleep) {
  if (asleep || lowestStat() >= 40) lowTicks = 0;
  else if (lowTicks <= CARE_GRACE_MIN) lowTicks++;
  if (lowTicks > CARE_GRACE_MIN) {
    goodTicks = 0;
    return;
  }
  if (++goodTicks >= GOOD_CARE_MIN) {
    goodTicks = 0;
    if (trDef < 100) trDef++;
  }
}

void Pet::tick() {
  if (ceremony != CER_NONE) return;  // time stops during the goodbye
  if (eggPick) return;      // same as when picking the starter: the egg has no species yet
  if (starterPick) return;  // the game doesn't start until a starter is picked: if
                            // time ran here, the egg would hatch on its own at
                            // 3 min with the drawn species and the player's
                            // choice would be lost
  ageMinutes++;

  if (isEgg()) {
    if (ageMinutes >= 3) hatch();  // if you don't touch it, it hatches on its own after 3 min
    return;
  }
  checkOpen();  // V2: 3 days old: the Pokedex's SWAP and RAISE open (the Lv 100 Club)

  // sleep is rest: energy recovers and needs drop MUCH
  // slower than awake and with a floor (it wakes up wanting some cuddles, not at
  // zero, no neglect or runaways). awake: food -2/min, hyg/joy -1/min.
  // Weight still burns, and the good-care streak keeps counting.
  // The yard is rest too, awake (Fedor 2026-12-17: "being on the party screen is the same as being on the sleep
  // screen ... the pokemon recharges and nothing else is spent"): the same minute, its level-up chime as awake
  if (sleeping || resting) {
    if (!sleeping && ageMinutes % MINUTES_PER_LEVEL == 0 && ageMinutes / MINUTES_PER_LEVEL < LEVEL_MAX) sfxPlay(SFX_LEVEL);
    energy = clamp100(energy + 6);
    if (weight > 0 && ageMinutes % (2 * WGT_BURN_MIN) == 0) weight--;
    if (ageMinutes % 2 == 0) {                 // ~4x slower than awake
      fullness = dropTo(fullness, 1, 30);
      joy = dropTo(joy, 1, 35);
    }
    if (ageMinutes % 3 == 0) hygiene = dropTo(hygiene, 1, 45);
    careMinute(true);
    checkMedals();  // can still cross a level by age while sleeping
    if (++ticksSinceSave >= 5) pendingSave = true;
    return;
  }

  if (ageMinutes % MINUTES_PER_LEVEL == 0 && ageMinutes / MINUTES_PER_LEVEL < LEVEL_MAX) sfxPlay(SFX_LEVEL);  // leveled up (awake)

  fullness = clamp100(fullness - 2);
  // with company (Party Boost) energy drops a quarter slower: three minutes in four
  bool tires = !partyBoost || ageMinutes % PARTY_ENERGY_SKIP_MIN != 0;
  if (tires) energy = clamp100(energy - 1);
  if (fullness > 40 && poops < 3 && random(100) < 15) poops++;

  hygiene = clamp100(hygiene - 1 - 4 * poops);
  // overweight makes it lazy: energy drops twice as fast
  if (weight > 50 && tires) energy = clamp100(energy - 1);
  if (weight > 0 && ageMinutes % WGT_BURN_MIN == 0) weight--;

  careMinute(false);

  int dJoy = -1;
  if (fullness < 30) dJoy -= 2;
  if (hygiene < 30) dJoy -= 2;
  joy = clamp100(joy + dJoy);

  // Neglect: leaving a stat on the floor counts as a care
  // mistake (with a cooldown so the same neglect isn't counted every minute)
  if (mistakeCooldown > 0) mistakeCooldown--;
  if (lowestStat() <= 10 && mistakeCooldown == 0) {
    careMistakes++;
    mistakeCooldown = 60;
    if (bond > 1) bond--;  // neglect cools the bond, but without wiping it out:
                           // at -3 every 30 min it lost far more than could be
                           // gained in a whole day and the bond got stuck
  }

  checkMedals();  // evolution is triggered by the user (canEvolveNow + tap), not the tick

  // total abandonment: with EVERYTHING at zero for an hour it is ready to run away;
  // it does NOT leave on its own, the user triggers it with the button (sad ending, witnessed)
  if (fullness == 0 && joy == 0 && energy == 0 && hygiene == 0) {
    if (neglectTicks < RUNAWAY_TICKS) neglectTicks++;
  } else {
    neglectTicks = 0;  // a single act of care saves it
  }

  // periodic autosave: do NOT write to flash here (runs inside the loop,
  // while animating); just flag it and let the loop flush it when dimming
  if (++ticksSinceSave >= 5) pendingSave = true;
}

// flushes the pending periodic save (called by the loop at a moment with no
// animation so the write stall to flash isn't visible)
void Pet::flushSave() {
  if (pendingSave) save();
  if (keptDirty) keptWrite();
}

// are there unregistered members left in this base's evolution line?
bool Pet::lineHasUnregistered(int16_t base) const {
  int16_t cur = base;
  for (int guard = 0; cur >= 1 && cur <= 151 && guard < 6; guard++) {
    if (!isRegistered(cur)) return true;
    if (cur == DEX_EEVEE) {
      for (int16_t b = 134; b <= 136; b++)
        if (!isRegistered(b)) return true;
      return false;
    }
    cur = DEX_TBL[cur].evolvesTo;
  }
  return false;
}

uint8_t Pet::eggRarity() const {
  return (eggTarget >= 1 && eggTarget <= 151) ? DEX_TBL[eggTarget].rarity : R_COMMON;
}

// picks the egg species: rarity roll (improved by a full goodbye,
// penalized by a runaway) and bias toward incomplete lines
int16_t Pet::pickEggSpecies() {
  // first game: classic starter
  if (registeredCount() == 0) {
    return CLASSIC_DEX[random(NUM_CLASSIC_DEX)];
  }

  uint8_t tier = R_COMMON;
  if (lastEnd != CER_RUNAWAY) {
    bool blessed = (lastEnd == CER_FAREWELL);
    int rare = (blessed ? 45 : 27) + careBonus();
    int leg = (registeredCount() >= 25) ? (blessed ? 10 : 3) + careBonus() / 3 : 0;
    int r = random(100);
    if (r < leg) tier = R_LEGENDARY;
    else if (r < leg + rare) tier = R_RARE;
  }

  // tier candidates with an incomplete line; if none, drop a tier;
  // if the tier's pokedex is complete, any of the tier will do
  for (int pass = 0; pass < 2; pass++) {
    for (int t = tier; t >= R_COMMON; t--) {
      int16_t cand[80];
      int n = 0;
      for (int16_t d = 1; d <= 151 && n < 80; d++) {
        if (DEX_TBL[d].rarity != t) continue;
        if (pass == 0 && !lineHasUnregistered(d)) continue;
        cand[n++] = d;
      }
      if (n > 0) return cand[random(n)];
    }
  }
  return CLASSIC_DEX[random(NUM_CLASSIC_DEX)];  // unreachable, just in case
}

bool Pet::chooseEgg(int16_t dex, bool shinyForm) {
  return eggPick && choosePick(dex, shinyForm);  // (V2: the pick's choices, the kept ones first)
}
bool Pet::hatchPicked(int16_t dex, bool shinyForm) {
  if (!eggChoice(dex, shinyForm)) return false;
  eggTarget = dex;
  eggShiny = shinyForm;  // (V2: shiny only if picked: newEgg() rolls none)
  eggStars = starsOf(dex, shinyForm);  // a 3-star form hatches a 3-star Pokemon
  eggPick = starterPick = false;
  hatch();  // V2: no egg, it's yours at once
  return true;
}

uint8_t Pet::fightPays() {
  uint8_t earned = 0;
  if (++masterBar >= MASTER_FIGHTS) {
    masterBar = 0;
    if (masterBalls < MASTER_MAX) masterBalls++;
    earned |= 1;
  }
  if (++ultraBar >= ULTRA_FIGHTS) {
    ultraBar = 0;
    if (ultraBalls < ULTRA_MAX) ultraBalls++;
    earned |= 2;
  }
  pendingSave = true;  // (the fight's own result saves it at once)
  return earned;
}
bool Pet::useUltraBall() {
  if (!ultraBalls) return false;
  ultraBalls--;
  pendingSave = true;
  return true;
}
bool Pet::useMasterBall() {
  if (!masterBalls) return false;
  masterBalls--;
  pendingSave = true;
  return true;
}

bool Pet::repelPlay(uint32_t ms) {
  uint32_t t = repelMs + ms, sec = repelPlaySec + t / 1000;
  repelMs = t % 1000;
  bool earned = false;
  for (; sec >= REPEL_PLAY_S; sec -= REPEL_PLAY_S) {
    if (repelHeld < REPEL_MAX) repelHeld++;
    earned = true;
  }
  repelPlaySec = (uint16_t)sec;
  if (earned) pendingSave = true;
  return earned;
}
bool Pet::useRepel() {
  if (!repelHeld || repelOn()) return false;
  repelHeld--;
  repelUntil = lifeMin + REPEL_MIN;
  save();
  return true;
}
// a species' strength: its base stats added up
static int dexPower(int16_t d) { return DEX_TBL[d].bHp + DEX_TBL[d].bAtk + DEX_TBL[d].bDef + DEX_TBL[d].bSpe; }
bool Pet::repelKeepsAway(int16_t dex) const {
  return repelOn() && speciesId >= 1 && dexPower(dex) < dexPower(speciesId);
}
bool Pet::zoneComplete(uint8_t zone) const { return zoneCaught(zone) >= zoneSize(zone); }

void Pet::chooseStarter(int16_t dex, bool shinyForm) {
  if (keptFind(dex, shinyForm && hasForm(dex, true)) >= 0) {  // (one that waits: it comes back, never a second)
    eggPick = true;
    choosePick(dex, shinyForm && hasForm(dex, true));
    return;
  }
  eggTarget = dex;
  eggShiny = shinyForm && hasForm(dex, true);
  eggStars = hasForm(dex, eggShiny) ? starsOf(dex, eggShiny) : 0;  // one you have: its stars, as a pick's
  starterPick = eggPick = false;
  hatch();
}

int16_t Pet::registeredAt(int idx) const {
  for (int16_t d = 1; d <= 151; d++)
    if (isRegistered(d) && idx-- == 0) return d;
  return 0;
}

bool Pet::eggChoice(int16_t dex, bool shinyForm) const {
  return hasForm(dex, shinyForm) && DEX_TBL[dex].rarity != R_EVO;
}

int16_t Pet::eggChoiceAt(int idx, bool &shinyForm) const {
  for (int16_t d = 1; d <= 151; d++)
    for (int f = 0; f < 2; f++)
      if (eggChoice(d, f) && idx-- == 0) {
        shinyForm = f;
        return d;
      }
  return 0;
}

uint16_t Pet::eggChoiceCount() const {
  uint16_t n = 0;
  for (int16_t d = 1; d <= 151; d++) n += eggChoice(d, false) + eggChoice(d, true);
  return n;
}

static void setDexBit(uint8_t *bits, int16_t dex, bool on) {
  uint8_t m = 1 << ((dex - 1) & 7);
  if (on) bits[(dex - 1) >> 3] |= m;
  else bits[(dex - 1) >> 3] &= ~m;
}

uint8_t Pet::starsOf(int16_t dex, bool shinyForm) const {
  if (dex < 1 || dex > 151) return 0;
  int i = (dex - 1) * 2 + (shinyForm ? 1 : 0);
  return (dexStars[i >> 2] >> ((i & 3) * 2)) & 3;
}

void Pet::setStars(int16_t dex, bool shinyForm, uint8_t stars) {
  if (dex < 1 || dex > 151) return;
  int i = (dex - 1) * 2 + (shinyForm ? 1 : 0), sh = (i & 3) * 2;
  dexStars[i >> 2] = (uint8_t)((dexStars[i >> 2] & ~(3 << sh)) | ((stars & 3) << sh));
}

uint8_t Pet::starsFromGenes(int atk, int def, int spe) {
  int avg = (atk + def + spe + 1) / 3;  // rounded
  return avg <= GENE_BAND_1 ? 1 : avg <= GENE_BAND_2 ? 2 : 3;
}

uint8_t Pet::rollStars() {
  int r = random(100);
  return r < STAR_PCT_3 ? 3 : r < STAR_PCT_3 + STAR_PCT_2 ? 2 : 1;
}

// one form into the Pokedex; true if this form is new. One you already have keeps the higher stars.
bool Pet::addForm(int16_t dex, bool shinyForm, uint8_t stars) {
  if (dex < 1 || dex > 151) return false;
  if (stars < 1 || stars > 3) stars = rollStars();
  if (hasForm(dex, shinyForm)) {
    if (stars > starsOf(dex, shinyForm)) setStars(dex, shinyForm, stars);
    return false;
  }
  setStars(dex, shinyForm, stars);
  bool had = isRegistered(dex);
  setDexBit(dexReg, dex, true);
  if (shinyForm) {
    setDexBit(dexShinyReg, dex, true);
    if (!had) setDexBit(dexShinyOnly, dex, true);  // only the shiny one so far
  } else {
    setDexBit(dexShinyOnly, dex, false);
  }
  return true;
}

// one form out of the Pokedex: the species stays while the other form is there
void Pet::removeForm(int16_t dex, bool shinyForm) {
  if (!hasForm(dex, shinyForm)) return;
  setStars(dex, shinyForm, 0);
  bool other = hasForm(dex, !shinyForm);
  if (shinyForm) setDexBit(dexShinyReg, dex, false);
  setDexBit(dexShinyOnly, dex, other && !shinyForm);
  if (!other) setDexBit(dexReg, dex, false);
}

uint16_t Pet::formCount() const {
  uint16_t n = 0;
  for (int16_t d = 1; d <= 151; d++) n += hasForm(d, false) + hasForm(d, true);
  return n;
}

int16_t Pet::formAt(int idx, bool &shinyForm) const {
  for (int16_t d = 1; d <= 151; d++)
    for (int f = 0; f < 2; f++)
      if (hasForm(d, f) && idx-- == 0) {
        shinyForm = f;
        return d;
      }
  return 0;
}

void Pet::registerSpecies(int16_t dex) { addForm(dex, shiny, petStars()); }  // the one you raised: its own stars

// streak and bond improve the egg draw (0..~14)
int Pet::careBonus() const {
  int s = streak > 30 ? 30 : streak;
  return s / 3 + bond / 25;
}

// first care of the day: advances the streak and strengthens the bond
void Pet::registerCare() {
  if (isEgg() || ceremony != CER_NONE) return;
  uint32_t d = today();
  if (d == 0 || d == lastCareDay) return;  // no clock, or already counted today
  if (lastCareDay == 0 || d == lastCareDay + 1) {
    streak++;
  } else {
    streak = 1;        // there was a gap of days
    lastMilestone = 0;
  }
  lastCareDay = d;
  bondToday = 0;
  if (streak > bestStreak) bestStreak = streak;
  bond = clamp100(bond + 4);
  uint16_t ms = (streak >= 100) ? 100 : (streak >= 30) ? 30
              : (streak >= 7)   ? 7   : (streak >= 3)  ? 3 : 0;
  if (ms > lastMilestone) {
    lastMilestone = ms;
    milestoneUntil = millis() + CELEBRATE_MS;
  }
  checkMedals();
  save();
}

void Pet::addBond(uint8_t amt) {
  if (bondToday >= 20) return;  // daily cap: the bond can't be farmed
  bond = clamp100(bond + amt);
  bondToday += amt;
}

void Pet::checkMedals() {
  if (isEgg()) return;
  uint32_t before = medals | trainerMedals;
  if (level() >= 10) medals |= MED_LV10;
  if (level() >= 25) medals |= MED_LV25;
  if (level() >= 50) medals |= MED_LV50;
  if (berryKnown) medals |= MED_BERRY;
  if (streak >= 7) medals |= MED_STREAK7;
  if (bond >= 100) medals |= MED_BOND;
  if (DEX_TBL[speciesId].evolvesTo == 0) medals |= MED_FINAL;
  if (weight <= WGT_FIT && level() >= 5 && careMistakes == 0) medals |= MED_FIT;
  bool anyShiny = shiny;
  for (uint8_t b : dexShinyReg) anyShiny |= b != 0;
  uint16_t caught = registeredCount();
  if (anyShiny) trainerMedals |= MED_SHINY;
  if (caught >= 10) trainerMedals |= MED_DEX10;
  if (caught >= 50) trainerMedals |= MED_DEX50;
  if (caught >= 100) trainerMedals |= MED_DEX100;
  if (caught >= 151) trainerMedals |= MED_DEX151;
  if (level() >= LEVEL_MAX) trainerMedals |= MED_LV100;
  if (level() >= LEVEL_MAX && !counted100) {  // each Pokemon counts once
    counted100 = true;
    lv100Count++;
    save();
  }
  if (lv100Count >= 3) trainerMedals |= MED_LV100_3;
  if (lv100Count >= 5) trainerMedals |= MED_LV100_5;
  if (lv100Count >= 10) trainerMedals |= MED_LV100_10;
  if (!(trainerMedals & MED_EVO_LINE) && evoLineBest() >= 3) trainerMedals |= MED_EVO_LINE;
  if (buddyPeak >= 1) trainerMedals |= MED_BUDDY;
  if (buddyPeak + 1 >= PARTY_SIZE) trainerMedals |= MED_PARTY;
  for (uint8_t z = 0; z < ZONE_COUNT; z++)
    if (zoneCaught(z) == zoneSize(z)) trainerMedals |= 1UL << (MED_FIRST_ZONE + z);
  uint32_t gained = (medals | trainerMedals) & ~before;
  if (gained) {
    for (uint32_t m = gained; m; m &= (m - 1)) totalMedals++;
    newMedal = gained;
    medalUntil = millis() + CELEBRATE_MS;
    if (!sleeping) sfxPlay(SFX_MEDAL);
    save();
  }
}

void Pet::buddiesOnScreen(uint8_t n) {
  if (n <= buddyPeak) return;
  buddyPeak = n;
  checkMedals();
}

void Pet::rename(const char *name) {
  strncpy(nick, name, sizeof(nick) - 1);
  nick[sizeof(nick) - 1] = 0;
  save();
}

static uint16_t calcStat(uint8_t base, uint8_t gene, uint16_t lvl, uint8_t tr) {
  return (uint16_t)base * gene / 100 + lvl + tr;
}

uint16_t Pet::atkStat() const {
  return isEgg() ? 0 : calcStat(DEX_TBL[speciesId].bAtk, geneAtk, level(), trAtk);
}
uint16_t Pet::defStat() const {
  return isEgg() ? 0 : calcStat(DEX_TBL[speciesId].bDef, geneDef, level(), trDef);
}
uint16_t Pet::speStat() const {
  return isEgg() ? 0 : calcStat(DEX_TBL[speciesId].bSpe, geneSpe, level(), trSpe);
}

uint16_t Pet::registeredCount() const {
  uint16_t n = 0;
  for (int i = 1; i <= 151; i++)
    if (isRegistered(i)) n++;
  return n;
}

// total abandonment for 1h: ready to run away. The user triggers it with the
// button (sad ending); caring for it for a single tick saves it (neglectTicks resets)
bool Pet::canRunawayNow() const {
  return !isEgg() && !sleeping && ceremony == CER_NONE && neglectTicks >= RUNAWAY_TICKS;
}

void Pet::startRunaway() {
  if (isEgg() || ceremony != CER_NONE) return;
  lastEnd = CER_RUNAWAY;
  ceremony = CER_RUNAWAY;
  ceremonyUntil = millis() + CEREMONY_MS;
  sfxPlay(SFX_BYE);
  save();
}

void Pet::rescue() {
  if (isEgg() || ceremony != CER_NONE) return;
  caress();
  feed();
  clean();
  neglectTicks = 0;
}

void Pet::hatch() {
  speciesId = eggTarget;
  shiny = eggShiny;
  metDay = gameDay;  // (0 without a clock yet: advanceDay() sets it)
  // individual's genes: 90-110% per stat (every raising is unique), or inside the band of the form it
  // was picked from, so its stars are that form's
  int lo = eggStars == 1 ? 90 : eggStars == 2 ? GENE_BAND_1 + 1 : eggStars == 3 ? GENE_BAND_2 + 1 : 90;
  int hi = eggStars == 1 ? GENE_BAND_1 : eggStars == 2 ? GENE_BAND_2 : 110;
  geneAtk = lo + random(hi - lo + 1);
  geneDef = lo + random(hi - lo + 1);
  geneSpe = lo + random(hi - lo + 1);
  eggStars = 0;
  trAtk = trDef = trSpe = 0;
  goodTicks = lowTicks = 0;
  battleWins = 0;
  eeveeNext = 0;
  movesSeen = 1;
  counted100 = false;
  evoAskAgain = 0;
  evoKept = 0;  // V2: a new one is asked about its own evolution
  berryKnown = false;
  bond = 0;          // bond and name belong to the individual
  bondToday = 0;
  // the medals stay (Fedor: "my care achievements got wiped for this new pokemon and I re-earned the berry achievement.
  // I think these should only happens once"): the care medals too are earned once and kept, as the trainer's are
  newMedal = 0;
  nick[0] = 0;
  registerSpecies(speciesId);  // raised = registered in the pokedex
  checkMedals();     // in case it is born already in final form (legendary)
  sfxPlay(SFX_HATCH);
  save();
}

// do the conditions for evolving hold yet? Each neglect delays
// evolution by 1 level, and it must also be well cared for at that moment
// (no stat below 40). It does NOT evolve on its own: the user triggers it by
// tapping the critter (evolve()), so they see the transformation.
bool Pet::canEvolveNow() const {
  if (isEgg() || sleeping || ceremony != CER_NONE) return false;
  const DexEntry &d = DEX_TBL[speciesId];
  if (d.evolvesTo == 0) return false;
  return level() >= (uint16_t)d.evolveLevel + careMistakes && lowestStat() >= 40;
}

// Eevee's branch prefers the evolution still missing from the Pokedex, then one that doesn't wait in it (as yours,
// the Lv 100 Club), and is chosen once: the warning names the one it would replace, and it's the one it becomes
int16_t Pet::evolveTarget() const {
  if (isEgg() || speciesId < 1 || speciesId > 151) return 0;
  const DexEntry &d = DEX_TBL[speciesId];
  if (!d.evolvesTo) return 0;
  if (speciesId != DEX_EEVEE) return d.evolvesTo;
  if (eeveeNext >= 134 && eeveeNext <= 136) return eeveeNext;
  int16_t opts[3];
  int n = 0;
  for (int16_t b = 134; b <= 136; b++)
    if (!isRegistered(b)) opts[n++] = b;
  if (!n)
    for (int16_t b = 134; b <= 136; b++)
      if (keptFind(b, shiny) < 0) opts[n++] = b;
  eeveeNext = n > 0 ? opts[random(n)] : (int16_t)(134 + random(3));
  return eeveeNext;
}

bool Pet::evolveReplaces() const {
  int16_t next = evolveTarget();
  return next && keptFind(next, shiny) >= 0;
}

void Pet::evolve() {
  if (!canEvolveNow()) return;
  int16_t next = evolveTarget();
  if (!next) return;
  // V2: the form it was waits in the Pokedex at the level it evolved at (Fedor: "the new evolution starts at the same
  // level"), with no moment of its own. Written with the one it replaces still in the list: a cut before the save
  // leaves it as it was, and after it, the load's rule (the one with you wins) takes the replaced one out
  keptPut(keptNow());
  keptWrite();
  // ...and the new form starts no higher than where it could first have evolved (its evolve level, and a level for each
  // care mistake, as canEvolveNow() has it): a form raised to 100 and only then evolved was a Lv 100 evolution for
  // nothing, and on again, the whole line (Fedor 2026-12-15: "if someone goes to 100 with base, then evolves, the
  // evolution has to start at the initial evolve level"). Evolved when it first could, it goes on from that level
  uint16_t first = (uint16_t)DEX_TBL[speciesId].evolveLevel + careMistakes;
  if (level() > first) ageMinutes = (uint32_t)(first - 1) * MINUTES_PER_LEVEL;
  int r = keptFind(next, shiny);
  if (r >= 0) {  // into a form that waited (Fedor: "a warning that it would overwrite"): it's this one now
    keptRemove(r);
    keptDirty = true;
  }
  prevSpeciesId = speciesId;
  speciesId = next;
  eeveeNext = 0;
  registerSpecies(speciesId);
  sfxPlay(SFX_EVOLVE);
  evolveUntil = millis() + EVOLVE_ANIM_MS;
  save();
}

void Pet::feed() {
  feedBerry(0);
}

// every meal adds weight; eating while already full adds more
void Pet::gainWeight(uint8_t base) {
  weight = clamp100(weight + base + (fullness >= WGT_FULL_AT ? WGT_OVERFULL : 0));
}

void Pet::feedBerry(uint8_t color) {
  if (ceremony != CER_NONE) return;
  if (isEgg() || sleeping) return;
  // a berry on a full bar makes a mess: a quarter of hygiene each (Fedor, 2026-11-19: "each berry after the full bar
  // should bring down the HYGENE by 1/4. That will curb how easy it is to overfeed")
  if (fullness >= 100) hygiene = hygiene > BERRY_OVERFULL_HYG ? hygiene - BERRY_OVERFULL_HYG : 0;
  gainWeight(WGT_BERRY);
  if (lovesBerry(color)) {
    fullness = clamp100(fullness + 35);
    joy = clamp100(joy + 10);
    heartUntil = millis() + HEART_MS;  // "it loves it!"
    berryKnown = true;                 // discovered: shown on the info card
    addBond(2);
  } else {
    fullness = clamp100(fullness + 25);
  }
  eatUntil = millis() + EAT_ANIM_MS;
  registerCare();
  save();
}

void Pet::feedCandy() {
  if (ceremony != CER_NONE) return;
  if (isEgg() || sleeping || !canHaveCandy()) return;
  if (today() != 0 && today() != candyDay) {
    candyDay = today();
    candyToday = 0;
  }
  candyToday++;
  gainWeight(WGT_CANDY);  // treats take their toll
  fullness = clamp100(fullness + 10);
  joy = clamp100(joy + 12);
  energy = 100;  // a sugar rush: worth it, being only 2 a day
  eatUntil = millis() + EAT_ANIM_MS;
  registerCare();
  save();
}

void Pet::exerciseReward(uint8_t score, bool costsFood) {
  uint8_t v = trSpe + score / 5;  // playing trains speed
  if (v > 100) v = 100;
  speGain = v > trSpe ? v - trSpe : 0;  // shown on the game's result (none once training is full)
  trSpe = v;
  joy = clamp100(joy + 5 + (score > 15 ? 30 : score * 2));
  energy = dropTo(energy, 10 + score / 2, 5);
  if (costsFood) fullness = dropTo(fullness, 5, 5);
  int burn = (int)weight - score * 2;  // exercise burns weight
  weight = burn > 0 ? burn : 0;
  if (score >= 5) heartUntil = millis() + HEART_MS;
  addBond(2);
  registerCare();
}

void Pet::playResult(uint8_t score) {
  speGain = 0;  // until exerciseReward() says otherwise
  if (ceremony != CER_NONE || isEgg()) return;
  if (score > gameHi) gameHi = score;  // new record
  if (score > boardHi[0]) boardHi[0] = score;  // ...and on the leaderboard
  exerciseReward(score, false);
  fullness = clamp100(fullness + 5);   // what falls are berries: catching also feeds
  save();
}

void Pet::runResult(uint16_t secs) {
  speGain = 0;  // until exerciseReward() says otherwise
  if (ceremony != CER_NONE || isEgg()) return;
  if (secs > runHi) runHi = secs;
  if (secs > boardHi[2]) boardHi[2] = secs;
  exerciseReward(secs / 4 > 255 ? 255 : secs / 4);
  save();
}

void Pet::surfResult(uint16_t secs) {
  speGain = 0;  // until exerciseReward() says otherwise
  if (ceremony != CER_NONE || isEgg()) return;
  if (secs > surfHi) surfHi = secs;
  if (secs > boardHi[4]) boardHi[4] = secs;
  exerciseReward(secs / 4 > 255 ? 255 : secs / 4);
  save();
}

// Reel Fishing: the record, and exercise as the other games give it (50 kg plays like a short game, 300 kg a long one)
void Pet::fishResult(uint16_t kg10) {
  speGain = 0;  // until exerciseReward() says otherwise
  if (ceremony != CER_NONE || isEgg()) return;
  if (kg10 > fishHi) fishHi = kg10;
  exerciseReward(kg10 / 200 > 255 ? 255 : kg10 / 200);
  save();
}

// Pinball: the record, and exercise as the other games give it (a point for every 400)
void Pet::pinResult(uint32_t score) {
  speGain = 0;  // until exerciseReward() says otherwise
  if (ceremony != CER_NONE || isEgg()) return;
  if (score > pinHi) pinHi = score;
  if (score > boardHi[6]) boardHi[6] = score;
  exerciseReward(score / 400 > 255 ? 255 : score / 400);
  save();
}

// BerryMatch: the record, and exercise as the other games give it (a point for every 200: a game scores about 4200
// with the moves it earns, as a game of Berry Drop does about 20)
void Pet::matchResult(uint32_t score) {
  speGain = 0;  // until exerciseReward() says otherwise
  if (ceremony != CER_NONE || isEgg()) return;
  if (score > matchHi) matchHi = score;
  if (score > boardMatch) boardMatch = score;
  exerciseReward(score / 200 > 255 ? 255 : score / 200);
  save();
}

// Pic Snap: the record, and exercise as the other games give it (a point for every 40: a good roll of ten photos
// scores 700 to 900, as many points as a good game of the others)
void Pet::snapResult(uint16_t score) {
  speGain = 0;  // until exerciseReward() says otherwise
  if (ceremony != CER_NONE || isEgg()) return;
  if (score > snapHi) snapHi = score;
  if (score > boardSnap) boardSnap = score;
  exerciseReward(score / 40 > 255 ? 255 : score / 40);
  save();
}

// Rush Defend: the record, the board's best with the Pokemon that made it, and exercise as the other games give it (a
// point for every 150: a good game, overrun at about two minutes, scores 2,500 to 3,500)
void Pet::rushResult(uint32_t score, int16_t dex, uint8_t wave) {
  speGain = 0;  // until exerciseReward() says otherwise
  if (ceremony != CER_NONE || isEgg()) return;
  if (score > rushHi) rushHi = score;
  if (score > boardRush) boardRush = score, boardRushDex = dex, boardRushWave = wave;
  exerciseReward(score / 150 > 255 ? 255 : score / 150);
  save();
}

// Reel Fishing's heaviest single fish, with what it was (saved by fishResult(), at the game's end)
bool Pet::setGamerTag(const char *tag) {
  char t[GAMER_TAG_LEN + 1];
  if (!gamerTagClean(tag, t) || gamerTagRude(t)) return false;
  strcpy(gamerTag, t);
  tagAsked = true;
  tagGiven = false;
  pendingSave = true;
  return true;
}

bool Pet::topScore() {
  if (trainerMedals & MED_HISCORE) return false;
  trainerMedals |= MED_HISCORE;  // celebrated as any medal (the trainer's: kept through a goodbye)
  totalMedals++;
  newMedal = MED_HISCORE;
  medalUntil = millis() + CELEBRATE_MS;
  if (!sleeping) sfxPlay(SFX_MEDAL);
  pendingSave = true;
  return true;
}

void Pet::askedForTag() {
  if (tagAsked) return;
  tagAsked = true;
  pendingSave = true;
}

bool Pet::boardKind(int16_t dex, uint16_t kg10, bool shiny) {
  if (dex < 1 || !kg10) return false;
  for (int i = 0; i < BOARD_FISH_KINDS; i++) {
    BoardFish &k = boardKinds[i];
    if (k.dex && k.dex != dex) continue;
    if (k.dex && kg10 <= k.kg10) return false;
    k = { dex, kg10, (uint8_t)(shiny ? 1 : 0), 0 };
    boardKindsUnsent |= 1UL << i;
    pendingSave = true;
    return true;
  }
  return false;  // (more kinds than places: none, while there are 23)
}

bool Pet::fishBiggest(uint16_t kg10, int16_t dex, bool shiny) {
  if (ceremony != CER_NONE || isEgg()) return false;
  if (kg10 > boardHi[5]) boardHi[5] = kg10, boardFishDex = dex, boardFishShiny = shiny;  // the leaderboard's
  boardKind(dex, kg10, shiny);  // ...and its kind's
  if (kg10 <= fishBig) return false;
  fishBig = kg10, fishBigDex = dex, fishBigShiny = shiny;
  return true;
}

void Pet::friendlyBattle(bool won) {
  if (ceremony != CER_NONE || isEgg()) return;
  joy = clamp100(joy + (won ? 15 : 8));
  heartUntil = millis() + HEART_MS;
  addBond(2);
  registerCare();
  save();
}

void Pet::dungeonResult(uint8_t floor) {
  speGain = 0;  // until exerciseReward() says otherwise
  if (ceremony != CER_NONE || isEgg()) return;
  if (floor > dungeonHi) dungeonHi = floor;
  if (floor > boardHi[3]) boardHi[3] = floor;
  exerciseReward(floor > 100 ? 200 : floor * 2);
  save();
}

// battle: winning trains more than losing, and losing never does permanent damage
// a win trains, cheers and bonds; a loss earns nothing, it only tires
void Pet::towerFightWon(bool petFought) {
  energy = energy > TOWER_FIGHT_ENERGY ? energy - TOWER_FIGHT_ENERGY : 0;
  if (petFought && !isEgg() && ceremony == CER_NONE) {
    uint16_t v = (uint16_t)trAtk + BTL_WIN_TRAIN;
    trAtk = v > 100 ? 100 : (uint8_t)v;
    if (battleWins < 65535) battleWins++;
    joy = clamp100(joy + 10);
    heartUntil = millis() + HEART_MS;
    addBond(2);
    registerCare();
  }
  pendingSave = true;
}

uint8_t Pet::towerFloorWon(uint8_t floor) {
  if (floor < 1 || floor > TOWER_LEGEND) return 0;
  uint8_t got = 0;
  if (floor > towerBest) {  // the first time: a new best
    towerBest = floor;
    towerCheer = 0;  // a new best: the cheering starts over
    got |= 1;
  }
  if (floor == TOWER_LEGEND) {  // the Legend beaten: a Master Ball, every time (tower.h)
    if (masterBalls < MASTER_MAX) masterBalls++, got |= 2;
    {
      if (!(trainerMedals & MED_TOWER)) {  // the tower beaten: its badge, celebrated as any medal
        trainerMedals |= MED_TOWER;
        totalMedals++;
        newMedal = MED_TOWER;
        medalUntil = millis() + CELEBRATE_MS;
      }
    }
  }
  save();
  return got;
}

void Pet::towerLost() {
  if (towerBest < TOWER_LEGEND && towerCheer < TOWER_CHEER_MAX) towerCheer++;
  battleResult(false);
  pendingSave = true;
}

uint8_t Pet::towerChalDone(uint8_t got) {
  uint8_t fresh = got & ~towerChal & TOWER_CH_ALL;
  if (fresh) {
    towerChal |= fresh;
    save();
  }
  return fresh;
}

uint8_t Pet::battleResult(bool won) {
  if (ceremony != CER_NONE || isEgg()) return 0;
  uint8_t antes = trAtk;
  if (won) {
    uint16_t v = (uint16_t)trAtk + BTL_WIN_TRAIN;
    trAtk = v > 100 ? 100 : (uint8_t)v;
  }
  uint8_t gain = trAtk - antes;
  if (won) {
    energy = dropTo(energy, BTL_ENERGY_COST, 5);
  } else {
    if (energy > BTL_LOSS_ENERGY) energy = BTL_LOSS_ENERGY;
    // a defeat is not neglect by itself; ignoring the exhausted pet afterwards, if
    if (mistakeCooldown < BTL_LOSS_GRACE_MIN) mistakeCooldown = BTL_LOSS_GRACE_MIN;
  }
  fullness = dropTo(fullness, 5, 5);
  int burn = (int)weight - 5;  // exercise burns weight
  weight = burn > 0 ? burn : 0;
  if (won) {
    if (battleWins < 65535) battleWins++;
    joy = clamp100(joy + 10);
    heartUntil = millis() + HEART_MS;
  } else {
    joy = dropTo(joy, 3, 5);
  }
  if (won) {
    addBond(2);
    registerCare();
  }
  save();
  return gain;
}

CatchResult Pet::catchWild(int16_t dex, bool shinyForm, uint8_t stars) {
  if (dex < 1 || dex > 151) return CR_KEPT;
  if (stars < 1 || stars > 3) stars = rollStars();
  CatchResult r = !hasForm(dex, shinyForm) ? CR_NEW : stars > starsOf(dex, shinyForm) ? CR_BETTER : CR_KEPT;
  if (r == CR_KEPT) return r;  // it goes free: nothing changes
  addForm(dex, shinyForm, stars);
  checkMedals();  // a zone may be complete now
  save();
  return r;
}

bool Pet::tradeAway(int16_t give, int16_t get, bool giveShiny, bool getShiny, uint8_t getStars, const uint8_t *getRec) {
  bool giveRaised = canTradeRaised(give, giveShiny);
  if ((!canTrade(give, giveShiny) && !giveRaised) || get < 1 || get > 151) return false;
  if (give == get && giveShiny == getShiny) return false;  // the same both ways: nothing changes hands
  KeptMon in;
  if (getRec && (!keptUnpack(getRec, in) || in.dex != get || in.shiny != getShiny || !canTakeRaised(get, getShiny)))
    return false;  // a raised one that doesn't make sense, or one of that form raised here already
  if (getRec && !keptGrow()) return false;  // (no room for the kept list: nothing changes hands)
  bool isNew = !hasForm(get, getShiny);
  if (giveRaised) {  // yours leaves the Lv 100 Club, its record with it
    keptRemove(keptFind(give, giveShiny));
    keptDirty = true;
  }
  removeForm(give, giveShiny);
  if (getRec) {  // theirs waits here at its level, everything it was with them
    keptPut(in);  // (its form into the Pokedex too, with its stars)
    keptDirty = true;
  } else {
    isNew = addForm(get, getShiny, getStars);
  }
  if (keptDirty) keptWrite();
  checkMedals();
  save();
  return isNew;
}
bool Pet::keptRecord(int16_t dex, bool shiny, uint8_t *rec) const {
  int i = keptFind(dex, shiny);
  if (i < 0) return false;
  keptPack(kept[i], rec);
  return true;
}

void Pet::quizResult(uint8_t correct, uint16_t points) {
  speGain = 0;  // until exerciseReward() says otherwise
  if (ceremony != CER_NONE || isEgg()) return;
  if (points > quizHi) quizHi = points;
  if (points > boardHi[1]) boardHi[1] = points;  // ...and on the leaderboard (its slot, unused before 2.3.2)
  joy = clamp100(joy + 3 + correct * 3);
  if (correct >= QUIZ_ROUNDS) heartUntil = millis() + HEART_MS;
  addBond(1);
  registerCare();
  save();
}

// a game with a buddy: fun for both, more for the winner, and the playmate medal
void Pet::showdownResult(uint8_t mine, uint8_t theirs) {
  if (ceremony != CER_NONE || isEgg()) return;
  joy = clamp100(joy + 12 + mine * 3 + (mine > theirs ? 10 : 0));
  if (mine > theirs) heartUntil = millis() + HEART_MS;
  addBond(3);
  registerCare();
  uint32_t before = trainerMedals;
  trainerMedals |= MED_PLAYMATE;
  if (trainerMedals != before) {
    totalMedals++;
    newMedal = MED_PLAYMATE;
    medalUntil = millis() + CELEBRATE_MS;
    if (!sleeping) sfxPlay(SFX_MEDAL);
  }
  save();
}

bool Pet::visitorDueNow() const {
  if (isEgg() || sleeping || ceremony != CER_NONE || !lastSeenEpoch) return false;
  return visitorDue(today(), (lastSeenEpoch / 3600) % 24, visitorDay);
}

void Pet::visitorArrived(int16_t dex) {
  visitorDay = today();
  candyGiftDay = today();  // it brings a candy: a third one today
  visitDex = dex;
  visitMin = VISIT_MINUTES;
  save();
}

bool Pet::visitorResumable() {
  if (visitMin && visitorDay != today()) visitMin = 0;  // yesterday's: gone
  return visitMin && visitDex >= 1 && visitDex <= DEX_COUNT && !isEgg() && !sleeping && ceremony == CER_NONE;
}

bool Pet::visitorMinute() {
  if (visitMin) visitMin--;
  save();
  return visitMin == 0;
}

void Pet::visitorLeft() {
  visitDex = 0;
  visitMin = 0;
  if (isEgg() || ceremony != CER_NONE) {
    save();
    return;
  }
  joy = clamp100(joy + 5);
  heartUntil = millis() + HEART_MS;
  addBond(1);
  save();
}

int16_t Pet::pickWildSpecies(uint8_t lvl) {
  // legendaries are the end of the game, as with eggs
  bool legend = registeredCount() >= WILD_LEGEND_DEX && lvl >= WILD_LEGEND_LVL && random(100) < WILD_LEGEND_PCT;
  bool preferNew = random(100) < WILD_NEW_PCT;
  bool repel = repelOn();
  for (int pass = 0; pass < 3; pass++) {
    int16_t cand[151];
    uint8_t w[151];
    int n = 0, total = 0;
    for (int16_t d = 1; d <= 151; d++) {
      uint8_t r = DEX_TBL[d].rarity;
      if (legend ? r != R_LEGENDARY : r == R_LEGENDARY) continue;
      if (btlMinLevel(d) > lvl) continue;
      if (pass < 2 && repelKeepsAway(d)) continue;  // V2: a Repel keeps weaker ones away
      if (pass == 0 && preferNew && isRegistered(d)) continue;
      if (pass == 0 && r == R_RARE && !repel && random(100) < WILD_RARE_SKIP) continue;  // rares, less often
      cand[n] = d;
      w[n] = repel && r == R_RARE ? REPEL_RARE_W : 1;  // (a Repel: rares, more often)
      total += w[n++];
    }
    if (n > 0) {
      int k = random(total);
      for (int i = 0; i < n; i++)
        if ((k -= w[i]) < 0) return cand[i];
    }
    legend = false;
  }
  return 16;  // unreachable: base forms are always candidates
}

int Pet::zoneCaught(uint8_t zone) const {
  int n = 0;
  for (int16_t d = 1; d <= 151; d++)
    if (zoneOf(d) == zone && isRegistered(d)) n++;
  return n;
}

int16_t Pet::pickZoneSpecies(uint8_t zone, uint8_t lvl) {
  int16_t legend = ZONE_LEGEND[zone];
  if (random(1000) < ZONE_LEGEND_PERMIL) return legend;  // any time, but seldom
  // now and then only the common ones you're missing (V2: most of the time, rares too but less often, as a
  // Wild Encounter looks for them); otherwise anyone strong enough to be here
  // V2: a Repel. In a zone not yet complete every one here comes, a rare one REPEL_RARE_W times as likely as each of
  // the rest; in a complete one, weaker ones stay away, the rest weighed the same way (and if that leaves nobody, the
  // last pass is the usual one)
  int first = random(100) < ZONE_V2_NEW_PCT ? 0 : 1;
  bool even = repelOn() && !zoneComplete(zone), strong = repelOn() && !even;
  if (even) first = 1;
  for (int pass = first; pass < (strong ? 3 : 2); pass++) {
    int16_t cand[151];
    uint8_t w[151];
    int n = 0, total = 0;
    for (int16_t d = 1; d <= 151; d++) {
      if (zoneOf(d) != zone || d == legend || btlMinLevel(d) > lvl) continue;
      if (pass == 0 && (isRegistered(d) || (zoneIsRare(d) && random(100) < ZONE_V2_RARE_SKIP))) continue;
      if (strong && pass < 2 && repelKeepsAway(d)) continue;
      cand[n] = d;
      w[n] = zoneWeight(d);
      if (repelOn()) w[n] = zoneIsRare(d) ? REPEL_RARE_W : 1;
      total += w[n++];
    }
    if (n > 0) {
      int r = random(total);
      for (int i = 0; i < n; i++)
        if ((r -= w[i]) < 0) return cand[i];
    }
  }
  return zoneMember(zone, 0);  // unreachable: every zone has first forms
}

void Pet::play() {
  if (ceremony != CER_NONE) return;
  if (isEgg() || sleeping) return;
  joy = clamp100(joy + 25);
  energy = clamp100(energy - 10);
  fullness = clamp100(fullness - 5);
  heartUntil = millis() + HEART_MS;
  addBond(2);
  registerCare();
  save();
}

void Pet::toggleLight() {
  if (ceremony != CER_NONE) return;
  if (isEgg()) return;
  sleeping = !sleeping;
  save();
}

void Pet::clean() {
  if (ceremony != CER_NONE) return;
  poops = 0;
  hygiene = 100;
  addBond(1);
  registerCare();
  save();
}

void Pet::caress() {
  if (ceremony != CER_NONE) return;
  if (isEgg() || sleeping) return;
  // petting is always appreciated, but happiness has to be earned: only the first ones count
  uint32_t now = millis();
  if (petJoyTaps == 0 || now - petJoyStart >= PET_JOY_WINDOW_MS) {
    petJoyStart = now;
    petJoyTaps = 0;
  }
  if (petJoyTaps < PET_JOY_TAPS) {
    petJoyTaps++;
    joy = clamp100(joy + 5);
  }
  heartUntil = millis() + HEART_MS;
  addBond(1);
  registerCare();
}

void Pet::eggTap() {
  if (!isEgg()) return;
  if (++eggTaps >= 3) hatch();
  else save();
}

PetMood Pet::mood() const {
  if (sleeping) return MOOD_SLEEPING;
  if (eating()) return MOOD_EATING;
  if (lowestStat() < 25) return MOOD_SAD;
  return MOOD_HAPPY;
}

void Pet::save() {
  ticksSinceSave = 0;
  pendingSave = false;
  if (noSave) return;
  saveTo(prefs);
}

// every key of the save, into the NVS (save()) or a TextPrefs (exportText()): one list, so the two never drift.
// (Not the kept list or its id, "kpid": they have their own writes; exportText() adds them)
template <class S>
void Pet::saveTo(S &p) {
  p.putUInt("sver", SAVE_VERSION);
  p.putUChar("full", fullness);
  p.putUChar("joy", joy);
  p.putUChar("ene", energy);
  p.putUChar("hyg", hygiene);
  p.putUChar("poop", poops);
  p.putUChar("wgt", weight);
  p.putUChar("gatk", geneAtk);
  p.putUChar("gdef", geneDef);
  p.putUChar("gspe", geneSpe);
  p.putUChar("tatk", trAtk);
  p.putUChar("tdef", trDef);
  p.putUChar("tspe", trSpe);
  p.putUShort("good", goodTicks);
  p.putUChar("lowt", lowTicks);
  p.putBool("bk", berryKnown);
  p.putBool("shy", shiny);
  p.putBool("eshy", eggShiny);
  p.putBool("stpk", starterPick);
  p.putBool("egpk", eggPick);
  p.putBytes("dexsh", dexShinyReg, sizeof(dexShinyReg));
  p.putBytes("dexsho", dexShinyOnly, sizeof(dexShinyOnly));
  p.putUInt("age", ageMinutes);
  p.putShort("dexn", speciesId);
  p.putShort("eggT2", eggTarget);
  p.putUChar("crack", eggTaps);
  p.putUChar("mist", careMistakes);
  p.putBool("sleep", sleeping);
  p.putUChar("lend", lastEnd);
  p.putBool("lvop", lvOpen);
  p.putBool("lvms", lvMsg);
  p.putBool("pkok", pickOk);
  p.putUChar("mbar", masterBar);
  p.putUChar("mbls", masterBalls);
  p.putUChar("ubar", ultraBar);
  p.putUChar("ubls", ultraBalls);
  p.putUChar("rpl", repelHeld);
  p.putUShort("rpls", repelPlaySec);
  p.putUInt("rplu", repelUntil);
  p.putUChar("twrb", towerBest);
  p.putBool("twrh", towerHowSeen);
  p.putUChar("twrc", towerCheer);
  p.putUChar("twrx", towerChal);
  p.putShort("twrp0", towerPick[0]);
  p.putShort("twrp1", towerPick[1]);
  p.putUChar("twrps", (towerPickShiny[0] ? 1 : 0) | (towerPickShiny[1] ? 2 : 0));
  p.putBytes("hofd", hofDex, sizeof(hofDex));
  p.putUChar("hofs", hofShiny);
  p.putUChar("hofl", hofLevel);
  p.putUInt("hofe", hofEpoch);
  p.putUInt("met", metDay);
  p.putShort("evok", evoKept);
  if (lastSeenEpoch) p.putUInt("seen", lastSeenEpoch);
  p.putUInt("life", lifeMin);
  p.putUInt("gday", gameDay);
  p.putUInt("dlife", dayLife);
  p.putUInt("rutc", refUtc);
  p.putUInt("rlife", refLife);
  p.putBytes("dexreg", dexReg, sizeof(dexReg));
  p.putBytes("dexstr", dexStars, sizeof(dexStars));
  p.putUChar("estar", eggStars);
  p.putUShort("strk", streak);
  p.putUShort("bstrk", bestStreak);
  p.putUInt("cday", lastCareDay);
  p.putUChar("bond", bond);
  p.putUShort("medal", medals);
  p.putUShort("tmedal", totalMedals);
  p.putUShort("trmedal", (uint16_t)trainerMedals);  // the first 16, as older firmware reads them
  p.putUInt("trmed32", trainerMedals);
  p.putUShort("mstone", lastMilestone);
  p.putUShort("ghi", gameHi);
  p.putUShort("rhi", runHi);
  p.putUShort("qzhi", quizHi);
  p.putUShort("sfhi", surfHi);
  p.putUShort("fshi", fishHi);
  p.putUShort("fsbg", fishBig);
  p.putShort("fsbd", fishBigDex);
  p.putBool("fsbs", fishBigShiny);
  p.putUInt("pnhi", pinHi);
  p.putUInt("bmhi", matchHi);
  p.putUShort("pshi", snapHi);
  p.putString("gtag", gamerTag);
  p.putBytes("lbhi", boardHi, sizeof(boardHi));
  p.putUInt("lbbm", boardMatch);
  p.putUShort("lbps", boardSnap);
  p.putUInt("rdhi", rushHi);
  p.putUInt("lbrd", boardRush);
  p.putShort("lbrx", boardRushDex);
  p.putUChar("lbrw", boardRushWave);
  p.putShort("lbfd", boardFishDex);
  p.putBool("lbfs", boardFishShiny);
  p.putBytes("lbkd", boardKinds, sizeof(boardKinds));
  p.putBool("gtk2", tagAsked);  // (not "gtak", asked after a game until 2.2.20: see pet.h)
  p.putBool("gtgv", tagGiven);
  p.putUChar("dhi", dungeonHi);
  p.putUChar("cdyn", candyToday);
  p.putUInt("cdyd", candyDay);
  p.putUInt("cdyg", candyGiftDay);
  p.putUShort("bwin", battleWins);
  p.putUChar("bmov", movesSeen);
  p.putUChar("l100n", lv100Count);
  p.putBool("l100c", counted100);
  p.putUInt("vday", visitorDay);
  p.putShort("vdex", visitDex);
  p.putUChar("vmin", visitMin);
  p.putString("nick", nick);
}

void Pet::load() {
  loadFrom(prefs);
  // V2: the ones that wait (the Lv 100 Club). A save from before has no id: it gets one now (and nothing waits)
  keptId = prefs.getUInt("kpid", 0);
  if (!keptId) {
    while (!keptId) keptId = (uint32_t)random(0x7FFFFFFF);
    if (!noSave) prefs.putUInt("kpid", keptId);
  }
  keptLoad();
}

// ...and back, from the NVS (load()) or a TextPrefs (importText())
template <class S>
void Pet::loadFrom(S &p) {
  fullness = p.getUChar("full", 80);
  joy = p.getUChar("joy", 80);
  energy = p.getUChar("ene", 80);
  hygiene = p.getUChar("hyg", 100);
  poops = p.getUChar("poop", 0);
  weight = p.getUChar("wgt", 0);
  geneAtk = p.getUChar("gatk", 0);
  geneDef = p.getUChar("gdef", 0);
  geneSpe = p.getUChar("gspe", 0);
  if (geneAtk == 0) {  // pet predating genes: rolled once now
    geneAtk = 90 + random(21);
    geneDef = 90 + random(21);
    geneSpe = 90 + random(21);
  }
  trAtk = p.getUChar("tatk", 0);
  trDef = p.getUChar("tdef", 0);
  trSpe = p.getUChar("tspe", 0);
  goodTicks = p.getUShort("good", 0);
  lowTicks = p.getUChar("lowt", 0);
  berryKnown = p.getBool("bk", false);
  shiny = p.getBool("shy", false);
  eggShiny = p.getBool("eshy", false);
  starterPick = p.getBool("stpk", false);
  eggPick = p.getBool("egpk", false);
  p.getBytes("dexsh", dexShinyReg, sizeof(dexShinyReg));
  if (p.isKey("dexsho")) p.getBytes("dexsho", dexShinyOnly, sizeof(dexShinyOnly));  // older saves: both forms
  ageMinutes = p.getUInt("age", 0);
  if (p.isKey("dexn")) {
    speciesId = p.getShort("dexn", -1);
    eggTarget = p.getShort("eggT2", 4);
  } else {
    // migration from the version with flash indices (0-8)
    static const uint8_t OLD2DEX[9] = { 4, 5, 6, 1, 2, 3, 7, 8, 9 };
    int8_t old = p.getChar("spec", -1);
    speciesId = (old >= 0 && old < 9) ? OLD2DEX[old] : -1;
    int8_t oldT = p.getChar("eggT", 0);
    eggTarget = (oldT >= 0 && oldT < 9) ? OLD2DEX[oldT] : 4;
  }
  eggTaps = p.getUChar("crack", 0);
  careMistakes = p.getUChar("mist", 0);
  sleeping = p.getBool("sleep", false);
  lastEnd = p.getUChar("lend", CER_NONE);
  // older saves: a goodbye said or put off ("fquiet", from before the Lv 100 Club, when there was one)
  pickOk = p.getBool("pkok", false) || lastEnd == CER_FAREWELL || p.getBool("fquiet", false);
  lvOpen = p.getBool("lvop", false);
  lvMsg = lvOpen && p.getBool("lvms", false);
  masterBar = p.getUChar("mbar", 0);
  masterBalls = p.getUChar("mbls", 0);
  if (masterBar >= MASTER_FIGHTS) masterBar = 0;
  ultraBar = p.getUChar("ubar", 0);
  ultraBalls = p.getUChar("ubls", 0);
  if (ultraBar >= ULTRA_FIGHTS) ultraBar = 0;
  repelHeld = p.getUChar("rpl", 0);
  repelPlaySec = p.getUShort("rpls", 0);
  repelUntil = p.getUInt("rplu", 0);
  // (a save from when a Repel took 20 minutes can hold up to 19:59: what's past the 10 a Repel takes now earns one, the
  // rest carries on, as repelPlay() would. More than any firmware saved is nonsense, and starts again)
  if (repelPlaySec >= 1200) repelPlaySec = 0;
  for (; repelPlaySec >= REPEL_PLAY_S; repelPlaySec -= REPEL_PLAY_S) {
    if (repelHeld < REPEL_MAX) repelHeld++;
    pendingSave = true;
  }
  towerBest = p.getUChar("twrb", 0);
  if (towerBest > TOWER_LEGEND) towerBest = TOWER_LEGEND;
  towerHowSeen = p.getBool("twrh", false);
  towerCheer = p.getUChar("twrc", 0);
  if (towerCheer > TOWER_CHEER_MAX) towerCheer = TOWER_CHEER_MAX;
  towerChal = p.getUChar("twrx", 0) & TOWER_CH_ALL;
  towerPick[0] = p.getShort("twrp0", 0);
  towerPick[1] = p.getShort("twrp1", 0);
  uint8_t tps = p.getUChar("twrps", 0);
  towerPickShiny[0] = tps & 1;
  towerPickShiny[1] = tps & 2;
  if (p.isKey("hofd")) p.getBytes("hofd", hofDex, sizeof(hofDex));
  hofShiny = p.getUChar("hofs", 0);
  hofLevel = p.getUChar("hofl", 0);
  hofEpoch = p.getUInt("hofe", 0);
  metDay = p.getUInt("met", 0);
  evoKept = p.getShort("evok", 0);
  p.getBytes("dexreg", dexReg, sizeof(dexReg));
  bool hadStars = p.isKey("dexstr");
  if (hadStars) p.getBytes("dexstr", dexStars, sizeof(dexStars));
  eggStars = p.getUChar("estar", 0);
  streak = p.getUShort("strk", 0);
  bestStreak = p.getUShort("bstrk", 0);
  lastCareDay = p.getUInt("cday", 0);
  bond = p.getUChar("bond", 0);
  medals = p.getUShort("medal", 0);
  totalMedals = p.getUShort("tmedal", 0);
  trainerMedals = p.isKey("trmed32") ? p.getUInt("trmed32", 0) : p.getUShort("trmedal", 0);
  lastMilestone = p.getUShort("mstone", 0);
  gameHi = p.getUShort("ghi", 0);
  runHi = p.getUShort("rhi", 0);
  quizHi = p.getUShort("qzhi", 0);
  surfHi = p.getUShort("sfhi", 0);
  fishHi = p.getUShort("fshi", 0);
  fishBig = p.getUShort("fsbg", 0);
  fishBigDex = p.getShort("fsbd", 0);
  fishBigShiny = p.getBool("fsbs", false);
  pinHi = p.getUInt("pnhi", 0);
  matchHi = p.getUInt("bmhi", 0);
  snapHi = p.getUShort("pshi", 0);
  {
    char t[16] = "";
    p.getString("gtag", t, sizeof(t));
    if (!gamerTagClean(t, gamerTag)) gamerTag[0] = 0;
  }
  tagAsked = p.getBool("gtk2", false);
  tagGiven = gamerTag[0] && p.getBool("gtgv", false);
  if (p.getBytes("lbhi", boardHi, sizeof(boardHi)) != sizeof(boardHi))
    memset(boardHi, 0, sizeof(boardHi));  // (a save from before 2.2.10 has none: the board starts from zero)
  boardMatch = p.getUInt("lbbm", 0);
  boardSnap = p.getUShort("lbps", 0);
  rushHi = p.getUInt("rdhi", 0);
  boardRush = p.getUInt("lbrd", 0);
  boardRushDex = p.getShort("lbrx", 0);
  boardRushWave = p.getUChar("lbrw", 0);
  boardFishDex = p.getShort("lbfd", 0);
  boardFishShiny = p.getBool("lbfs", false);
  if (p.getBytes("lbkd", boardKinds, sizeof(boardKinds)) != sizeof(boardKinds)) {
    memset(boardKinds, 0, sizeof(boardKinds));  // (a save from before 2.2.11: its biggest fish since the board started over)
    if (boardHi[5]) boardKind(boardFishDex, (uint16_t)boardHi[5], boardFishShiny);
  }
  boardKindsUnsent = 0;
  dungeonHi = p.getUChar("dhi", 0);
  candyToday = p.getUChar("cdyn", 0);
  candyDay = p.getUInt("cdyd", 0);
  candyGiftDay = p.getUInt("cdyg", 0);
  battleWins = p.getUShort("bwin", 0);
  movesSeen = p.getUChar("bmov", 1);
  lv100Count = p.getUChar("l100n", 0);
  counted100 = p.getBool("l100c", false);
  // from before the count: the Level 100 medal means one got there. If it isn't this one, count it
  if (!p.isKey("l100n") && (trainerMedals & MED_LV100) && level() < LEVEL_MAX) lv100Count = 1;
  // V2: care medals earned once and kept (2.1.0). A save from before lost them to each new Pokemon (Fedor: "I already
  // got that badge before, I dont need to get it again"); the ones the trainer's records still prove come back
  // quietly, so they aren't won a second time
  if (bestStreak >= 7) medals |= MED_STREAK7;
  if ((trainerMedals & MED_LV100) || lv100Count) medals |= MED_LV10 | MED_LV25 | MED_LV50;
  lifeMin = p.getUInt("life", 0);
  gameDay = p.getUInt("gday", 0);  // older saves: 0, and the first clock sets today without a wait
  if (!metDay && gameDay && !isEgg() && !starterPick && !eggPick) {  // V2: a save from before: the day it came, by its age
    uint32_t back = ageMinutes / 1440;
    metDay = back < gameDay ? gameDay - back : 1;
  }
  dayLife = p.getUInt("dlife", 0);
  refUtc = p.getUInt("rutc", 0);
  refLife = p.getUInt("rlife", 0);
  visitorDay = p.getUInt("vday", 0);
  visitDex = p.getShort("vdex", 0);
  visitMin = p.getUChar("vmin", 0);
  p.getString("nick", nick, sizeof(nick));
  // seed: the current pet counts as raised (old saves)
  if (speciesId >= 1) registerSpecies(speciesId);
  // from before the stars: every form you have is rated once, the current Pokemon's by its genes (just
  // above). Only added: nothing else changes, and later loads keep these
  if (!hadStars) {
    for (int16_t d = 1; d <= 151; d++)
      for (int f = 0; f < 2; f++)
        if (hasForm(d, f) && !starsOf(d, f)) setStars(d, f, rollStars());
    pendingSave = true;
  }
}

// ===================================================================== V2: the Lv 100 Club (docs/CHAMPIONS.md)
// Every Pokemon you raise is kept, one per form, with everything that made it yours (Fedor: "every pokemon is kept
// whatever its level"; "No pokemon should fully disappear"). The list is written whenever one joins it or comes back
// (SWAP, RAISE, SEND, an evolution), before the save that changes who's with you; a load that finds the one with you in
// it too takes that one out (the one with you wins), so a cut between the two loses nobody.

uint16_t KeptMon::level() const {
  uint32_t lv = 1 + ageMinutes / MINUTES_PER_LEVEL;
  return lv > LEVEL_MAX ? LEVEL_MAX : (uint16_t)lv;
}
uint8_t KeptMon::stars() const { return Pet::starsFromGenes(geneAtk, geneDef, geneSpe); }

static void kPut16(uint8_t *o, uint16_t v) { o[0] = (uint8_t)v; o[1] = (uint8_t)(v >> 8); }
static void kPut32(uint8_t *o, uint32_t v) { for (int i = 0; i < 4; i++) o[i] = (uint8_t)(v >> (8 * i)); }
static uint16_t kGet16(const uint8_t *i) { return (uint16_t)(i[0] | (i[1] << 8)); }
static uint32_t kGet32(const uint8_t *i) { return (uint32_t)i[0] | ((uint32_t)i[1] << 8) | ((uint32_t)i[2] << 16) | ((uint32_t)i[3] << 24); }

// A kept one in KEPT_REC bytes, little endian: dex (2), flags (1: shiny, berry found, counted at 100, form kept), its
// genes and training (6), bond, weight, care mistakes, moves seen (4), 0, battle wins (2), good-care minutes (2), age in
// minutes (4), the day it came (4), its nick (11 and a 0), 0 0
void keptPack(const KeptMon &k, uint8_t *o) {
  memset(o, 0, KEPT_REC);
  kPut16(o, (uint16_t)k.dex);
  o[2] = (k.shiny ? 1 : 0) | (k.berryKnown ? 2 : 0) | (k.counted100 ? 4 : 0) | (k.formKept ? 8 : 0);
  o[3] = k.geneAtk;
  o[4] = k.geneDef;
  o[5] = k.geneSpe;
  o[6] = k.trAtk;
  o[7] = k.trDef;
  o[8] = k.trSpe;
  o[9] = k.bond;
  o[10] = k.weight;
  o[11] = k.careMistakes;
  o[12] = k.movesSeen;
  kPut16(o + 14, k.battleWins);
  kPut16(o + 16, k.goodTicks);
  kPut32(o + 18, k.ageMinutes);
  kPut32(o + 22, k.metDay);
  memcpy(o + 26, k.nick, 11);
}
bool keptUnpack(const uint8_t *in, KeptMon &k) {
  k = KeptMon();
  k.dex = (int16_t)kGet16(in);
  if (k.dex < 1 || k.dex > 151) return false;
  k.shiny = in[2] & 1;
  k.berryKnown = in[2] & 2;
  k.counted100 = in[2] & 4;
  k.formKept = in[2] & 8;
  auto gene = [](uint8_t g) -> uint8_t { return g < 90 ? 90 : g > 110 ? 110 : g; };
  auto pct = [](uint8_t v) -> uint8_t { return v > 100 ? 100 : v; };
  k.geneAtk = gene(in[3]);
  k.geneDef = gene(in[4]);
  k.geneSpe = gene(in[5]);
  k.trAtk = pct(in[6]);
  k.trDef = pct(in[7]);
  k.trSpe = pct(in[8]);
  k.bond = pct(in[9]);
  k.weight = pct(in[10]);
  k.careMistakes = in[11];
  k.movesSeen = in[12] ? in[12] : 1;
  k.battleWins = kGet16(in + 14);
  k.goodTicks = kGet16(in + 16);
  k.ageMinutes = kGet32(in + 18);
  k.metDay = kGet32(in + 22);
  memcpy(k.nick, in + 26, 11);
  k.nick[11] = 0;
  return true;
}
uint32_t keptCrc(const uint8_t *d, size_t n) {  // CRC-32 (zlib's)
  uint32_t c = 0xFFFFFFFFu;
  while (n--) {
    c ^= *d++;
    for (int b = 0; b < 8; b++) c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1u)));
  }
  return ~c;
}

// A slot's head (KEPT_HEAD bytes): "KPT1", version 1 (2), KEPT_REC (2), the count (2), 0 (2), its running number (4),
// the save's id (4), the records' CRC (4). The records follow it
#define KEPT_MAGIC 0x3154504Bu
struct KeptHead { bool ok; int n; uint32_t seq, crc; };
static KeptHead keptHeadRead(const uint8_t *h, uint32_t saveId) {
  KeptHead k = { false, 0, 0, 0 };
  if (kGet32(h) != KEPT_MAGIC || kGet16(h + 4) != 1 || kGet16(h + 6) != KEPT_REC || kGet32(h + 16) != saveId) return k;
  k.n = kGet16(h + 8);
  k.seq = kGet32(h + 12);
  k.crc = kGet32(h + 20);
  k.ok = k.n <= KEPT_MAX;
  return k;
}
int keptFlashLoad(KeptFlash &f, uint32_t base, uint32_t saveId, uint8_t *recs, int &slot, uint32_t &seq) {
  slot = -1;
  seq = 0;
  KeptHead h[2];
  for (int s = 0; s < 2; s++) {
    uint8_t b[KEPT_HEAD];
    h[s] = f.read(base + s * KEPT_SLOT, b, KEPT_HEAD) ? keptHeadRead(b, saveId) : KeptHead{ false, 0, 0, 0 };
  }
  int first = h[1].ok && (!h[0].ok || h[1].seq > h[0].seq) ? 1 : 0;
  for (int i = 0; i < 2; i++) {  // the newer first; if its records don't check out (a cut write), the other
    int s = i ? 1 - first : first;
    if (!h[s].ok) continue;
    if (h[s].n && !f.read(base + s * KEPT_SLOT + KEPT_HEAD, recs, (size_t)h[s].n * KEPT_REC)) continue;
    if (keptCrc(recs, (size_t)h[s].n * KEPT_REC) != h[s].crc) continue;
    slot = s;
    seq = h[s].seq;
    return h[s].n;
  }
  return 0;
}
bool keptFlashSave(KeptFlash &f, uint32_t base, uint32_t saveId, const uint8_t *recs, int count, int &slot, uint32_t &seq) {
  int s = slot == 0 ? 1 : 0;
  uint32_t off = base + s * KEPT_SLOT, len = KEPT_HEAD + (uint32_t)count * KEPT_REC;
  if (count < 0 || count > KEPT_MAX || !f.erase(off, (len + 4095) & ~4095u)) return false;
  if (count && !f.write(off + KEPT_HEAD, recs, (size_t)count * KEPT_REC)) return false;
  uint8_t h[KEPT_HEAD] = { 0 };
  kPut32(h, KEPT_MAGIC);
  kPut16(h + 4, 1);
  kPut16(h + 6, KEPT_REC);
  kPut16(h + 8, (uint16_t)count);
  kPut32(h + 12, seq + 1);
  kPut32(h + 16, saveId);
  kPut32(h + 20, keptCrc(recs, (size_t)count * KEPT_REC));
  if (!f.write(off, h, KEPT_HEAD)) return false;  // (the head last: until it's there, the other slot stands)
  slot = s;
  seq++;
  return true;
}

// its buffers: in PSRAM on a board (12 KB of internal RAM is what Wi-Fi and the relay's TLS need)
static uint8_t *keptAlloc(size_t n) {
#if defined(ARDUINO_ARCH_ESP32) && !defined(BOARD_HOST)
  return (uint8_t *)ps_malloc(n);
#else
  return (uint8_t *)malloc(n);
#endif
}

// ----- where the list lives: a board's flash (the end of the sprites' partition), a computer's save -----
#if defined(ARDUINO_ARCH_ESP32) && !defined(BOARD_HOST)
#include <esp_partition.h>
// The sprites' partition ("ffat", 9.9 MB) holds the sprites from its start (2.5 MB; tools/pack_flash.py leaves its last
// KEPT_AREA out, and an update writes only the sprites' own length: ota_update.cpp); the list's two slots are its end.
// The save's NVS (20 KB in all, 200 entries or so free) can't hold 302 of them (12 KB, twice over while one is written).
// Read and written a piece at a time through internal RAM: the flash can't be written from PSRAM while it's busy
#define KEPT_AREA (2 * KEPT_SLOT)
struct KeptPartFlash : KeptFlash {
  const esp_partition_t *p = nullptr;
  bool read(uint32_t off, void *buf, size_t n) override {
    uint8_t b[256];
    for (size_t i = 0; i < n; i += sizeof(b)) {
      size_t k = n - i < sizeof(b) ? n - i : sizeof(b);
      if (esp_partition_read(p, off + i, b, k) != ESP_OK) return false;
      memcpy((uint8_t *)buf + i, b, k);
    }
    return true;
  }
  bool erase(uint32_t off, size_t n) override { return esp_partition_erase_range(p, off, n) == ESP_OK; }
  bool write(uint32_t off, const void *buf, size_t n) override {
    uint8_t b[256];
    for (size_t i = 0; i < n; i += sizeof(b)) {
      size_t k = n - i < sizeof(b) ? n - i : sizeof(b);
      memcpy(b, (const uint8_t *)buf + i, k);
      if (esp_partition_write(p, off + i, b, k) != ESP_OK) return false;
    }
    return true;
  }
};
static bool keptPart(KeptPartFlash &f, uint32_t &base) {
  f.p = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_FAT, "ffat");
  if (!f.p || f.p->size < KEPT_AREA) return false;
  base = f.p->size - KEPT_AREA;
  return true;
}
bool Pet::keptStoreRead(uint8_t *recs, int &n) {
  KeptPartFlash f;
  uint32_t base;
  n = 0;
  if (!keptPart(f, base)) return false;
  n = keptFlashLoad(f, base, keptId, recs, keptSlot, keptSeq);
  return true;
}
bool Pet::keptStoreWrite(const uint8_t *recs, int n) {
  KeptPartFlash f;
  uint32_t base;
  return keptPart(f, base) && keptFlashSave(f, base, keptId, recs, n, keptSlot, keptSeq);
}
void Pet::keptStoreClear() {  // both heads gone: nothing to load
  KeptPartFlash f;
  uint32_t base;
  if (!keptPart(f, base)) return;
  f.erase(base, 4096);
  f.erase(base + KEPT_SLOT, 4096);
  keptSlot = -1;
  keptSeq = 0;
}
#else
// A computer, the web and the tests: the same bytes, head and all, as one more entry of the save ("kept")
bool Pet::keptStoreRead(uint8_t *recs, int &n) {
  n = 0;
  if (!prefs.isKey("kept")) return true;
  const size_t cap = KEPT_HEAD + (size_t)KEPT_MAX * KEPT_REC;
  uint8_t *img = keptAlloc(cap);
  if (!img) return false;
  size_t len = prefs.getBytes("kept", img, cap);
  KeptHead h = len >= KEPT_HEAD ? keptHeadRead(img, keptId) : KeptHead{ false, 0, 0, 0 };
  if (h.ok && len >= KEPT_HEAD + (size_t)h.n * KEPT_REC && keptCrc(img + KEPT_HEAD, (size_t)h.n * KEPT_REC) == h.crc) {
    memcpy(recs, img + KEPT_HEAD, (size_t)h.n * KEPT_REC);
    n = h.n;
    keptSeq = h.seq;
  }
  free(img);
  return true;
}
bool Pet::keptStoreWrite(const uint8_t *recs, int n) {
  size_t len = KEPT_HEAD + (size_t)n * KEPT_REC;
  uint8_t *img = keptAlloc(len);
  if (!img) return false;
  memset(img, 0, KEPT_HEAD);
  kPut32(img, KEPT_MAGIC);
  kPut16(img + 4, 1);
  kPut16(img + 6, KEPT_REC);
  kPut16(img + 8, (uint16_t)n);
  kPut32(img + 12, ++keptSeq);
  kPut32(img + 16, keptId);
  kPut32(img + 20, keptCrc(recs, (size_t)n * KEPT_REC));
  if (n) memcpy(img + KEPT_HEAD, recs, (size_t)n * KEPT_REC);
  bool ok = prefs.putBytes("kept", img, len) == len;
  free(img);
  return ok;
}
void Pet::keptStoreClear() {}  // (prefs.clear() took it)
#endif

bool Pet::keptGrow() {
  if (kept) return true;
#if defined(ARDUINO_ARCH_ESP32) && !defined(BOARD_HOST)
  kept = (KeptMon *)ps_malloc(KEPT_MAX * sizeof(KeptMon));
#else
  kept = (KeptMon *)malloc(KEPT_MAX * sizeof(KeptMon));
#endif
  if (!kept) return false;
  for (int i = 0; i < KEPT_MAX; i++) new (&kept[i]) KeptMon();
  return true;
}
Pet::~Pet() { free(kept); }

int Pet::keptFind(int16_t dex, bool sh) const {
  int key = dex * 2 + (sh ? 1 : 0), lo = 0, hi = (int)keptN - 1;
  while (lo <= hi) {
    int m = (lo + hi) / 2, k = kept[m].dex * 2 + (kept[m].shiny ? 1 : 0);
    if (k == key) return m;
    if (k < key) lo = m + 1;
    else hi = m - 1;
  }
  return -1;
}
void Pet::keptPut(const KeptMon &k) {
  if (k.dex < 1 || k.dex > 151 || !keptGrow()) return;
  int i = keptFind(k.dex, k.shiny);
  if (i < 0) {
    if (keptN >= KEPT_MAX) return;  // (one per form: 302 can't be passed)
    int key = k.dex * 2 + (k.shiny ? 1 : 0);
    i = keptN;
    while (i > 0 && kept[i - 1].dex * 2 + (kept[i - 1].shiny ? 1 : 0) > key) {
      kept[i] = kept[i - 1];
      i--;
    }
    keptN++;
  }
  kept[i] = k;
  addForm(k.dex, k.shiny, k.stars());  // (a raised one is in the Pokedex)
}
void Pet::keptRemove(int i) {
  if (i < 0 || i >= keptN) return;
  for (; i + 1 < keptN; i++) kept[i] = kept[i + 1];
  keptN--;
}
KeptMon Pet::keptNow() const {
  KeptMon k;
  k.dex = speciesId;
  k.shiny = shiny;
  k.berryKnown = berryKnown;
  k.counted100 = counted100;
  k.formKept = evoKept == speciesId;
  k.geneAtk = geneAtk;
  k.geneDef = geneDef;
  k.geneSpe = geneSpe;
  k.trAtk = trAtk;
  k.trDef = trDef;
  k.trSpe = trSpe;
  k.bond = bond;
  k.weight = weight;
  k.careMistakes = careMistakes;
  k.movesSeen = movesSeen;
  k.battleWins = battleWins;
  k.goodTicks = goodTicks;
  k.ageMinutes = ageMinutes;
  k.metDay = metDay;
  strncpy(k.nick, nick, sizeof(k.nick) - 1);
  k.nick[sizeof(k.nick) - 1] = 0;
  return k;
}
// it comes back as it was, happy to be back (joy full). Food, energy, hygiene and the mess on the floor stay as they
// are: they're yours, not the Pokemon's, so a swap can't refill them (Fedor: "the energy, the hunger, and the hygiene
// ... should stay regardless of whichever Pokemon you switch to"; "Keep joy refilling")
void Pet::keptRestore(const KeptMon &k) {
  ceremony = CER_NONE;
  starterPick = eggPick = false;
  speciesId = k.dex;
  prevSpeciesId = -1;
  shiny = k.shiny;
  berryKnown = k.berryKnown;
  counted100 = k.counted100;
  evoKept = k.formKept ? k.dex : 0;
  evoAskAgain = 0;
  eeveeNext = 0;
  geneAtk = k.geneAtk;
  geneDef = k.geneDef;
  geneSpe = k.geneSpe;
  trAtk = k.trAtk;
  trDef = k.trDef;
  trSpe = k.trSpe;
  bond = k.bond;
  weight = k.weight;
  careMistakes = k.careMistakes;
  movesSeen = k.movesSeen;
  battleWins = k.battleWins;
  goodTicks = k.goodTicks;
  lowTicks = 0;
  ageMinutes = k.ageMinutes;
  metDay = k.metDay;
  strncpy(nick, k.nick, sizeof(nick) - 1);
  nick[sizeof(nick) - 1] = 0;
  joy = 100;
  sleeping = false;
  neglectTicks = 0;
  mistakeCooldown = 0;
  eggTaps = 0;
  newMedal = 0;
  checkOpen();
  checkMedals();
}

void Pet::keptLoad() {
  keptN = 0;
  keptDirty = false;
  keptSlot = -1;
  keptSeq = 0;
  if (!keptGrow()) return;
  uint8_t *recs = keptAlloc((size_t)KEPT_MAX * KEPT_REC);
  if (!recs) return;
  int n = 0;
  keptStoreRead(recs, n);
  for (int i = 0; i < n; i++) {
    KeptMon k;
    if (keptUnpack(recs + i * KEPT_REC, k)) keptPut(k);  // (in order, one per form, whatever the bytes say)
  }
  free(recs);
  int dup = withYou(speciesId, shiny) ? keptFind(speciesId, shiny) : -1;
  if (dup >= 0) {  // a cut between the list and the save: the one with you wins (it's the newer)
    keptRemove(dup);
    keptDirty = true;
  }
}
void Pet::keptWrite() {
  keptDirty = false;
  if (noSave) return;
  uint8_t *recs = keptAlloc((size_t)(keptN ? keptN : 1) * KEPT_REC);
  if (!recs) {
    keptDirty = true;
    return;
  }
  for (int i = 0; i < keptN; i++) keptPack(kept[i], recs + i * KEPT_REC);
  if (!keptStoreWrite(recs, keptN)) {
    keptDirty = true;
    Serial.println("kept: could not write the list");
  }
  free(recs);
}

uint8_t Pet::evoLineBest() const {
  uint8_t best = 0;
  for (int16_t a = 1; a <= 151 && best < 3; a++) {
    int16_t b = DEX_TBL[a].evolvesTo, c = b >= 1 && b <= 151 ? DEX_TBL[b].evolvesTo : 0;
    if (c < 1 || c > 151) continue;  // (a first form with two forms after it: Eevee's line is two long)
    uint8_t n = 0;
    for (int16_t d : { a, b, c }) n += formLevel(d, false) >= LEVEL_MAX || formLevel(d, true) >= LEVEL_MAX;
    if (n > best) best = n;
  }
  return best;
}
uint16_t Pet::formLevel(int16_t dex, bool sh) const {
  if (withYou(dex, sh)) return level();
  int i = keptFind(dex, sh);
  return i >= 0 ? kept[i].level() : 0;
}
uint16_t Pet::tradeableCount() const {
  uint16_t n = 0;
  for (int16_t d = 1; d <= 151; d++)
    for (int f = 0; f < 2; f++) n += canTrade(d, f);
  return n;
}

void Pet::checkOpen() {
  if (lvOpen || isEgg() || starterPick || eggPick || ceremony != CER_NONE || ageMinutes < LV_OPEN_MIN) return;
  lvOpen = true;  // for good, whoever is with you from now on
  lvMsg = true;   // the message waits for the home (the sketch: after any celebration)
  pickOk = true;  // and a new one comes from the Pokedex, not the four starters
  pendingSave = true;
}

bool Pet::swapTo(int16_t dex, bool sh) {
  int i = keptFind(dex, sh);
  if (!canSwapTo(dex, sh) || withYou(dex, sh) || i < 0) return false;
  KeptMon back = kept[i];
  keptPut(keptNow());  // the one with you waits, at its level...
  keptWrite();         // (written with the one coming back still in it: see keptLoad())
  keptRemove(keptFind(dex, sh));
  keptDirty = true;
  keptRestore(back);   // ...and this one is back, happy, with the other bars as they were
  sfxPlay(SFX_HATCH);
  save();
  return true;
}

bool Pet::raiseNew(int16_t dex, bool sh) {
  if (!canRaise(dex, sh)) return false;
  keptPut(keptNow());
  keptWrite();
  ceremony = CER_NONE;
  eggTarget = dex;
  eggShiny = sh;
  eggStars = starsOf(dex, sh);  // that form's stars' band, as a pick's
  starterPick = eggPick = false;
  weight = 0;
  joy = 80;  // (a new one's joy; food, energy, hygiene and the floor stay as they are, as a swap's)
  ageMinutes = 0;
  careMistakes = mistakeCooldown = neglectTicks = 0;
  sleeping = false;
  hatch();  // (it saves)
  return true;
}

bool Pet::sendToDex() {
  if (!canSend()) return false;
  keptPut(keptNow());
  keptWrite();
  newEgg(true);  // the pick, with the kept ones first, food, energy and hygiene as they are (it saves)
  return true;
}

uint16_t Pet::clubCount() const {
  uint16_t n = withYou(speciesId, shiny) && level() >= LEVEL_MAX ? 1 : 0;
  for (int i = 0; i < keptN; i++) n += kept[i].level() >= LEVEL_MAX;
  return n;
}
int16_t Pet::clubAt(int idx, bool &sh) const {
  for (int16_t d = 1; d <= 151; d++)
    for (int f = 0; f < 2; f++)
      if (formLevel(d, f) >= LEVEL_MAX && idx-- == 0) {
        sh = f;
        return d;
      }
  return 0;
}

// the pick's list: the kept ones, then the starters (no Pokedex pick yet) or the first forms caught
static bool pickStarter(int16_t d) { return d == 1 || d == 4 || d == 7 || d == 25; }
uint16_t Pet::pickCount() const {
  uint16_t n = keptN;
  for (int16_t d = 1; d <= 151; d++)
    for (int f = 0; f < 2; f++) {
      if (keptFind(d, f) >= 0 || withYou(d, f)) continue;
      if (pickOk ? eggChoice(d, f) : pickStarter(d) && (!f || hasForm(d, true))) n++;
    }
  return n;
}
int16_t Pet::pickAt(int idx, bool &sh) const {
  if (idx < keptN) {
    sh = kept[idx].shiny;
    return kept[idx].dex;
  }
  idx -= keptN;
  for (int16_t d = 1; d <= 151; d++)
    for (int f = 0; f < 2; f++) {
      if (keptFind(d, f) >= 0 || withYou(d, f)) continue;
      if ((pickOk ? eggChoice(d, f) : pickStarter(d) && (!f || hasForm(d, true))) && idx-- == 0) {
        sh = f;
        return d;
      }
    }
  return 0;
}
bool Pet::choosePick(int16_t dex, bool sh) {
  if (!eggPick && !starterPick) return false;
  int i = keptFind(dex, sh);
  if (i >= 0) {  // one that waits: it comes back at its level, never a second of its form
    KeptMon back = kept[i];
    keptRestore(back);  // (the save first: a cut after it leaves it in the list too, and the load takes it out)
    save();
    keptRemove(keptFind(dex, sh));
    keptDirty = true;
    sfxPlay(SFX_HATCH);
    return true;
  }
  if (pickOk) return hatchPicked(dex, sh);
  if (!pickStarter(dex)) return false;
  starterPick = eggPick = false;
  eggTarget = dex;
  eggShiny = sh && hasForm(dex, true);
  eggStars = hasForm(dex, eggShiny) ? starsOf(dex, eggShiny) : 0;
  hatch();
  return true;
}

// ----- the save's storage name (savename.h): V2's own, and a save from before the rename carried over -----
static const char *gSaveNs = SAVE_NS_NEW;
const char *saveNs() { return gSaveNs; }

#if defined(ARDUINO_ARCH_ESP32) && !defined(BOARD_HOST)
#include <nvs.h>
#include <esp_ota_ops.h>
#include <vector>
#define SAVE_MOVED_NS "pkgsave"  // where it says the save has been carried over (starting over doesn't clear it)
#define STOCK_NS "eeprom"         // the stock Knomi firmware's settings (Arduino's EEPROM): Catch 151 never reads them

// Leftovers that only take room (Fedor, 2026-12-02: "Old save + stock data"). The NVS is 20 KB: on a Knomi that had
// the stock firmware, then V1, then V2, they held 108 of its ~500 entries, and with the save and the Wi-Fi it was
// full (the Wi-Fi's calibration couldn't be stored, and a save that grew would have failed next). They go once the
// save has been carried over and this firmware is confirmed: before that, a first V2 that didn't start would roll
// back to V1, which needs its save under the old name. Each is cleared only while it has anything in it, so no start
// writes the flash for nothing.
static void nvsClearIfAny(const char *ns, const char *what) {
  nvs_handle_t h;
  if (nvs_open(ns, NVS_READONLY, &h) != ESP_OK) return;  // (never made: nothing to do)
  size_t n = 0;
  bool any = nvs_get_used_entry_count(h, &n) == ESP_OK && n > 0;
  nvs_close(h);
  if (!any || nvs_open(ns, NVS_READWRITE, &h) != ESP_OK) return;
  bool ok = nvs_erase_all(h) == ESP_OK && nvs_commit(h) == ESP_OK;
  nvs_close(h);
  Serial.printf("save: %s %s (%u entries)\n", what, ok ? "deleted" : "couldn't be deleted", (unsigned)n);
}
static void saveTidy() {
  esp_ota_img_states_t st;
  const esp_partition_t *run = esp_ota_get_running_partition();
  if (run && esp_ota_get_state_partition(run, &st) == ESP_OK && st == ESP_OTA_IMG_PENDING_VERIFY) return;  // (not yet)
  nvsClearIfAny(SAVE_NS_OLD, "the copy from before the rename");
  nvsClearIfAny(STOCK_NS, "the stock firmware's settings");
}
static void nvsReport() {
  nvs_stats_t s;
  if (nvs_get_stats(NULL, &s) == ESP_OK)
    Serial.printf("nvs: %u of %u entries used, %u available\n", (unsigned)s.used_entries, (unsigned)s.total_entries,
                  (unsigned)s.available_entries);
}
static bool saveCopyEntry(nvs_handle_t from, nvs_handle_t to, const char *k, nvs_type_t t) {
  switch (t) {
    case NVS_TYPE_U8: { uint8_t v; return nvs_get_u8(from, k, &v) == ESP_OK && nvs_set_u8(to, k, v) == ESP_OK; }
    case NVS_TYPE_I8: { int8_t v; return nvs_get_i8(from, k, &v) == ESP_OK && nvs_set_i8(to, k, v) == ESP_OK; }
    case NVS_TYPE_U16: { uint16_t v; return nvs_get_u16(from, k, &v) == ESP_OK && nvs_set_u16(to, k, v) == ESP_OK; }
    case NVS_TYPE_I16: { int16_t v; return nvs_get_i16(from, k, &v) == ESP_OK && nvs_set_i16(to, k, v) == ESP_OK; }
    case NVS_TYPE_U32: { uint32_t v; return nvs_get_u32(from, k, &v) == ESP_OK && nvs_set_u32(to, k, v) == ESP_OK; }
    case NVS_TYPE_I32: { int32_t v; return nvs_get_i32(from, k, &v) == ESP_OK && nvs_set_i32(to, k, v) == ESP_OK; }
    case NVS_TYPE_U64: { uint64_t v; return nvs_get_u64(from, k, &v) == ESP_OK && nvs_set_u64(to, k, v) == ESP_OK; }
    case NVS_TYPE_I64: { int64_t v; return nvs_get_i64(from, k, &v) == ESP_OK && nvs_set_i64(to, k, v) == ESP_OK; }
    case NVS_TYPE_STR: {
      size_t n = 0;
      if (nvs_get_str(from, k, nullptr, &n) != ESP_OK) return false;
      std::vector<char> b(n ? n : 1);
      return nvs_get_str(from, k, b.data(), &n) == ESP_OK && nvs_set_str(to, k, b.data()) == ESP_OK;
    }
    case NVS_TYPE_BLOB: {
      size_t n = 0;
      if (nvs_get_blob(from, k, nullptr, &n) != ESP_OK) return false;
      std::vector<uint8_t> b(n ? n : 1);
      return nvs_get_blob(from, k, b.data(), &n) == ESP_OK && nvs_set_blob(to, k, b.data(), n) == ESP_OK;
    }
    default: return true;  // (nothing else is ever written)
  }
}
// A board: every entry of the old namespace is copied into the new one, once (the old stays as it was, so 1.51
// still finds its save if this first V2 doesn't start and it rolls back). If it can't all be copied (the NVS too
// full), this run keeps the old one, and the next start tries again. Once carried over and this firmware is
// confirmed, the old copy and the stock firmware's settings go (saveTidy()).
void saveMigrate() {
  nvs_handle_t mark, from, to;
  if (nvs_open(SAVE_MOVED_NS, NVS_READWRITE, &mark) != ESP_OK) return;
  uint8_t moved = 0;
  if (nvs_get_u8(mark, "moved", &moved) == ESP_OK && moved) {
    nvs_close(mark);
    saveTidy();
    nvsReport();
    return;
  }
  size_t n = 0;
  bool any = nvs_open(SAVE_NS_OLD, NVS_READONLY, &from) == ESP_OK;
  if (any && (nvs_get_used_entry_count(from, &n) != ESP_OK || n == 0)) {
    nvs_close(from);
    any = false;
  }
  if (!any) {  // nothing to carry over: a new game
    nvs_set_u8(mark, "moved", 1);
    nvs_commit(mark);
    nvs_close(mark);
    return;
  }
  struct Entry { char key[NVS_KEY_NAME_MAX_SIZE]; nvs_type_t type; };
  std::vector<Entry> list;  // its keys first: the NVS isn't changed while it's being walked through
  nvs_iterator_t it = nullptr;
  for (esp_err_t e = nvs_entry_find(NVS_DEFAULT_PART_NAME, SAVE_NS_OLD, NVS_TYPE_ANY, &it); e == ESP_OK; e = nvs_entry_next(&it)) {
    nvs_entry_info_t info;
    if (nvs_entry_info(it, &info) != ESP_OK) continue;
    Entry en;
    strlcpy(en.key, info.key, sizeof(en.key));
    en.type = info.type;
    list.push_back(en);
  }
  nvs_release_iterator(it);
  // (available_entries, not free_entries: that one counts the page the NVS keeps empty for itself)
  nvs_stats_t st;
  bool ok = !list.empty() && nvs_get_stats(NULL, &st) == ESP_OK && st.available_entries > n + 8 &&
            nvs_open(SAVE_NS_NEW, NVS_READWRITE, &to) == ESP_OK;
  int copied = 0;
  if (ok) {
    for (const Entry &en : list) {
      if (!saveCopyEntry(from, to, en.key, en.type)) {
        ok = false;
        break;
      }
      copied++;
    }
    ok = ok && nvs_commit(to) == ESP_OK;
    if (!ok) {  // half a copy: gone again, so it doesn't hold the room the old save needs to go on being saved
      nvs_erase_all(to);
      nvs_commit(to);
    }
    nvs_close(to);
  }
  nvs_close(from);
  if (ok) {
    nvs_set_u8(mark, "moved", 1);
    nvs_commit(mark);
  } else {
    gSaveNs = SAVE_NS_OLD;
  }
  nvs_close(mark);
  Serial.printf("save: %s %d of %u entries to \"%s\"\n", ok ? "carried" : "could not carry", copied, (unsigned)list.size(), SAVE_NS_NEW);
}
#elif defined(BOARD_HOST)
void hostPrefsCarryOver(const char *from, const char *to);  // (host_prefs.cpp)
// A computer and the web: while the save folder has no file under the new name, the old file is read as the new
// one, and the next save writes it under the new name; the old file stays as it was.
void saveMigrate() { hostPrefsCarryOver(SAVE_NS_OLD, SAVE_NS_NEW); }
#else
void saveMigrate() {}  // (the logic tests: nothing to carry over)
#endif

void saveForgetOld() {
  if (!strcmp(gSaveNs, SAVE_NS_OLD)) return;  // (the one in use: cleared already)
  Preferences p;
  p.begin(SAVE_NS_OLD, false);
  p.clear();
  p.end();
}

// The save's namespace also holds this device's own settings (i18n.cpp's language, audio.cpp's sound and music and
// their volumes): a game loaded here, or gone to another device, leaves them as they were
void Pet::clearKeepingDevice() {
  bool hl = prefs.isKey("lang"), hs = prefs.isKey("snd"), hm = prefs.isKey("mus"), hsv = prefs.isKey("sndv"), hmv = prefs.isKey("musv");
  uint8_t lang = prefs.getUChar("lang", 0), sv = prefs.getUChar("sndv", 3), mv = prefs.getUChar("musv", 3);
  bool snd = prefs.getBool("snd", true), mus = prefs.getBool("mus", true);
  prefs.clear();
  if (hl) prefs.putUChar("lang", lang);
  if (hs) prefs.putBool("snd", snd);
  if (hm) prefs.putBool("mus", mus);
  if (hsv) prefs.putUChar("sndv", sv);
  if (hmv) prefs.putUChar("musv", mv);
}

// ===================================================================== the save as text (save codes: src/cloud.h)
// Every key save() writes, plus the kept list and its game's id ("kpid"): the Pokedex's raised ones go with the game.
// The list is the one in memory (a change not yet written goes too), never the one with you, in the bytes a computer's
// save file holds: a head naming this game, then the records. "" if there's no memory for it (nothing is sent then)
std::string Pet::exportText() {
  TextPrefs t;
  saveTo(t);
  t.putUInt("kpid", keptId);
  uint8_t *img = keptAlloc(KEPT_HEAD + (size_t)(keptN ? keptN : 1) * KEPT_REC);
  if (!img) return std::string();
  int n = 0;
  for (int i = 0; i < keptN; i++)
    if (!withYou(kept[i].dex, kept[i].shiny)) keptPack(kept[i], img + KEPT_HEAD + (size_t)n++ * KEPT_REC);
  memset(img, 0, KEPT_HEAD);
  kPut32(img, KEPT_MAGIC);
  kPut16(img + 4, 1);
  kPut16(img + 6, KEPT_REC);
  kPut16(img + 8, (uint16_t)n);
  kPut32(img + 12, 1);
  kPut32(img + 16, keptId);
  kPut32(img + 20, keptCrc(img + KEPT_HEAD, (size_t)n * KEPT_REC));
  t.putBytes("kept", img, KEPT_HEAD + (size_t)n * KEPT_REC);
  free(img);
  return t.text();
}

// A text save in place of this one, checked whole before anything is written: the keys every save has, its version,
// and the kept list (its head naming the save's id, its CRC, every record). On a board the list goes first, into the
// flash slot the old game's list isn't in: a cut before the save is written leaves the old game whole (its save names
// its own list). On a computer both are lines of one file, written at once. Then memory holds the new game too, so a
// save before the restart writes nothing of the old one
Pet::ImportResult Pet::importText(const char *s, size_t len) {
  TextPrefs t;
  if (!t.parse(s, len) || !t.isKey("sver") || !t.isKey("dexreg") || !t.isKey("life") || !t.isKey("dexn")) return IMPORT_BAD;
  uint32_t ver = t.getUInt("sver", 0);
  if (ver > SAVE_VERSION) return IMPORT_NEWER;
  uint32_t id = t.getUInt("kpid", 0);
  if (ver >= 2 && (!id || !t.isKey("kept"))) return IMPORT_BAD;  // (version 1, before the list went along: none)
  const size_t cap = KEPT_HEAD + (size_t)KEPT_MAX * KEPT_REC;
  uint8_t *img = keptAlloc(cap);
  if (!img) return IMPORT_FAILED;
  int n = 0;
  if (t.isKey("kept")) {
    size_t got = t.getBytes("kept", img, cap);
    KeptHead h = got >= KEPT_HEAD ? keptHeadRead(img, id) : KeptHead{ false, 0, 0, 0 };
    bool ok = h.ok && got == KEPT_HEAD + (size_t)h.n * KEPT_REC && keptCrc(img + KEPT_HEAD, (size_t)h.n * KEPT_REC) == h.crc;
    for (int i = 0; ok && i < h.n; i++) {
      KeptMon k;
      ok = keptUnpack(img + KEPT_HEAD + (size_t)i * KEPT_REC, k);
    }
    if (!ok) {
      free(img);
      return IMPORT_BAD;
    }
    n = h.n;
  }
  while (!id) id = (uint32_t)random(0x7FFFFFFF);
  const uint8_t *recs = img + KEPT_HEAD;
#if defined(ARDUINO_ARCH_ESP32) && !defined(BOARD_HOST)
  uint32_t oldId = keptId;
  keptId = id;
  if (!keptStoreWrite(recs, n)) {
    keptId = oldId;
    free(img);
    return IMPORT_FAILED;
  }
  clearKeepingDevice();
#else
  keptId = id;
  clearKeepingDevice();
  keptStoreWrite(recs, n);
#endif
  loadFrom(t);  // its values, through load()'s own checks and the fixes it makes to older saves
  prefs.putBool("init", true);
  prefs.putUInt("kpid", keptId);
  saveTo(prefs);
  // when it was last seen, as its own device saw it (load() doesn't read it: begin() and syncClock() do)
  if (t.isKey("seen")) prefs.putUInt("seen", t.getUInt("seen", 0));
  lastSeenEpoch = t.getUInt("seen", 0);
  // ...and its list in memory, as a load would have it
  keptN = 0;
  keptDirty = false;
  if (keptGrow())
    for (int i = 0; i < n; i++) {
      KeptMon k;
      if (keptUnpack(recs + (size_t)i * KEPT_REC, k)) keptPut(k);
    }
  int dup = withYou(speciesId, shiny) ? keptFind(speciesId, shiny) : -1;
  if (dup >= 0) keptRemove(dup);
  free(img);
  ticksSinceSave = 0;
  pendingSave = false;
  return IMPORT_OK;
}
