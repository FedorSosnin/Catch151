#pragma once
#include <Arduino.h>
#include <Preferences.h>
#include <string>
#include "savename.h"  // the save's storage name
#include "gamertag.h"  // the gamer tag's length and checks

// 1 tick = 1 game minute. Lower this value to test faster
// (e.g. 5000UL = stats drop 12x faster).
#define PET_TICK_MS 60000UL
// Game minutes per level. With 60, CHARMANDER evolves at ~16 h
// of play with perfect care. Lower to 1 to see evolutions instantly.
#define MINUTES_PER_LEVEL 60
#define GOOD_CARE_MIN 360  // 6 h of good care (sleep included) = +1 defense training
#define CARE_GRACE_MIN 15  // a need may stay under 40 this long (awake) before the streak is lost
#define VISIT_MINUTES 60     // the daily visitor stays this long (awake minutes, kept over sleep and restarts)
#define BTL_WIN_TRAIN 3      // ATK per battle won (Fedor: 3, from 6: "Reaching max is too easy")
#define BTL_ENERGY_COST 12
#define BTL_LOSS_ENERGY 5    // losing leaves it exhausted: it must sleep to fight again
#define BTL_LOSS_GRACE_MIN 10  // minutes to put it to bed before it counts as neglect
#define BTL_MIN_ENERGY 15    // below this it won't fight
#define EAT_ANIM_MS 2500UL
#define HEART_MS 1500UL
#define PARTY_ENERGY_SKIP_MIN 4   // Party Boost: energy skips one minute in this many (25% less drain)
#define PARTY_ENERGY_SAVE_PCT (100 / PARTY_ENERGY_SKIP_MIN)
#define PET_JOY_TAPS 3                 // pets per hour that raise happiness
#define PET_JOY_WINDOW_MS 3600000UL
#define CANDY_PER_DAY 2
// weight: every meal adds some, eating while already full adds more; it burns slowly and with exercise
#define WGT_BERRY 4
#define WGT_CANDY 12
#define WGT_OVERFULL 6           // extra if it was already this full or more when it ate:
#define WGT_FULL_AT 80
#define BERRY_OVERFULL_HYG 25    // a berry when the food bar is already full: a quarter of hygiene off (feedBerry())
#define WGT_BURN_MIN 6           // awake: -1 every 6 minutes (asleep: every 12)
#define WGT_FIT 20               // the Fit medal: this or less
#define EVOLVE_ANIM_MS 5200UL              // evolution animation (longer = more epic)
#define CEREMONY_MS 10000UL                // duration of the runaway on screen
#define CELEBRATE_MS 5000UL                // a new medal or streak milestone on screen
// V2, the Lv 100 Club (docs/CHAMPIONS.md): every Pokemon you raise is kept, one per form (regular and shiny are two),
// at its level, and waits in the Pokedex while another is with you. The Pokedex's SWAP and RAISE open once, for good,
// when the one with you is 3 days old (Fedor: "I think 72 hours. 3 Days"), with a message; until then holding it
// sends it to the Pokedex and you pick another
#define LV_OPEN_MIN (72UL * 60)            // 3 days of its age: Lv 73
#define KEPT_MAX 302                       // one per form: every species, regular and shiny
#define KEPT_REC 40                        // a kept one's bytes in the save (pet.cpp keptPack())
#define KEPT_HEAD 24                       // ...after a head of these (pet.cpp keptImage())
#define MASTER_FIGHTS 100  // V2: fights won for a Master Ball (Fedor: REALLY rare)
#define ULTRA_FIGHTS 25    // ...and for an Ultra Ball (Fedor)
#define ULTRA_MAX 99
#define MASTER_MAX 99     // the most you can hold
#define REPEL_PLAY_S 600  // V2: seconds of minigames played for a Repel (Fedor: 10 minutes; it was 20, and 10 at first)
#define REPEL_MIN 3       // how long one lasts, in the game's minutes (Fedor: 3; 10 was long)
#define REPEL_MAX 99
#define REPEL_RARE_W 2    // while one runs, a rare one is this many times as likely as each other one (Fedor 2026-12-15:
                          // "repel should increase the odds of rarer pokemon to appear. Not just their level")
#define SHINY_AFTER_GOODBYE 4              // 1 in 4 after a goodbye or release
// A Wild Encounter (pickWildSpecies): a legend comes up on WILD_LEGEND_PCT in 100 once you have WILD_LEGEND_DEX
// and the wild ones are level WILD_LEGEND_LVL or more; WILD_NEW_PCT in 100 look only among the ones you're
// missing, and otherwise each rare one sits out WILD_RARE_SKIP in 100
#define WILD_LEGEND_PCT 3
#define WILD_LEGEND_DEX 25
#define WILD_LEGEND_LVL 40
#define WILD_NEW_PCT 70
#define WILD_RARE_SKIP 60
#define RUNAWAY_TICKS 60                   // runs away after 1 h with EVERYTHING at zero
// Time (docs/HOW_IT_WORKS.md, "Time"): the game counts its own minutes, and only a clock the player
// can't set (network time, a monotonic clock) adds time away. A new day needs this many of them.
#define DAY_MIN_LIVED 720                  // 12 h lived since the last day began
#define AWAY_CAP_MIN (14UL * 24 * 60)      // the most time away applied at once: 2 weeks
#define CLOCK_SANE_UTC 1767225600UL        // 2026-01-01: an earlier UTC time can't be the network's
// The save's version ("sver"), up by one whenever a key changes meaning: a copy refuses a save code's game or an
// import from a newer one (it would drop the keys it doesn't know), and asks to be updated first. 2: the text carries
// the kept list ("kept") and its game's id ("kpid"); 1 didn't (the cloud-saves test copies only)
#define SAVE_VERSION 2

