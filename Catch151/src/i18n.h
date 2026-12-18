#pragma once
#include <Arduino.h>

// Supported languages. Arduino_GFX's 5x7 font is a full CP437 table
// (256 glyphs), so accents, umlauts and enyes DO exist: they go as a single byte in
// octal (\240 a, \244 n~, \202 e, \204 a"...), never in UTF-8, because the UI centers
// with strlen(t)*6 and a two-byte character would throw the labels off.
// Not in CP437: accented capitals except E (\220), nor Portuguese a~/o~.
enum Lang : uint8_t { LANG_ES = 0, LANG_EN, LANG_FR, LANG_DE, LANG_IT, LANG_PT,
                     LANG_JA, LANG_KO, LANG_COUNT };
// languages that need a U8g2 font and UTF-8 text instead of the CP437 table
#define LANG_IS_CJK(l) ((l) == LANG_JA || (l) == LANG_KO)
#define LANG_DEFAULT LANG_EN  // default language: English

extern Lang gLang;  // active language (defined in i18n.cpp)

// String IDs. The order must match the STRINGS table in i18n.cpp.
#define STRID_BASE uint16_t  // V2: more than 256 strings
enum StrId : STRID_BASE {
  // pet status (statusMsg)
  S_EVOLVING, S_EATING, S_LIKES, S_HUNGRY, S_NEEDS_BATH,
  S_EXHAUSTED, S_SAD, S_CHUBBY, S_IS_SHINY, S_HAPPY,
  // goodbye ceremonies
  S_FAREWELL, S_RUNAWAY, S_GOODBYE,
  // shared formats
  S_POKEDEX_FMT,   // "POKEDEX %u/151"
  S_NAME_FMT,      // "%s%s Nv.%u"
  // release dialog
  S_RELEASE_FMT, S_YES, S_NO,
  // minigame and punching bag
  S_WINS_FMT, S_STR_GAIN_FMT, S_NEW_RECORD, S_RECORD_FMT, S_BTL_RUN,
  S_SCORE_FMT, S_GREAT_JOY, S_PLUS_JOY,
  // clock / settings
  S_SET_TIME, S_HOUR, S_MIN, S_CLOCK_CANCEL, S_LANG_LABEL,
  // celebration
  S_MEDAL_BANNER, S_GREAT, S_STREAK_DAYS_FMT,
  // info card: profile
  S_STREAK_FMT, S_VIN, S_BERRY_UNK, S_BERRY_RED, S_BERRY_BLUE, S_BERRY_GREEN,
  S_INFO_FMT, S_RENAME_HINT,
  // info card: battle
  S_BATTLE, S_STAT_ATK, S_STAT_DEF, S_STAT_SPE, S_STAT_WGT, S_BTL_START,
  // info card: medals
  S_MEDALS_FMT, S_BACK,
  // keyboard and gallery
  S_NAME, S_DETAIL_BACK,
  // bars
  S_BAR_FOOD, S_BAR_JOY, S_BAR_ENE, S_BAR_HYG,
  // live minigame scoreboard
  S_REC_FMT,
  // info card: progress page
  S_PROGRESS, S_LVL_FMT, S_NEXT_LVL_FMT, S_EVO_LABEL, S_FINAL_FORM,
  S_EVO_READY, S_EVO_BLOCKED, S_EVO_IN_FMT, S_MISTAKES_FMT,
  // sound switch (settings)
  S_SND_ON, S_SND_OFF,
  S_EVO_TAP,        // evolution button text
  S_FAREWELL_BTN,   // goodbye button text (carries the name: "%s ...")
  S_RUNAWAY_BTN,    // runaway-by-neglect button text (sad ending)
  // decision dialogs (evolve/keep, say goodbye/stay together)
  S_EVO_Q, S_EVO_KEEP, S_FAR_Q, S_FAR_GO, S_FAR_STAY,
  S_CHOOSE_STARTER,  // title of the starter choice (first time)
  S_NO_SPRITES, S_LOAD_SPRITES,  // notice when the sprite is missing from the SD
  // battle
  S_BTL_WILD, S_BTL_SUPER, S_BTL_WEAK, S_BTL_IMMUNE, S_BTL_WON, S_BTL_LOST, S_BTL_RAN,
  S_BTL_NEWDEX, S_BTL_LEARNED, S_BTL_TIRED,
  // delete the save (Knomi button)
  S_RESET_Q, S_RESET_GO, S_RESET_KEEP,
  // settings and wifi change (Knomi)
  S_SETTINGS, S_WIFI_CHANGE, S_WIFI_SYNCED, S_WIFI_NOCONN, S_WIFI_SEARCH, S_WIFI_TRYING, S_WIFI_SAVED,
  S_WIFI_KEPT, S_CANCEL,
  // games, catch and visit
  S_GAMES, S_GAME_TILT, S_GAME_WHO, S_WHO_Q, S_ITS_FMT, S_TILT_HINT, S_THROW_HINT,
  S_CAUGHT_FMT, S_MISSED, S_FLED_FMT, S_VISITOR, S_VISIT_BYE_FMT,
  S_GAME_RUN, S_TAP_JUMP, S_SWIPE_QUIT,
  S_CHOOSE_POKEMON, S_CHOOSE_BTN, S_BACK_BTN,
  S_RUNAWAY_Q, S_RUNAWAY_CARE, S_RUNAWAY_GO,
  S_GAME_DUNGEON, S_DN_BERRY,
  S_BUDDY_HERE_FMT, S_BUDDY_BATTLE, S_BUDDY_TRADE, S_BUDDY_INV_BTL_FMT, S_BUDDY_INV_TRD_FMT, S_BUDDY_WAITING,
  S_BUDDY_LEFT_FMT, S_BUDDY_BUSY_FMT, S_TRADE_PICK, S_TRADE_GIVE, S_TRADE_GET, S_TRADE_GOT_FMT,
  S_GAME_BATTLE, S_ZONE_FOREST, S_ZONE_BEACH, S_ZONE_CAVE, S_ZONE_MANSION, S_ZONE_FIELD, S_ZONE_SEARCH,
  S_ZONE_CAUGHT_FMT, S_ZONE_MISSING, S_SWIPE_BACK,
  S_TRAINER_FMT,
  S_UPD_CHECK, S_UPD_LATEST, S_UPD_TO_FMT, S_UPD_BUSY_FMT, S_UPD_FAILED,
  S_BUDDIES_FMT,
  S_PLAY_BTN, S_PLAY_TOGETHER, S_SHOWDOWN, S_BUDDY_INV_PLAY_FMT, S_SD_READY, S_SD_YOU_LBL, S_SD_YOU_GOT,
  S_SD_THEY_GOT_FMT, S_SD_NOBODY, S_SD_WIN, S_SD_LOSE_FMT, S_SD_DRAW, S_GOT_AWAY_FMT,
  S_VOLLEY, S_VB_SERVE, S_VB_POINT, S_VB_THEY_SCORE_FMT,
  S_ZONE_MEDALS_FMT, S_SHINY_WILD_FMT,
  S_TRAINING, S_TRAIN_HOW_ATK, S_TRAIN_HOW_DEF, S_TRAIN_HOW_SPE, S_TRAIN_HOW_WGT,
  S_PARTY_BOOST, S_BOOST_ENERGY, S_VISIT_MIN_FMT, S_STAT_HP, S_VISIT_CANDY_FMT, S_FAREWELL_HINT1, S_FAREWELL_HINT2, S_BTL_NO_ESCAPE,
  S_LV100_FMT, S_RANDOM_BATTLE,
  S_STARS_BETTER, S_STARS_YOURS_BETTER, S_STARS_SAME, S_STARS_REPLACES, S_STARS_TO_WILD,
  S_DEX_TITLE, S_PAGE_OF_FMT,  // "POKEDEX", "Page %d of %d"
  S_TRAVEL,  // the zones' screen: "Travel"
  S_CLOCK, S_SET_BY_WIFI, S_SET_AUTO, S_TIME_ZONE,  // the time page when the network sets it; the zone picker
  // each game's how-to-play card, wrapped at the spaces: the ways to play it and the point. _KEYS: on a
  // computer or the web (the arrow keys too); the others the Knomi's. Neither names a device
  S_HOW_BERRY, S_HOW_BERRY_KEYS, S_HOW_WHO, S_HOW_RUN, S_HOW_DN, S_HOW_DN_KEYS, S_HOW_SURF, S_HOW_SURF_KEYS,
  S_GAME_SURF,  // "PikaSurf"
  S_MEDAL_GOT, S_MEDAL_TODO,  // a medal's card: earned, or not yet
  S_READY_GO,  // a game's how-to-play card: its button
  S_DUEL_LOSE, S_DUEL_WAIT_FMT, S_DUEL_CRASHED_FMT,  // PikaSurf with a buddy: out first; waiting; they're out
  S_HOW_VB, S_HOW_VB_KEYS, S_HOW_SD, S_HOW_DUEL, S_HOW_DUEL_KEYS,  // Play together's cards, like the games' ones
  S_AUTO_UPDATE,  // settings: the switch that lets a new version go in by itself
  S_RESET_BTN, S_RESET_WARN,  // V2: the clock page's START OVER, and what "Start over?" erases
  S_CART_VOLLEY, S_CART_SHOWDOWN, S_PLAY_WITH_FMT,  // V2: Play together's cartridge titles ("\n" breaks a line), "with %s"
  S_PLAY_AGAIN,  // V2: the button at the end of a game
  S_TAP_ONE, S_CHOOSE_Q_FMT,  // V2: the starter screen's line under its board, and "Choose PIKACHU?"
  S_THANKS_DAYS_FMT,  // V2: under a goodbye's "Goodbye, GENGAR!" (the visitor's string): "Thank you for 4 days"
  S_RELEASE_WARN, S_RELEASE_BTN, S_KEEP_BTN,  // V2: the release question's line and its two buttons
  S_MASTER_GOT, S_MASTER_HOW,  // V2: the Master Ball earned ("Master Ball!"), and what it does
  S_REPEL, S_REPEL_ON_FMT,  // V2: the Repel's name, and "Repel: 3 min" when one is used
  S_BROKE_FREE_FMT,  // V2: it broke out of a Poke Ball, and there are more to throw
  S_ITEMS, S_MASTER, S_MASTER_EARN_FMT, S_REPEL_EARN_FMT,  // V2: the card's Items page, and how to earn each
  S_AIM_KEYS,  // V2: the catch's hint, how to aim where the arrow keys aim too (a computer, the web)
  S_ST_GREAT, S_ST_HUM, S_ST_ROUND, S_ST_JOG, S_ST_RUMBLE, S_ST_SMELLY, S_ST_STINKS,  // V2: more lines under the name
  S_ST_NAP, S_ST_PLAY, S_ST_FULL, S_ST_CLEAN, S_ST_SLEEPY, S_ST_MORNING,             // (Fedor), taking turns
  S_RESET_SURE, S_RESET_NOUNDO,  // V2: ERASE EVERYTHING asks once more: "Are you sure?" "There's no going back."
  S_MASTER_DOES, S_REPEL_DOES_FMT,  // V2: what each does, on its own page of the card
  S_RAD_MEDALS, S_RAD_STATS,  // V2: the radial menu's Medals and Stats (Settings and the Pokedex are older)
  S_ULTRA, S_ULTRA_DOES, S_ULTRA_HOW,  // V2: the Ultra Ball: its name, what it does, and the line on the one earned
  S_ISLAND,  // V2: Travel's title, the island's name (Fedor: "Lets name the island Knomi Island")
  S_TRG_BUDDIES_FMT, S_TRG_CARE_FMT,  // V2: the trophy room's photos' and rosettes' shelves: "BUDDIES 2/3", "CARE 6/8"
  S_POKE_BALL, S_THROW_FMT,  // V2: the catch's button names the ball chosen: "Throw %s" with "Poke Ball" (or the Ultra's, the Master's)
  S_PICK_THROW, S_TAP_THROW, S_AIM_LEAN,  // V2: its hint in the sky: choose a ball then THROW (or only THROW), then how to aim
  S_SOUND, S_LANGUAGE,  // V2: the settings page's rows
  S_ABOUT, S_SCAN_PHONE,  // V2: the About page: its board, and under a link's QR code (the Knomi)
  // V2: Knomi Tower (tower.h, tower_v2.h)
  S_WILD, S_ALL, S_TOWER, S_TOWER_TITLE, S_CLIMB, S_LEGEND, S_TWR_HOW, S_LETS_CLIMB, S_TWR_TIRED, S_PICK_FRIENDS, S_GO, S_WHO_FIRST, S_STRONG, S_WEAK, S_FAINTED, S_FLOOR_WON_FMT, S_NEXT_FMT, S_GATE_FMT, S_ULTRA_GOT_FMT, S_CLIMB_OVER, S_BEAT_YOU_FMT, S_YOURS, S_TWR_TIP, S_BEAT_BOTH, S_FIGHT, S_TOWER_MASTER, S_MASTER_PLUS, S_BADGE_FMT, S_BADGES_FMT, S_HALL_OF_FAME,
  S_YOUR_TEAM, S_TAP_CHANGE, S_TWR_BEST_FMT, S_DRAIN_FMT,
  S_TIP_WEAK_FMT, S_TIP_NOSTRONG_FMT, S_TIP_ATK, S_TIP_DEF, S_TIP_SPD,  // Knomi Tower: the climb's end says what to try next
  S_CHEER_FMT, S_CHEER_NEXT_FMT,  // ...friends cheer after a lost climb: more HP for the next
  S_CHALLENGES, S_CH_HOW, S_CH_NOFAINT, S_CH_ONESTAR, S_CH_BASE, S_TWR_NEW,  // ...challenges once the Legend is beaten
  S_EVO_HINT1,  // V2: after keep form, the line over the goodbye hint's second one (press and hold your Pokemon)
  S_NOT_NOW,    // V2: the grey button under EVOLVE! on the home
  S_EVO_TRYING_FMT,  // V2: the hold's EVOLVE box heading: "Your CATERPIE is trying to evolve!"
  S_MUSIC,           // V2: the settings page's Music row (a computer and the web)
  S_GAME_FISH, S_HOW_FISH, S_HOW_FISH_KEYS,  // Reel Fishing (fishing.h): its name and how-to cards
  S_FISH_TAP_WATER, S_FISH_TAP, S_FISH_QUICK, S_FISH_STEADY, S_FISH_SLOWER, S_FISH_FASTER,  // ...its hints
  S_FISH_TOO_SOON, S_FISH_TOO_SLOW, S_FISH_AWAY, S_FISH_WEIGH, S_FISH_BACK, S_FISH_BIG, S_FISH_LINE,
  S_FISH_SMALL_FMT, S_FISH_FINE_FMT, S_FISH_LARGE_FMT,  // ...the weigh-in: how big it is for its kind (%s its name)
  S_FISH_BRONZE, S_FISH_SILVER, S_FISH_GOLD, S_FISH_LB_FMT, S_FISH_REC_FMT, S_FISH_BIGGEST,  // ...its goals and weights
  S_GAMER_TAG, S_TAG_WHY, S_TAG_PICK_ANOTHER, S_TRG_CUPS_FMT,  // V2: the gamer tag's keyboard: ENTER GAMER TAG, where it shows (the leaderboard), a rude one; the trophy
                                              // room's cups shelf (the cups and the high score's cartridge)
  S_GAME_PINBALL, S_HOW_PINBALL, S_HOW_PINBALL_KEYS,  // Pinball: its name and how-to cards
  S_PIN_HINT, S_PIN_FLIP, S_PIN_BOTH, S_PIN_SPACE, S_PIN_BALL_FMT, S_PIN_BERRIES_FMT, S_PIN_DIG_FMT,  // ...in play
  S_PIN_RAMP, S_PIN_WIN_FMT,
  S_GAME_MATCH, S_HOW_MATCH, S_HOW_MATCH_KEYS,  // BerryMatch (berrymatch.h): its name and how-to cards
  S_BM_MOVES_FMT, S_BM_SHUFFLE, S_BM_LAST,      // ...in play: the moves left, no swap left so the board shuffles, the last move
  // the leaderboard's pages in the Games menu (leaderboard_v2.h): the sign, the hint down the Games' edge, what each best
  // is, Dungeon Crawler's floor, the play line (touch, keys), Who's That?'s page, no connection, nobody yet, a shiny fish
  S_LEADERBOARD, S_LEADERBOARDS, S_LB_HI_SCORE, S_LB_LONGEST_RUN, S_LB_LONGEST_RIDE, S_LB_DEEPEST, S_LB_BIGGEST_FISH,
  S_LB_FLOOR_FMT, S_LB_PLAY, S_LB_PLAY_KEYS, S_LB_FUN, S_LB_NAME_ALL, S_LB_NO_SCORES, S_LB_OFFLINE, S_LB_NONE, S_LB_SHINY_FMT,
  S_SND_EFFECTS, S_MUTE, S_UNMUTE,  // the Sound page (sound_v2.h, not the Knomi): the effects' row, Mute, and Unmute
  S_RAD_SETTINGS,  // the ring in five's Settings, down right (radial_v2.h): German and Italian shorter, to fit there
  S_GAME_SNAP, S_HOW_SNAP, S_HOW_SNAP_KEYS,  // Pic Snap (picsnap.h): its name and how-to cards
  S_PS_TAP, S_PS_TAP_KEYS, S_PS_AWAY,       // ...in play: the first photo's hint (touch, keys), not snapped in time
  S_PS_PERFECT, S_PS_GREAT, S_PS_NICE, S_PS_BLURRY, S_PS_OFF,  // ...a print's word: by its points, or what let it down
  S_PS_FOCUS, S_PS_CENTRE,                  // ...and its two scores
  S_SPD_TRAIN_FMT,  // a game's end (v2GameResult()): what it added to SPD training, as a won battle's line does ATK's
  S_PS_NEXT_FMT, S_PS_READY,  // Pic Snap between two photos (picsnap_v2.h): the seconds to the next, then the word as it comes
  S_CARD_PLAYER,  // the gamer tag on a game's how-to card (PLAYING AS KT47)
  S_EDIT,  // the green tab on the gamer tag's label and on the card's line, a tap there its keyboard (short: it's a tab)
  // V2, the Lv 100 Club (champions_v2.h): the hold's "Send CHARMANDER to your Pokedex?", its line and SEND; sent, it waits
  // at its level; the Pokedex's SWAP and RAISE, their questions and lines; the moment at home ("SPARKY is back!", "Meet
  // BULBASAUR!", the other's in your Pokedex); the 3-day message's two pages (HOW IT WORKS: what each button does, NEXT;
  // the LV 100 CLUB: keep raising it, or PICK NEW); evolving into a form that waits ("Your Lv.100 RAICHU will be replaced.")
  S_LV_SEND_Q_FMT, S_LV_SEND_WARN, S_LV_SEND_BTN, S_LV_SENT, S_LV_WAITS_FMT, S_LV_SWAP_BTN, S_LV_RAISE_BTN,
  S_LV_SWAP_Q_FMT, S_LV_BACK_AT_FMT, S_LV_RAISE_Q_FMT, S_LV_STARTS, S_LV_GOES_FMT, S_LV_IS_BACK_FMT, S_LV_MEET_FMT, S_LV_IN_DEX_FMT,
  S_LV_HOW, S_LV_DAYS_FMT, S_LV_NOW, S_LV_RAISE_WHAT, S_LV_SWAP_WHAT, S_LV_KEEPS, S_LV_NEXT,
  S_LV_CLUB, S_LV_KEEP_FMT, S_LV_KEEP_REST, S_LV_PICK_NEW, S_LV_EVOLVE_Q_FMT, S_LV_REPLACED_FMT, S_LV_REPLACED, S_LV_EVOLVE_BTN,
  // save codes (cloud_v2.h): the Save Code page, LOAD A GAME and its question, the code keyboard, the messages
  S_SC_TITLE, S_SC_WHAT, S_SC_NOT_HERE, S_SC_NO_CODE, S_SC_NO_GAME, S_SC_LOAD, S_SC_NEW_CODE, S_SC_SAVED_NOW,
  S_SC_SAVED_MIN_FMT, S_SC_SAVED_H_FMT, S_SC_SAVED_D_FMT, S_SC_NOT_SAVED, S_SC_NO_NET, S_SC_REPLACE_Q,
  S_SC_REPLACE_FMT, S_SC_REPLACE_LOST_FMT, S_SC_LOAD_BTN, S_SC_KB, S_SC_KB_WHY, S_SC_NOT_WORD_FMT, S_SC_LOADING,
  S_SC_ASKING, S_SC_HERE_FMT, S_SC_ITS_CODE, S_SC_GETTING, S_SC_MOVED_FMT, S_SC_MOVED_ELSEWHERE_FMT, S_SC_MOVED_NEXT,
  S_SC_BAD_CODE, S_SC_ALREADY, S_SC_TOO_MANY, S_SC_OFFLINE, S_SC_UPDATE, S_SC_FAILED, S_SC_OK, S_SC_YOUR_MON,
  // Dungeon Crawler's finds (dungeon_v2.h): picked up, the bag full; the open bag's hint, or it empty; what each did as
  // it was used (the Oran Berry's is the old "Berry! +HP"); one that would do nothing now; after the first one picked up, where
  // the bag is; what each does (under "Got ...!"); the Candy's name, and what it did as it was used
  S_DN_GOT_FMT, S_DN_FULL, S_DN_BAG_HINT, S_DN_BAG_EMPTY, S_DN_POWER, S_DN_WAY, S_DN_REPEL, S_DN_NOT_NOW, S_DN_TAP_HINT,
  S_DN_DO_ORAN, S_DN_DO_RAZZ, S_DN_DO_PINAP, S_DN_DO_REPEL, S_DN_DO_CANDY, S_CANDY, S_DN_FAST,
  // V2: Settings' Holiday FX switch (holiday_v2.h: the hats, the snow, the carol)
  S_HOLIDAYS,
  // 2.3.3: a raised one offered in a trade, where one of its form is raised here already (it can't come in)
  S_TRADE_RAISED_HERE,
  // Rush Defend (rushdefend.h): its name and how-to cards; in play, the wave's number, a big one out, one got past (its
  // name: Fedor, "Ratata got past!"), a wave cleared, the special ready, and how to let it go (touch, keys)
  S_GAME_RUSH, S_HOW_RUSH, S_HOW_RUSH_KEYS, S_RD_WAVE_FMT, S_RD_BIG, S_RD_PAST_FMT, S_RD_CLEAR_FMT, S_RD_READY, S_RD_USE, S_RD_USE_KEYS,
  // round ten: the yard behind the balloons, its sign
  S_PLAYING_TOGETHER,
  // 2.4.8: a wild battle neither side can win (no move of either does anything to the other): the wild one runs off
  S_FOE_RAN_FMT,
  // 2.4.10: the yard is rest (Pet::tick), so its board says yours is recharging (its name), or without the name when
  // that's too wide for the board
  S_YARD_ENERGIZED_FMT, S_YARD_ENERGIZED,
  STR_COUNT
};

const char *T(StrId id);       // text in the active language
const char *medalName(int i);  // medal banner (MED_COUNT)
const char *medalLabel(int i); // short medal label
const char *medalDesc(int i);  // long medal description
const char *medalHow(int i);   // how to earn it, for its card

void loadLang();             // reads the language from NVS (call in setup)
void setLang(Lang l);        // changes and persists the language