// milliseconds left until `deadline` (0 if already passed, or if deadline==0:
// "timer inactive"). All game timers (dialogs,
// animations) are stored as an absolute instant "deadline = millis() +
// duration" and were compared with millis() < deadline / millis() > deadline;
// that breaks when millis() wraps around at ~49.7 days of uptime. The
// unsigned subtraction, reinterpreted as signed, is safe against that
// wrap as long as the real interval is far below ~24.8 days (here the
// longest timer is ~12 s), without changing how the deadline is stored.
static inline uint32_t timeLeft(uint32_t deadline) {
  if (!deadline) return 0;
  int32_t left = (int32_t)(deadline - millis());
  return left > 0 ? (uint32_t)left : 0;
}

// end-of-cycle ceremonies
enum : uint8_t { CER_NONE = 0, CER_FAREWELL, CER_RUNAWAY, CER_RELEASE };

enum PetMood : uint8_t { MOOD_HAPPY, MOOD_SAD, MOOD_EATING, MOOD_SLEEPING };

// individual's medals (bitmask)
enum : uint32_t {
  MED_LV10 = 1 << 0, MED_LV25 = 1 << 1, MED_LV50 = 1 << 2,
  MED_BERRY = 1 << 3, MED_STREAK7 = 1 << 4, MED_BOND = 1 << 5,
  MED_FINAL = 1 << 6, MED_FIT = 1 << 7,
  // the trainer's: kept across every pet raised (trainerMedals)
  MED_SHINY = 1 << 8, MED_DEX10 = 1 << 9, MED_DEX50 = 1 << 10, MED_DEX100 = 1 << 11,
  MED_DEX151 = 1 << 12, MED_LV100 = 1 << 13,
  MED_BUDDY = 1 << 14, MED_PARTY = 1 << 15,  // a buddy on screen; a party of 5 Pokemon on screen
  MED_PLAYMATE = 1UL << 16,                  // played a game with a buddy (Who's That? Showdown)
  // a zone completed: every Pokemon in it caught, the legendary too (in zone order)
  MED_ZONE_FOREST = 1UL << 17, MED_ZONE_BEACH = 1UL << 18, MED_ZONE_CAVE = 1UL << 19,
  MED_ZONE_MANSION = 1UL << 20, MED_ZONE_FIELD = 1UL << 21,
  // the end game: 3, 5 and 10 Pokemon raised to level 100 (lv100Count)
  MED_LV100_3 = 1UL << 22, MED_LV100_5 = 1UL << 23, MED_LV100_10 = 1UL << 24,
  // V2: Knomi Tower beaten, its Legend won (tower_v2.h); its badge goes in the case with the zones' badges
  MED_TOWER = 1UL << 25,
  // V2: a game's best score on the leaderboard, the first of its ten (the relay says so: Fedor, "a badge/achievement
  // for holding a global high score. Make it a golden game cart trophy"); on the shelf with the cups
  MED_HISCORE = 1UL << 26,
  // V2: a whole evolution line raised to level 100, its first form, its middle one and its last (Fedor, 2026-12-03:
  // "a Pokemon with 3 evolutions: base, middle, and top, to 100, all 3 of them"); on the shelf with the cups
  MED_EVO_LINE = 1UL << 27,
};
#define MED_PET_COUNT 8  // medals 0..7 belong to the individual, the rest to the trainer (V2: all kept, earned once)
#define MED_FIRST_ZONE 17  // MED_ZONE_FOREST's bit: the zone medals have their own card page
#define MED_FIRST_LV100 22  // MED_LV100_3's bit: the level 100 medals too
#define MED_COUNT 28  // (V2: with Knomi Tower's, the high score's golden cartridge and the evolution line's steps)
#define LEVEL_MAX 100  // past it a Pokemon would be too strong to battle: it stays at 100
// Every form in the Pokedex has 1-3 stars: its genes, kept simple. A raised one's are the band of its
// genes' average (90-96, 97-103, 104-110); a catch rolls them: 1 star 50%, 2 stars 35%, 3 stars 15%
#define STAR_PCT_2 35
#define STAR_PCT_3 15
#define GENE_BAND_1 96   // the top gene of 1 star
#define GENE_BAND_2 103  // ...and of 2
enum CatchResult : uint8_t { CR_KEPT, CR_NEW, CR_BETTER };  // yours stays (as good or better), a new form, a better one
#define PARTY_SIZE 5  // MED_PARTY: yours and 4 buddies at once

// A Pokemon you raised that waits in the Pokedex (the Lv 100 Club): everything that made it yours, the fields hatch()
// starts over for a new one (Fedor: "everything that made it yours"). While it waits it rests: it doesn't age, its
// needs don't drop, it can't run away. It comes back happy, to the other bars as they are (they're the trainer's)
struct KeptMon {
  int16_t dex = 0;
  bool shiny = false, berryKnown = false, counted100 = false;
  bool formKept = false;  // "keep form" was chosen for it (its EVOLVE button doesn't come by itself)
  uint8_t geneAtk = 100, geneDef = 100, geneSpe = 100, trAtk = 0, trDef = 0, trSpe = 0;
  uint8_t bond = 0, weight = 0, careMistakes = 0, movesSeen = 1;
  uint16_t battleWins = 0, goodTicks = 0;
  uint32_t ageMinutes = 0, metDay = 0;
  char nick[12] = "";
  uint16_t level() const;
  uint8_t stars() const;  // its own, from its genes
};
// a kept list in the save's bytes (pet.cpp): what the boards' flash and the computers' save hold alike
void keptPack(const KeptMon &k, uint8_t *out);
bool keptUnpack(const uint8_t *in, KeptMon &k);
uint32_t keptCrc(const uint8_t *d, size_t n);
// The boards keep the list in two slots at the end of the sprites' partition, each written whole, its head (with a
// count, a running number, the save's id and a CRC) last: a cut write leaves the other slot. KeptFlash is the flash
// under them (the partition, or a test's memory)
#define KEPT_SLOT 0x4000  // 16 KB a slot: 24 + 302 x 40 = 12,104 bytes at most
struct KeptFlash {
  virtual bool read(uint32_t off, void *buf, size_t n) = 0;
  virtual bool erase(uint32_t off, size_t n) = 0;  // (whole 4 KB sectors)
  virtual bool write(uint32_t off, const void *buf, size_t n) = 0;
  virtual ~KeptFlash() {}
};
// the newer good slot's records for this save id: their count (0: none), its slot and running number
int keptFlashLoad(KeptFlash &f, uint32_t base, uint32_t saveId, uint8_t *recs, int &slot, uint32_t &seq);
// the records into the other slot, numbered on: false if it couldn't be written
bool keptFlashSave(KeptFlash &f, uint32_t base, uint32_t saveId, const uint8_t *recs, int count, int &slot, uint32_t &seq);

class Pet {
public:
  Pet() = default;
  ~Pet();
  Pet(const Pet &) = delete;  // (its kept list is its own)
  Pet &operator=(const Pet &) = delete;
  // Stats 0..100
  uint8_t fullness = 80;  // food
  uint8_t joy = 80;       // happiness
  uint8_t energy = 80;    // energy
  uint8_t hygiene = 100;  // cleanliness
  uint8_t poops = 0;      // poops on screen (max 3)
  uint8_t weight = 0;     // 0-100: treats fatten, the minigame burns
  // genes (90-110%, rolled at hatching) and training (0-100)
  uint8_t geneAtk = 100, geneDef = 100, geneSpe = 100;
  uint8_t trAtk = 0, trDef = 0, trSpe = 0;
  uint8_t speGain = 0;  // what the last game's end added to trSpe, for its result panel (not saved)
  uint16_t goodTicks = 0;  // well-cared streak, in minutes (asleep too): forges DEF
  uint8_t lowTicks = 0;    // awake minutes in a row with a need under 40 (forgiven up to CARE_GRACE_MIN)
  bool berryKnown = false;  // already discovered its favorite berry
  bool shiny = false;       // rare color variant (rolled in the egg)
  uint32_t ageMinutes = 0;
  int16_t speciesId = -1;      // Pokedex number (1-151), -1 = egg
  int16_t prevSpeciesId = -1;  // for the evolution animation
  uint8_t careMistakes = 0;   // neglects: each delays evolution by 1 level
  bool sleeping = false;
  uint32_t lastSeenEpoch = 0;   // last RTC time seen (local, as if UTC): the scene's hour and the day
  uint32_t lifeMin = 0;         // minutes the game has lived (live ticks + time away): the trainer's, never reset
  bool clockTrusted = false;    // the clock is network time (set by the sketch): a new day starts at its midnight
  uint8_t ceremony = CER_NONE;  // goodbye/runaway/release in progress
  uint8_t lastEnd = CER_NONE;   // how the previous one ended (affects the egg)
  uint8_t dexReg[19] = { 0 };       // pokedex of raised ones (151-bit bitmap)
  uint8_t dexShinyReg[19] = { 0 };  // the shiny form is in the Pokedex (raised or caught)
  uint8_t dexShinyOnly[19] = { 0 }; // ...and only the shiny one: the regular form isn't
  uint8_t dexStars[76] = { 0 };     // 2 bits per form, (dex - 1) * 2 + shiny: 1-3 stars, 0 = none
  // daily care streak (the player's: persists across raisings)
  uint16_t streak = 0, bestStreak = 0;
  uint32_t lastCareDay = 0;
  // bond (the critter's: rises slowly with care, resets when another is born)
  uint8_t bond = 0;
  char nick[12] = "";    // nickname (empty = species name)
  // medals: the individual's + cumulative counter across all raisings
  uint16_t medals = 0, totalMedals = 0;
  uint32_t trainerMedals = 0;  // MED_SHINY..MED_LV100_10: never reset by a new pet
  uint8_t lv100Count = 0;      // Pokemon raised to LEVEL_MAX, this one included once it gets there
  bool counted100 = false;     // this one is in lv100Count
  uint32_t newMedal = 0;   // just earned, to celebrate
  uint16_t lastMilestone = 0;  // streak milestone already celebrated
  uint16_t gameHi = 0;     // minigame record (the player's)
  uint16_t runHi = 0;      // Rock Hopper record, in seconds
  uint16_t quizHi = 0;     // Who's That? record, in points (2.3.2: 100 a silhouette at most, for speed)
  uint16_t surfHi = 0;     // PikaSurf record, in seconds
  uint16_t fishHi = 0;     // Reel Fishing record: the heaviest five, in tenths of a kg
  uint16_t fishBig = 0;    // ...and the heaviest single fish, in tenths of a kg,
  int16_t fishBigDex = 0;  // what it was (0: none yet)
  bool fishBigShiny = false;
  uint32_t pinHi = 0;      // Pinball's record: the best score
  uint32_t matchHi = 0;    // BerryMatch's record: the best score
  uint16_t snapHi = 0;     // Pic Snap's record: the best roll (up to 1,000)
  uint32_t rushHi = 0;     // Rush Defend's record: the best score
  // V2: the gamer tag (gamertag.h): the trainer's, kept through a goodbye, shown with the best scores on the world
  // board, and none goes there without one (Catch151.ino scoreReport()). tagAsked: its keyboard came up, or one was
  // picked: from 2.2.21 it comes up once, over the card of the first game chosen, for a player without one of their
  // own (Catch151.ino gamesMenuTap()). Saved as "gtk2": saves from before start unasked (their "gtak" meant asked
  // after a game), so a player who updated without picking one is asked once too
  char gamerTag[GAMER_TAG_LEN + 1] = "";
  bool tagAsked = false;
  bool tagGiven = false;  // gamerTag is the one made up for this player (gamertag.h gamerTagStarter()), not picked yet
  bool setGamerTag(const char *tag);  // false for one that's empty or rude (gamertag.h): then it's not changed (it's
                                      // the player's own now, even the one it was given, OK'd)
  void askedForTag();                 // the keyboard for it was offered
  bool topScore();                   // the relay says one of your bests is the first on the leaderboard: its medal (once)
  // V2: the leaderboard's bests (Fedor: the board's first scores "were made during testing when the games were still
  // evolving ... put them all to zeros until someone plays the game and gets their score put there"): each game's
  // best since 2.2.10, by the Games menu's numbers (Berry Drop 0, Rock Hopper 2, Dungeon Crawler 3, PikaSurf 4, the
  // biggest fish's tenths of a kg 5 with its kind, Pinball 6), from zero, beside the all-time records above. What
  // goes to the relay (marked BOARD_SEASON, buddy.h)
  uint32_t boardHi[7] = {};
  uint32_t boardMatch = 0;  // ...and BerryMatch's (game 7), saved apart: the board's seven are one blob older saves read whole
  uint16_t boardSnap = 0;   // ...and Pic Snap's (game 8), the same way
  uint32_t boardRush = 0;   // ...and Rush Defend's (game 9), with the Pokemon it was made with (Fedor: "Maybe we would
  int16_t boardRushDex = 0; // have to add which pokemon the score is with so people would know?"): on the board with it
  uint8_t boardRushWave = 0; // ...and the wave it reached (Fedor: "add the wave the player reached on the Berry Defend high
                             // score chart"; 0: a best from before that was kept)
  int16_t boardFishDex = 0;
  bool boardFishShiny = false;
  // ...and the heaviest of each kind of fish since then (Fedor: "a record weight for each type of fish caught. That
  // would give incentive to try to catch all fish"), by its dex (fishing.h FISH_KINDS: 23 kinds), in the order first
  // landed: the relay keeps each kind's record from them. Unsent: the ones the relay hasn't been sent yet (not saved:
  // all of them go each time it connects)
  struct BoardFish { int16_t dex; uint16_t kg10; uint8_t shiny, pad; };
  static constexpr int BOARD_FISH_KINDS = 24;
  BoardFish boardKinds[BOARD_FISH_KINDS] = {};
  uint32_t boardKindsUnsent = 0;
  bool boardKind(int16_t dex, uint16_t kg10, bool shiny);  // a fish landed: kept if its kind's heaviest yet (true)
  bool hasScore() const {  // a best on the board since it started over: the gamer tag is asked for after the first
    for (int g = 0; g < 7; g++)
      if (boardHi[g]) return true;
    return boardMatch != 0 || boardSnap != 0 || boardRush != 0;  // (BerryMatch's, Pic Snap's and Rush Defend's too:
                                                                  // the board shows them as games 7, 8 and 9)
  }
  uint8_t petJoyTaps = 0;  // pets that have counted this hour (not saved)
  uint32_t petJoyStart = 0;
  uint8_t candyToday = 0;  // treats given on day candyDay
  uint32_t candyDay = 0;
  uint32_t candyGiftDay = 0;  // the day the visitor brought one more candy
  uint8_t dungeonHi = 0;   // deepest floor of Dungeon Crawler
  uint16_t battleWins = 0; // battles won by this individual
  uint32_t visitorDay = 0;  // last day with a visit
  int16_t visitDex = 0;     // today's visitor, while it has minutes left
  uint8_t visitMin = 0;     // its minutes left: it steps out while yours sleeps and comes back
  bool partyBoost = false;  // a buddy or the visitor around (set by the sketch): energy drains a quarter slower
  bool resting = false;     // on the yard (set by the sketch): its minutes are rest, as asleep, though it's awake
  uint8_t movesSeen = 1;   // moves already announced (to announce the new one only once)

  void begin();                 // loads state from NVS (or creates the first egg)
  void update(uint32_t nowMs);  // call every loop()

  // Actions (touch buttons)
  void feed();              // red berry (compatibility)
  void feedBerry(uint8_t color);  // 0 red, 1 blue, 2 green (on a full bar: BERRY_OVERFULL_HYG of hygiene)
  void feedCandy();
  void gainWeight(uint8_t base);
  bool lovesBerry(uint8_t color) const {
    return !isEgg() && (speciesId % 3) == color;  // hidden taste per species
  }
  void playResult(uint8_t score);  // minigame reward (trains SPE)
  void runResult(uint16_t secs);   // Rock Hopper: same, every 4 s counts as one point
  void surfResult(uint16_t secs);  // PikaSurf: the same as Rock Hopper
  void fishResult(uint16_t kg10);  // Reel Fishing's end: the record and the exercise
  bool fishBiggest(uint16_t kg10, int16_t dex, bool shiny);  // a fish landed: kept if it's the heaviest yet (true)
  void pinResult(uint32_t score);  // Pinball's end: the record and the exercise
  void matchResult(uint32_t score);  // BerryMatch's end: the same
  void snapResult(uint16_t score);   // Pic Snap's end: the same
  void rushResult(uint32_t score, int16_t dex, uint8_t wave);  // Rush Defend's end: the same, the board's best kept with who made it and its wave
  void dungeonResult(uint8_t floor);
  int candiesLeft() const {  // today's candies still to have (the visitor's included)
    int limit = CANDY_PER_DAY + (today() != 0 && candyGiftDay == today() ? 1 : 0);
    int had = (today() != 0 && today() != candyDay) ? 0 : candyToday;
    return had < limit ? limit - had : 0;
  }
  bool canHaveCandy() const {  // without a clock it isn't known yet whether it's another day: keeps counting the last one
    int limit = CANDY_PER_DAY + (today() != 0 && candyGiftDay == today() ? 1 : 0);
    return (today() != 0 && today() != candyDay) || candyToday < limit;
  }
  void friendlyBattle(bool won);  // against a buddy: cheers up, but doesn't tire or train
  // battle: trains ATK and tires. Returns the ATK gain.
  uint8_t battleResult(bool won);
  // a catch with these stars (0: rolled). A new form comes in with them; one you have takes them if
  // they're more, and otherwise stays as it is
  CatchResult catchWild(int16_t dex, bool shiny = false, uint8_t stars = 0);
  uint8_t starsOf(int16_t dex, bool shiny) const;
  uint8_t petStars() const { return starsFromGenes(geneAtk, geneDef, geneSpe); }
  static uint8_t starsFromGenes(int atk, int def, int spe);
  static uint8_t rollStars();
  void dbgSetStars(int16_t dex, bool shiny, uint8_t stars) { if (hasForm(dex, shiny) && stars >= 1 && stars <= 3) setStars(dex, shiny, stars); }  // test
  // The Pokedex keeps the regular and the shiny form of each species apart: both can be had,
  // and each is traded on its own. A form is (dex, shiny).
  bool hasForm(int16_t dex, bool shiny) const {
    return shiny ? isShinyRegistered(dex) : isRegistered(dex) && !dexBit(dexShinyOnly, dex);
  }
  uint16_t formCount() const;                           // forms in the Pokedex
  int16_t formAt(int idx, bool &shiny) const;           // the idx-th form, by dex number, regular first
  // trading with a buddy: the form you give leaves the pokedex, theirs comes in (true if new).
  // The form you are raising can't be traded, nor one you raised that waits (the Lv 100 Club: it keeps its level)
  bool canTrade(int16_t dex, bool shiny = false) const {
    return hasForm(dex, shiny) && !(dex == speciesId && shiny == this->shiny) && keptFind(dex, shiny) < 0;
  }
  uint16_t tradeableCount() const;
  // 2.3.3 (Fedor: "If I trade a pokemon, does the level stay with it? If not, it should"): one you raised that waits
  // in the Pokedex can be traded too, with a buddy that takes them (BUDDY_FEAT_RAISED), its whole record going with it
  // (keptRecord(): keptPack()'s bytes), to wait in their Pokedex at its level. Never the one with you. One can't come
  // in where you have that form raised already (with you, or waiting): one of the two would be lost
  bool canTradeRaised(int16_t dex, bool shiny) const { return !isEgg() && keptFind(dex, shiny) >= 0 && !withYou(dex, shiny); }
  bool canTakeRaised(int16_t dex, bool shiny) const { return keptFind(dex, shiny) < 0 && !withYou(dex, shiny); }
  uint16_t raisedTradeableCount() const { return isEgg() ? 0 : keptN; }
  bool keptRecord(int16_t dex, bool shiny, uint8_t *rec) const;  // rec: KEPT_REC bytes; false if it isn't raised
  // getStars: the received form's, from the buddy (outside 1-3, as older versions send: rolled). getRec: the received
  // one's record when it's a raised one (2.3.3), nullptr for a form alone. Either can be a raised one: it leaves the
  // kept list, or joins it. False (nothing changes hands) if either can't be
  bool tradeAway(int16_t give, int16_t get, bool giveShiny = false, bool getShiny = false, uint8_t getStars = 0,
                 const uint8_t *getRec = nullptr);
  void quizResult(uint8_t correct, uint16_t points = 0);  // who's that pokemon: right ones, and points for speed
  void showdownResult(uint8_t mine, uint8_t theirs);  // Who's That? Showdown with a buddy
  bool visitorDueNow() const;            // a visit is due today
  void visitorArrived(int16_t dex);      // records the day and who: doesn't repeat even after a restart
  bool visitorResumable();               // a visitor stepped out (sleep, a restart) with minutes left today
  bool visitorMinute();                  // one more minute together: true when its time is up
  void visitorLeft();                    // the visit cheers it up
  bool noSave = false;                   // board tests: nothing reaches the NVS
  int16_t pickWildSpecies(uint8_t lvl);  // rival: bias toward what's missing from the pokedex
  int16_t pickZoneSpecies(uint8_t zone, uint8_t lvl);  // same, within a zone
  int zoneCaught(uint8_t zone) const;    // how many of the zone are in the pokedex

  // battle stats: real gen 1 base x genes + level + training
  uint16_t atkStat() const;
  uint16_t defStat() const;
  uint16_t speStat() const;
  void play();
  void toggleLight();  // sleep / wake
  void clean();
  void caress();  // touch the critter
  void eggTap();  // touch the egg: 3 touches and it hatches
  void newEgg(bool keepNeeds = false);   // start over with a random starter (keepNeeds: food, energy, hygiene stay)
  void syncClock(uint32_t nowEpoch);  // applies the time elapsed while off, by the saved local time (an RTC, older saves)
  void setClock(uint32_t nowEpoch);   // sets the time without applying progression
  void noteTime(uint32_t nowEpoch);   // the clock's local time now, without saving (the loop, every 30 s)
  // A clock the player can't set (NTP, a time server) says it is utc (localNow there): applies the minutes
  // the game missed since the last one (off, asleep, closed). measure false: just start counting from
  // here (the clock it replaces was a made-up seed, so there is nothing to measure).
  void trustedTime(uint32_t utc, uint32_t localNow, bool measure = true);
  void awayMinutes(uint32_t mins);    // a monotonic clock says the game missed these minutes (the host asleep)
  uint32_t dayNumber() const { return gameDay; }  // the game's day (today()), for the tests and the console
  void startRunaway();   // also usable from the serial console (RUN)
  void rescue();         // cares for it all at once: cancels the runaway

  bool isEgg() const { return speciesId < 0; }
  uint8_t eggCracks() const { return eggTaps; }
  bool eating() const { return timeLeft(eatUntil) > 0; }
  bool showHeart() const { return timeLeft(heartUntil) > 0; }
  bool evolving() const { return timeLeft(evolveUntil) > 0; }
  float evolveT() const {     // evolution animation progress 0..1
    return 1.0f - (float)timeLeft(evolveUntil) / (float)EVOLVE_ANIM_MS;
  }
  bool canEvolveNow() const;  // evolution conditions met (ready)
  // triggers the transformation (called by a user touch). V2 (the Lv 100 Club, Fedor: "If a pokemon evolves its level
  // should be set at that point in the pokedex and the new evolution starts at the same level"): the form it was is
  // kept first, at its level, and the new form goes on from there. Into a form that waits, that one is replaced
  void evolve();
  int16_t evolveTarget() const;  // what it would evolve into (Eevee's branch chosen once); 0: none
  bool evolveReplaces() const;   // ...a form that waits in the Pokedex (Fedor: "I would hide it")
  bool canRunawayNow() const;   // total abandonment 1h: ready to run away (sad button)
  // the user decides in a dialog; "keep form" postpones
  // V2: "keep form" keeps it (Fedor: "For those that dont want to evolve ... it will be very annoying to getting
  // asked again"): this form's button doesn't come back by itself. Held, it has EVOLVE while it can, and the hint says
  // so for a few seconds. The next form is asked about once again, when it's ready. Nor does it come by itself when
  // the next form waits in the Pokedex: held, EVOLVE warns first that the one that waits will be replaced
  bool wantEvolveButton() const { return canEvolveNow() && speciesId != evoKept && !evolveReplaces(); }
  void declineEvolve() {
    evoKept = speciesId;
    evoHintUntil = millis() + 6000;
    pendingSave = true;  // (a restart soon after mustn't ask again)
  }
  int16_t evoKept = 0;          // the form "keep form" was chosen for (0: none); saved
  uint32_t evoHintUntil = 0;    // just kept: the home says how to evolve it later

  // ----- V2: the Lv 100 Club (docs/CHAMPIONS.md) -----
  bool lvOpen = false;  // the Pokedex's SWAP and RAISE are open: a Pokemon of yours got to 3 days old (saved)
  bool lvMsg = false;   // ...and the message saying so waits for the home (saved: shown once)
  void lvMsgSeen() {
    lvMsg = false;
    save();
  }
  uint16_t keptCount() const { return keptN; }
  const KeptMon *keptAt(int i) const { return i >= 0 && i < keptN ? &kept[i] : nullptr; }  // by dex, regular first
  int keptFind(int16_t dex, bool shiny) const;  // a form that waits: its place in the list, -1 if none
  bool withYou(int16_t dex, bool shiny) const {  // the one with you is this form
    return dex >= 1 && dex == speciesId && shiny == this->shiny && !starterPick && !eggPick;
  }
  // a form's level in the Pokedex: the one with you's, or the one that waits', 0 for one never raised
  uint16_t formLevel(int16_t dex, bool shiny) const;
  bool canSwapTo(int16_t dex, bool shiny) const { return lvOpen && keptFind(dex, shiny) >= 0 && !isEgg() && !ceremony; }
  bool canRaise(int16_t dex, bool shiny) const {  // a first form caught but never raised
    return lvOpen && !isEgg() && !ceremony && eggChoice(dex, shiny) && keptFind(dex, shiny) < 0 && !withYou(dex, shiny);
  }
  // SWAP: the one with you goes to the Pokedex at its level, the one that waits comes back at its own, happy (food,
  // energy and hygiene stay)
  bool swapTo(int16_t dex, bool shiny);
  // RAISE: the one with you goes to the Pokedex, and a new one of this form starts at Lv 1 (its stars' band)
  bool raiseNew(int16_t dex, bool shiny);
  // before the buttons open, holding it asks: SEND, and it goes to the Pokedex, then you pick another
  bool canSend() const { return !lvOpen && !isEgg() && !ceremony && !starterPick && !eggPick; }
  bool sendToDex();
  // the Lv 100 Club: the forms at 100 (that wait, or the one with you), by dex, regular first
  uint16_t clubCount() const;
  // the most forms of one three-form line (Bulbasaur, Ivysaur, Venusaur...) at level 100, each regular or shiny, with
  // you or waiting: MED_EVO_LINE at 3 (its card's 2 / 3)
  uint8_t evoLineBest() const;
  int16_t clubAt(int idx, bool &shiny) const;
  // the pick's choices (after SEND, a runaway): the kept ones first, then the four starters (before a Pokedex pick)
  // or the first forms caught, each form once. Choosing a kept one brings it back
  uint16_t pickCount() const;
  int16_t pickAt(int idx, bool &shiny) const;
  bool choosePick(int16_t dex, bool shiny);
  void dbgKeep(const KeptMon &k) { keptPut(k); keptWrite(); }  // test: one that waits (the console's KEPT, the tests)
  // V2 (Fedor): fights pay. Every wild, Travel or tower battle won (a loss doesn't count) fills two bars a step:
  // ULTRA_FIGHTS of them earn an Ultra Ball, which triples the catch chance of a throw that hits, and MASTER_FIGHTS
  // a Master Ball, which always catches what it hits. They stack, and the bars and the balls are the trainer's:
  // they stay through a goodbye (START OVER erases them, as everything)
  uint8_t masterBar = 0, masterBalls = 0, ultraBar = 0, ultraBalls = 0;
  uint8_t fightPays();   // a fight won: what it earned, 1 a Master Ball, 2 an Ultra Ball (saved with it)
  bool masterFight() { return fightPays() & 1; }
  bool useMasterBall();  // one thrown that hit: false if there was none
  bool useUltraBall();
  // V2 (Fedor): the Repel, a spray in the backpack. For REPEL_MIN minutes, wild encounters keep weaker Pokemon away
  // (none below your level, nor any species weaker than yours; in a Travel zone not yet complete, all of them come),
  // and a rare one is REPEL_RARE_W times as likely as each of the rest, in the wild and in a zone alike (2.4.8; before,
  // a zone's were all as likely, and the wild's rares as seldom as ever). Shiny odds don't change. Earned by playing
  // minigames, REPEL_PLAY_S seconds each; they stack, and are the trainer's, as the Master Balls
  uint8_t repelHeld = 0;
  uint16_t repelPlaySec = 0;  // played toward the next
  uint32_t repelUntil = 0;    // the lifeMin it runs out at (0: none running)
  bool repelPlay(uint32_t ms);  // ms of a minigame played: true when it earned a Repel
  bool useRepel();              // from the backpack: false with none, or one already running
  bool repelOn() const { return repelUntil > lifeMin; }
  uint8_t repelMinutesLeft() const { return repelOn() ? (uint8_t)(repelUntil - lifeMin) : 0; }
  bool repelKeepsAway(int16_t dex) const;  // a running Repel keeps this species away from a wild encounter
  bool zoneComplete(uint8_t zone) const;
  // V2: Knomi Tower (tower.h). The trainer's, like the balls: kept through a goodbye. towerBest is the highest
  // floor ever won (9: the Legend, Tower Master); a badge per floor comes from it. The Hall of Fame keeps the
  // three that first won the Legend
  uint8_t towerBest = 0;
  bool towerHowSeen = false;          // the first visit's "how it works" card
  int16_t towerPick[2] = { 0, 0 };    // the two friends last picked, offered first next time
  bool towerPickShiny[2] = { false, false };
  int16_t hofDex[3] = { 0, 0, 0 };
  uint8_t hofShiny = 0, hofLevel = 0;  // hofShiny: a bit for each of the three
  uint32_t hofEpoch = 0;               // when (lastSeenEpoch, local time)
  uint8_t towerCheer = 0;  // climbs lost in a row since the last new best floor: the next climb's friends cheer (tower.h)
  // V2: the game's day this Pokemon came (hatch()). Its card's age and its goodbye's "Thank you for 4 days" count
  // calendar days from it (Fedor: "Lets make sure it counts days for real": they were its minutes lived / 1440, and
  // an absence counts at most 2 weeks). 0: not known yet (no clock when it came, a save from before): the next day
  // sets it, its age back from that day
  uint32_t metDay = 0;
  uint32_t daysHad() const { return metDay && gameDay >= metDay ? gameDay - metDay : ageMinutes / 1440; }  // 0 its first
  uint8_t towerChal = 0;   // the challenges done once the Legend is beaten (TOWER_CH_*)
  // a tower fight won: uses its energy; petFought: your own Pokemon won it, and gets a win's usual effects
  void towerFightWon(bool petFought);
  // floor (1..8, or the Legend's 9) climbed: the badge, and a gate's balls the first time. Returns what it gave:
  // bit 0 a new badge, 1 a Master Ball, then the Ultra Balls in bits 4..7
  uint8_t towerFloorWon(uint8_t floor);
  void towerLost();  // all three fainted: a loss, as a battle's (and the friends cheer the next climb, until the Legend)
  uint8_t towerChalDone(uint8_t got);  // a climb's challenges: the new ones (and they're kept)
  void towerSave() { save(); }  // a pick, the Hall of Fame: kept at once
  // first game: the player picks a starter (Bulbasaur/Charmander/Squirtle)
  bool awaitingStarter() const { return starterPick; }
  // V2: one of the four starters, every time until a goodbye has been offered (pickOk). No egg: it's yours at
  // once, its shiny form if you own it and picked it
  void chooseStarter(int16_t dex, bool shinyForm = false);
  bool canPickFromDex() const { return pickOk; }
  // after a goodbye or release the next egg is chosen from those already registered
  bool awaitingEggPick() const { return eggPick; }
  bool chooseEgg(int16_t dex, bool shinyForm = false);  // a shiny form hatches shiny
  bool hatchPicked(int16_t dex, bool shinyForm);         // a form from the Pokedex, new at Lv 1 (chooseEgg()'s)
  int16_t registeredAt(int idx) const;  // the idx-th registered by dex number, 0 if none
  // what an egg can be: a form in the Pokedex (regular or shiny) of a base form (Pikachu, not
  // Raichu), since it hatches at level 1
  bool eggChoice(int16_t dex, bool shinyForm) const;
  int16_t eggChoiceAt(int idx, bool &shinyForm) const;  // the idx-th of those by dex number, regular first; 0 if none
  uint16_t eggChoiceCount() const;
  void factoryReset() { prefs.clear(); saveForgetOld(); keptStoreClear(); }  // V2: and the save from before the rename, and the kept ones
  // the save gone as START OVER takes it, but this device's own settings kept (its language and sound live in the
  // save's namespace): this game was loaded on another device (save codes, cloud.h)
  void gameGone() { clearKeepingDevice(); saveForgetOld(); keptStoreClear(); }
  void dbgOpen() { lvOpen = pickOk = true; }  // test: as if a Pokemon of yours got to 3 days old (no message)
  void dbgRunawayReady() { fullness = joy = energy = hygiene = 0; neglectTicks = RUNAWAY_TICKS; }  // test
  // with MINUTES_PER_LEVEL=60 the level is hours of age; "stay together" keeps a Pokemon as long as
  // you like, so it would keep rising: it stops at LEVEL_MAX (a Pokemon already past it comes back to it)
  uint16_t level() const {
    uint32_t lv = 1 + ageMinutes / MINUTES_PER_LEVEL;
    return lv > LEVEL_MAX ? LEVEL_MAX : (uint16_t)lv;
  }
  bool isRegistered(int16_t dex) const {
    return dex >= 1 && dex <= 151 && (dexReg[(dex - 1) >> 3] & (1 << ((dex - 1) & 7)));
  }
  bool isShinyRegistered(int16_t dex) const { return dexBit(dexShinyReg, dex); }
  static bool dexBit(const uint8_t *bits, int16_t dex) {
    return dex >= 1 && dex <= 151 && (bits[(dex - 1) >> 3] & (1 << ((dex - 1) & 7)));
  }
  uint16_t registeredCount() const;
  bool lineHasUnregistered(int16_t base) const;
  uint8_t eggRarity() const;       // current egg's rarity (without revealing the species)
  int16_t pickEggSpecies();        // public so rolls can be simulated (EGGS)
  uint8_t lowestStat() const { return min(min(fullness, joy), min(energy, hygiene)); }
  PetMood mood() const;
  // progress of the goodbye/runaway ceremony, 0..1 (to animate it)
  float ceremonyT() const {
    if (ceremony == CER_NONE) return 0.0f;
    return 1.0f - (float)timeLeft(ceremonyUntil) / (float)CEREMONY_MS;
  }

  // streak / bond / medals / name
  void rename(const char *name);
  void buddiesOnScreen(uint8_t n);  // buddies showing right now: MED_BUDDY, MED_PARTY
  bool hasMedal(uint32_t m) const { return (medals | trainerMedals) & m; }
  void checkMedals();  // any medal now due: earned and celebrated (the minute's tick does it; the host test, at once)
  bool showMedal() const { return timeLeft(medalUntil) > 0; }
  bool showMilestone() const { return timeLeft(milestoneUntil) > 0; }
  uint32_t celebrateLeft() const { return timeLeft(showMedal() ? medalUntil : milestoneUntil); }
  void endCelebration() { medalUntil = milestoneUntil = 0; }  // tapped: it has been seen
  // not on screen (a battle, a game, the Pokedex, the screen off...): it waits, whole, for the home screen
  void holdCelebration() {
    if (showMedal()) medalUntil = millis() + CELEBRATE_MS;
    if (showMilestone()) milestoneUntil = millis() + CELEBRATE_MS;
  }
  int careBonus() const;  // egg improvement from streak + bond

  // deferred periodic save: tick() flags it pending and the loop flushes it
  // when the screen is dimmed/off (the flash write freezes
  // both cores for ~1s: this way it isn't visible and doesn't cut off the touch)
  bool savePending() const { return pendingSave; }
  // last real time persisted; used to reseed an RTC that lost the time
  uint32_t savedEpoch() { return prefs.getUInt("seen", 0); }
  void flushSave();
  // The save as text (src/textprefs.h): every key save() writes, in "key hex" lines, plus the kept list and its id.
  // Save codes send this ("" if there was no memory to make it)
  std::string exportText();
  // ...and a text save in place of this one: checked whole first, then written over the stored save (the NVS or the
  // save file), so it's the one the next start loads. The game restarts after it (ESP.restart(); a computer
  // relaunches): nothing running keeps a value from the old one
  enum ImportResult : uint8_t { IMPORT_OK, IMPORT_BAD, IMPORT_NEWER, IMPORT_FAILED };  // FAILED: nothing written
  ImportResult importText(const char *s, size_t len);
  uint32_t gameId() const { return keptId; }  // this game's own id ("kpid": new with each game, the same on every device)
  void clearKeepingDevice();  // the save's namespace cleared, but for this device's language and sound

private:
  void exerciseReward(uint8_t score, bool costsFood = true);
  Preferences prefs;
  uint32_t lastTick = 0;
  uint32_t eatUntil = 0;
  uint32_t heartUntil = 0;
  uint32_t evolveUntil = 0;
  int16_t eggTarget = 1;       // hidden dex that will come out of the egg
  bool eggShiny = false;       // surprise rolled when the egg is created
  uint8_t eggStars = 0;        // picked from a form with these stars: its genes are rolled in that band (0: 90-110)
  uint8_t eggTaps = 0;
  uint8_t mistakeCooldown = 0;
  uint8_t ticksSinceSave = 0;
  bool pendingSave = false;     // periodic save pending flush
  uint32_t evoAskAgain = 0;     // "keep form": the age (minutes) when evolving is offered again. By age, not
                                // level: at the top level the level never rises again
  bool starterPick = false;     // first game: waiting for the player to pick a starter
  bool eggPick = false;         // new egg: waiting for the player to pick from the pokedex
  // V2 (Fedor): a goodbye has been offered once (a final form 3 days old): every new Pokemon after that is picked
  // from the Pokedex, not from the four starters
  bool pickOk = false;
  uint16_t repelMs = 0;  // the part of a second played not counted yet (not saved)
  uint8_t neglectTicks = 0;
  void careMinute(bool asleep);
  uint32_t ceremonyUntil = 0;
  uint8_t bondToday = 0;       // daily cap on bond gain
  uint32_t medalUntil = 0;     // medal celebration on screen
  uint8_t buddyPeak = 0;       // most buddies on screen since boot (the medals keep the record)
  uint32_t milestoneUntil = 0; // streak milestone celebration

  // the day: follows the clock's, but never goes back, and only moves on after DAY_MIN_LIVED minutes lived,
  // so setting the clock can't make days (candies, visitors, the streak). 0: no clock yet
  uint32_t gameDay = 0;
  uint32_t dayLife = 0;          // lifeMin when the day began
  uint32_t refUtc = 0, refLife = 0;  // the last trusted time, and lifeMin then
  uint32_t bootSeen = 0, bootLife = 0;  // the saved local time and lifeMin at start (saves from before refUtc)
  uint32_t today() const { return gameDay; }
  void advanceDay();
  void applyAway(uint32_t mins);  // time away: the bars drop, it ages, maybe hatches
  void registerCare();   // first care of the day: streak + bond
  void addBond(uint8_t amt);
  void tick();
  void hatch();
  void registerSpecies(int16_t dex);
  bool addForm(int16_t dex, bool shinyForm, uint8_t stars);  // a form you already have keeps the higher
  void removeForm(int16_t dex, bool shinyForm);
  void setStars(int16_t dex, bool shinyForm, uint8_t stars);
  void save();
  void load();
  template <class S> void saveTo(S &p);    // every key, into the NVS or a TextPrefs
  template <class S> void loadFrom(S &p);  // ...and back
  static uint8_t clamp100(int v) { return v < 0 ? 0 : (v > 100 ? 100 : v); }

  // the Lv 100 Club's list: KEPT_MAX of them once one is kept, in dex order (regular first), one per form
  KeptMon *kept = nullptr;
  uint16_t keptN = 0;
  bool keptDirty = false;     // changed since it was written (written at the next flushSave())
  uint32_t keptId = 0;        // this save's id ("kpid"): a board's flash holds the list for it, not an older game's
  int keptSlot = -1;          // the board's slot written last, and its running number
  uint32_t keptSeq = 0;
  mutable int16_t eeveeNext = 0;  // Eevee's branch, chosen once for the warning and the evolution (not saved)
  bool keptGrow();             // its room, the first time
  KeptMon keptNow() const;     // the one with you, as it would wait
  void keptPut(const KeptMon &k);  // in its place by form; one of the same form is replaced
  void keptRemove(int i);
  void keptRestore(const KeptMon &k);  // the one with you becomes k, happy (food, energy, hygiene stay as they are)
  void keptLoad();
  void keptWrite();            // now (and the load's rule covers a cut between it and the save: the one with you wins)
  bool keptStoreRead(uint8_t *recs, int &n);  // the records: the boards' flash, the computers' save
  bool keptStoreWrite(const uint8_t *recs, int n);
  void keptStoreClear();
  void checkOpen();            // the one with you 3 days old: the buttons open, once
};
